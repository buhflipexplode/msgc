/* SPDX-License-Identifier: 0BSD */
/*
 * msgfmt: compile PO catalogs into binary .mo files.
 */
#include "posix.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "charset.h"
#include "fmtkind.h"
#include "mo.h"
#include "plural.h"
#include "po.h"
#include "sysdep.h"
#include "util.h"
#include "version.h"

enum {
	O_ALIGN = 1, O_CHECK, O_CHECK_COMPAT, O_CHECK_DOMAIN, O_CHECK_FORMAT,
	O_CHECK_HEADER, O_CHECK_ACCEL, O_DIRECTORY, O_FUZZY, O_HELP,
	O_OUTPUT, O_STRICT, O_STATS, O_VERBOSE, O_VERSION, O_ENDIAN,
	O_NOHASH, O_NOCONVERT, O_NOREDUNDANCY,
	O_IGNORED,        /* accepted, no effect in the supported mode */
	O_UNSUPPORTED     /* selects a mode msgc does not implement */
};

static const struct opt_def optdefs[] = {
	{ "alignment", 'a', 1, O_ALIGN },
	{ "check", 'c', 0, O_CHECK },
	{ "check-compatibility", 'C', 0, O_CHECK_COMPAT },
	{ "check-domain", 0, 0, O_CHECK_DOMAIN },
	{ "check-format", 0, 0, O_CHECK_FORMAT },
	{ "check-header", 0, 0, O_CHECK_HEADER },
	{ "check-accelerators", 0, 2, O_CHECK_ACCEL },
	{ "directory", 'D', 1, O_DIRECTORY },
	{ "use-fuzzy", 'f', 0, O_FUZZY },
	{ "help", 'h', 0, O_HELP },
	{ "output-file", 'o', 1, O_OUTPUT },
	{ "strict", 0, 0, O_STRICT },
	{ "statistics", 0, 0, O_STATS },
	{ "verbose", 'v', 0, O_VERBOSE },
	{ "version", 'V', 0, O_VERSION },
	{ "endianness", 0, 1, O_ENDIAN },
	{ "no-hash", 0, 0, O_NOHASH },
	{ "no-convert", 0, 0, O_NOCONVERT },
	{ "no-redundancy", 0, 0, O_NOREDUNDANCY },
	/* options of modes msgc does not provide, accepted so that the
	 * "not supported" diagnostic names the mode */
	{ "java", 'j', 0, O_UNSUPPORTED },
	{ "java2", 0, 0, O_UNSUPPORTED },
	{ "csharp", 0, 0, O_UNSUPPORTED },
	{ "csharp-resources", 0, 0, O_UNSUPPORTED },
	{ "tcl", 0, 0, O_UNSUPPORTED },
	{ "qt", 0, 0, O_UNSUPPORTED },
	{ "desktop", 0, 0, O_UNSUPPORTED },
	{ "xml", 0, 0, O_UNSUPPORTED },
	{ "properties-input", 'P', 0, O_UNSUPPORTED },
	{ "stringtable-input", 0, 0, O_UNSUPPORTED },
	{ "properties-output", 0, 0, O_UNSUPPORTED },
	{ "stringtable-output", 0, 0, O_UNSUPPORTED },
	/* parameters of those modes; harmless on their own */
	{ "resource", 'r', 1, O_IGNORED },
	{ "locale", 'l', 1, O_IGNORED },
	{ "language", 'L', 1, O_IGNORED },
	{ "source", 0, 0, O_IGNORED },
	{ "template", 0, 1, O_IGNORED },
	{ "replace-text", 0, 0, O_IGNORED },
	{ "keyword", 'k', 2, O_IGNORED },
	{ NULL, 'd', 1, O_IGNORED },
	{ NULL, 0, 0, 0 }
};

struct options {
	const char *output;
	int check_format, check_header;
	int use_fuzzy, stats, verbose;
	int big_endian;
	int no_hash, no_convert, no_redundancy;
	unsigned align;
	const char *mode;           /* unsupported mode named on the line */
	const char **dirs;
	int ndirs;
};

static void
opt_cb(int id, const char *arg, void *ctx)
{
	struct options *o = ctx;

	switch (id) {
	case O_ALIGN: {
		char *e;
		unsigned long v = strtoul(arg, &e, 10);

		if (*arg == '\0' || *e != '\0' || v == 0 || v > 4096)
			die("invalid alignment '%s'", arg);
		o->align = (unsigned)v;
		break;
	}
	case O_CHECK:
		o->check_format = o->check_header = 1;
		break;
	case O_CHECK_FORMAT: o->check_format = 1; break;
	case O_CHECK_HEADER: o->check_header = 1; break;
	case O_DIRECTORY:
		o->dirs = xrealloc((void *)o->dirs,
		    (size_t)(o->ndirs + 1) * sizeof *o->dirs);
		o->dirs[o->ndirs++] = arg;
		break;
	case O_FUZZY: o->use_fuzzy = 1; break;
	case O_OUTPUT: o->output = arg; break;
	case O_STATS: o->stats = 1; break;
	case O_VERBOSE: o->verbose = 1; break;
	case O_NOHASH: o->no_hash = 1; break;
	case O_NOCONVERT: o->no_convert = 1; break;
	case O_NOREDUNDANCY: o->no_redundancy = 1; break;
	case O_ENDIAN:
		if (strcmp(arg, "big") == 0)
			o->big_endian = 1;
		else if (strcmp(arg, "little") == 0)
			o->big_endian = 0;
		else
			die("invalid byte order '%s' (use 'big' or 'little')",
			    arg);
		break;
	case O_UNSUPPORTED:
		o->mode = "this output mode";
		break;
	case O_HELP:
		printf(
"Usage: msgfmt [OPTION]... FILE.po...\n"
"\n"
"Compile PO message catalogs into binary .mo files.  Several input files\n"
"are merged into one catalog.  A FILE of '-' is read from standard input.\n"
"\n"
"  -o, --output-file=FILE   write the catalog to FILE ('-' is standard\n"
"                           output); the default is messages.mo\n"
"  -D, --directory=DIR      also look for input files in DIR\n"
"  -f, --use-fuzzy          include fuzzy translations\n"
"  -c, --check              same as --check-format --check-header\n"
"      --check-format       check the format strings of messages with a\n"
"                           format flag such as c-format\n"
"      --check-header       check the header entry and plural forms\n"
"      --statistics         print translation counts to standard error\n"
"  -v, --verbose            same counts as --statistics\n"
"  -a, --alignment=N        align strings in the output to N bytes\n"
"      --endianness=ORDER   write numbers as 'big' or 'little' endian\n"
"      --no-hash            leave the hash table out of the output\n"
"      --no-convert         keep the input charset instead of UTF-8\n"
"      --no-redundancy      leave out the pre-expanded forms of strings with\n"
"                           <PRIxNN> macros\n"
"      --strict             accepted, no effect\n"
"  -h, --help               display this help and exit\n"
"  -V, --version            output version information and exit\n"
"\n"
"Accepted and ignored: -C, --check-compatibility, --check-domain,\n"
"--check-accelerators.\n"
"Not supported: --java, --java2, --csharp, --csharp-resources, --tcl,\n"
"--qt, --desktop, --xml, -P, --stringtable-input, --properties-output,\n"
"--stringtable-output.\n");
		exit(0);
	case O_VERSION:
		print_version("msgfmt");
		exit(0);
	default:
		break;
	}
}

/* ---- input ---- */

static FILE *
open_input(const struct options *o, const char *name, const char **shown)
{
	int i;
	FILE *f;

	if (strcmp(name, "-") == 0) {
		*shown = "<stdin>";
		return stdin;
	}
	*shown = name;
	if (name[0] != '/') {
		for (i = 0; i < o->ndirs; i++) {
			struct buf b;

			buf_init(&b);
			buf_adds(&b, o->dirs[i]);
			buf_addc(&b, '/');
			buf_adds(&b, name);
			f = fopen(b.p, "rb");
			buf_free(&b);
			if (f != NULL)
				return f;
		}
	}
	f = fopen(name, "rb");
	if (f == NULL)
		die("cannot open '%s' for reading: %s", name, strerror(errno));
	return f;
}

/* ---- per-file charset handling ---- */

static int
convert_str(const char *cs, char **sp, const char *file, int line)
{
	struct buf b;
	int r;

	buf_init(&b);
	r = cs_to_utf8(cs, *sp, &b);
	if (r == 0) {
		free(*sp);
		*sp = b.p;
		return 0;
	}
	buf_free(&b);
	fflush(stdout);
	if (r == -1)
		fprintf(stderr, "%s:%d: input is not valid in \"%s\" "
		    "encoding\n", file, line, cs);
	else
		fprintf(stderr, "%s:%d: cannot convert from \"%s\" to "
		    "UTF-8\n", file, line, cs);
	exit(1);
}

/*
 * A message takes part in the checks and is written to the catalog if its
 * first translation is not empty and it is not fuzzy (or -f is given).
 * Other messages are only counted.  The header entry is not subject to the
 * fuzzy rule.
 */
static int
msg_kept(const struct options *o, const struct po_msg *m)
{
	if (m->str[0][0] == '\0')
		return 0;
	if (m->ctxt == NULL && m->msgid[0] == '\0')
		return 1;
	return !m->fuzzy || o->use_fuzzy;
}

/* Is there non-ASCII text in a message that is to be written? */
static int
any_non_ascii(const struct options *o, const struct po_list *l)
{
	size_t i;
	int j;

	for (i = 0; i < l->n; i++) {
		const struct po_msg *m = &l->v[i];

		if (!msg_kept(o, m))
			continue;
		if ((m->ctxt && cs_has_non_ascii(m->ctxt)) ||
		    cs_has_non_ascii(m->msgid) ||
		    (m->msgid_plural && cs_has_non_ascii(m->msgid_plural)))
			return 1;
		for (j = 0; j < m->nstr; j++)
			if (cs_has_non_ascii(m->str[j]))
				return 1;
	}
	return 0;
}

/* Warnings about the charset named (or not named) in the header. */
static void
charset_warn(const struct options *o, const char *file, struct po_list *l)
{
	struct po_msg *h = po_find_header(l);
	char *cs = h != NULL ? cs_header_charset(h->str[0]) : NULL;

	if (cs != NULL && strcmp(cs, "CHARSET") == 0)
		report_warning(file, 0, 0, "charset \"CHARSET\" in the header "
		    "is a placeholder; message conversion to the user's "
		    "charset might not work");
	else if (cs == NULL && h != NULL && !o->no_convert)
		report_warning(file, 0, 0, "the header has no charset; "
		    "message conversion to the user's charset will not work");
	free(cs);
}

/* Converts every string of L to UTF-8 and records that in the header. */
static void
charset_convert(const struct options *o, const char *file, struct po_list *l)
{
	struct po_msg *h = po_find_header(l);
	char *cs = h != NULL ? cs_header_charset(h->str[0]) : NULL;
	size_t i;
	int j;

	if (o->no_convert) {
		free(cs);
		return;
	}
	if (cs != NULL && strcmp(cs, "CHARSET") == 0) {
		char *nh;

		if (any_non_ascii(o, l)) {
			fflush(stdout);
			fprintf(stderr, "%s: %s: non-ASCII text but the "
			    "charset in the header is the placeholder "
			    "\"CHARSET\"\n", prog_name, file);
			exit(1);
		}
		nh = cs_header_set_charset(h->str[0], "UTF-8");
		free(h->str[0]);
		h->str[0] = nh;
		free(cs);
		return;
	}
	if (cs == NULL) {
		if (any_non_ascii(o, l)) {
			fflush(stdout);
			fprintf(stderr, "%s: %s: non-ASCII text but the "
			    "header entry has no charset\n", prog_name, file);
			exit(1);
		}
		return;
	}
	for (i = 0; i < l->n; i++) {
		struct po_msg *m = &l->v[i];

		if (!msg_kept(o, m))
			continue;
		if (m->ctxt)
			convert_str(cs, &m->ctxt, file, m->id_line);
		convert_str(cs, &m->msgid, file, m->id_line);
		if (m->msgid_plural)
			convert_str(cs, &m->msgid_plural, file, m->id_line);
		for (j = 0; j < m->nstr; j++)
			convert_str(cs, &m->str[j], file, m->line);
	}
	{
		char *nh = cs_header_set_charset(h->str[0], "UTF-8");

		free(h->str[0]);
		h->str[0] = nh;
	}
	free(cs);
}

/* ---- header and message checks ---- */

static const struct {
	const char *field;
	const char *dflt;     /* initial value left by a template, or NULL */
} hdr_fields[] = {
	{ "Project-Id-Version", "PACKAGE VERSION" },
	{ "PO-Revision-Date", "YEAR-MO-DA HO:MI+ZONE" },
	{ "Last-Translator", "FULL NAME <EMAIL@ADDRESS>" },
	{ "Language-Team", "LANGUAGE <LL@li.org>" },
	{ "MIME-Version", NULL },
	{ "Content-Type", "text/plain; charset=CHARSET" },
	{ "Content-Transfer-Encoding", NULL },
	{ "Language", "" }
};

/* Finds "FIELD:" at a line start; returns the value (after blanks). */
static const char *
hdr_get(const char *h, const char *field, size_t *vlen)
{
	size_t fl = strlen(field);
	const char *p = h;

	while (p != NULL && *p != '\0') {
		if (strncmp(p, field, fl) == 0 && p[fl] == ':') {
			const char *v = p + fl + 1, *e;

			while (*v == ' ' || *v == '\t')
				v++;
			e = strchr(v, '\n');
			*vlen = e != NULL ? (size_t)(e - v) : strlen(v);
			return v;
		}
		p = strchr(p, '\n');
		if (p != NULL)
			p++;
	}
	return NULL;
}

struct plural_info {
	int have;            /* nplurals and plural both present and valid */
	int nplurals;
	char *expr;
	int missing_np, missing_ex;   /* attribute absent */
	int bad_np, bad_ex;           /* attribute present but invalid */
	unsigned char few[64];        /* form used for at most 4 values of n */
	unsigned char unreachable[64];
};

static void
plural_info_free(struct plural_info *pi)
{
	free(pi->expr);
	pi->expr = NULL;
}

/* Reads the Plural-Forms field of header H into PI without reporting. */
static void
plural_info_load(const struct po_msg *h, struct plural_info *pi)
{
	size_t vl;
	const char *pf = hdr_get(h->str[0], "Plural-Forms", &vl);
	char *pfs, *np, *ex;

	pi->missing_np = pi->missing_ex = 1;
	if (pf == NULL)
		return;
	pfs = xstrndup(pf, vl);
	np = strstr(pfs, "nplurals=");
	ex = strstr(pfs, "plural=");
	/* "nplurals=" itself contains "plural=" */
	if (ex != NULL && np != NULL && ex == np + 1)
		ex = strstr(np + 2, "plural=");
	pi->missing_np = np == NULL;
	pi->missing_ex = ex == NULL;
	if (np != NULL) {
		char *e;
		long v = strtol(np + 9, &e, 10);

		if (e == np + 9 || v < 1 || v > 64)
			pi->bad_np = 1;
		else
			pi->nplurals = (int)v;
	}
	if (ex != NULL) {
		char *x = xstrdup(ex + 7), *semi = strchr(x, ';');

		if (semi != NULL)
			*semi = '\0';
		if (plural_valid(x))
			pi->expr = x;
		else {
			pi->bad_ex = 1;
			free(x);
		}
	}
	free(pfs);
	if (pi->expr != NULL && pi->nplurals > 0) {
		unsigned long n, r;
		int cnt[64] = { 0 }, ok = 1, i;

		pi->have = 1;
		for (n = 0; n <= 1000 && ok; n++) {
			if (plural_eval(pi->expr, n, &r) != 0 || r >= 64) {
				ok = 0;
				break;
			}
			cnt[r]++;
		}
		for (i = 0; ok && i < 64; i++) {
			pi->unreachable[i] = cnt[i] == 0;
			pi->few[i] = cnt[i] >= 1 && cnt[i] <= 4;
		}
	}
}

static void
check_header(const char *file, const struct po_msg *h, int plural_line,
    const struct plural_info *pi)
{
	if (pi->bad_np)
		report_error(file, h->line, 0, "invalid nplurals value in the "
		    "Plural-Forms field");
	if (pi->bad_ex)
		report_error(file, h->line, 0, "invalid plural expression");
	if (plural_line > 0) {
		if (pi->missing_ex) {
			report_note(file, plural_line, 0, "the catalog has "
			    "plural forms...");
			report_error(file, h->line, 0, "...but the header has "
			    "no \"plural=EXPRESSION\" attribute");
		}
		if (pi->missing_np) {
			report_note(file, plural_line, 0, "the catalog has "
			    "plural forms...");
			report_error(file, h->line, 0, "...but the header has "
			    "no \"nplurals=INTEGER\" attribute");
		}
	}
}

static void
check_header_fields(const char *file, const struct po_msg *h)
{
	size_t i;

	for (i = 0; i < sizeof hdr_fields / sizeof hdr_fields[0]; i++) {
		size_t vl;
		const char *v = hdr_get(h->str[0], hdr_fields[i].field, &vl);

		if (v == NULL)
			report_warning(file, h->line, 0, "header field '%s' "
			    "is missing", hdr_fields[i].field);
		else if (hdr_fields[i].dflt != NULL &&
		    strlen(hdr_fields[i].dflt) == vl &&
		    strncmp(v, hdr_fields[i].dflt, vl) == 0)
			report_warning(file, h->line, 0, "header field '%s' "
			    "still has its initial default value",
			    hdr_fields[i].field);
	}
}

/* 1 if S begins (END == 0) or ends (END == 1) with a newline. */
static int
nl_edge(const char *s, int end)
{
	size_t n = strlen(s);

	if (n == 0)
		return 0;
	return end ? s[n - 1] == '\n' : s[0] == '\n';
}

/*
 * Leading and trailing newlines must agree between the message ids and all
 * translations of an entry.  This check is always on.
 */
static void
check_newlines(const struct options *o, const struct po_msg *m)
{
	int e = 0, b = 0, i, bad = 0;

	if (m->msgid[0] == '\0' && m->ctxt == NULL)
		return;
	if ((m->fuzzy && !o->use_fuzzy) || m->str[0][0] == '\0')
		return;
	e = nl_edge(m->msgid, 1);
	b = nl_edge(m->msgid, 0);
	if (m->msgid_plural != NULL &&
	    (nl_edge(m->msgid_plural, 1) != e ||
	    nl_edge(m->msgid_plural, 0) != b))
		bad = 1;
	for (i = 0; i < m->nstr && !bad; i++)
		if (nl_edge(m->str[i], 1) != e || nl_edge(m->str[i], 0) != b)
			bad = 1;
	if (bad)
		report_error(m->file, m->line, 0, "'msgid' and 'msgstr' do not "
		    "both start and end with a newline, or both lack one");
}

/*
 * Checks the translations of M against its message id for one format
 * type.
 */
static void
check_format_kind(const struct options *o, const struct po_msg *m,
    const struct plural_info *pi, int kind)
{
	struct fspec id, st;
	char why[160];
	int i;

	(void)o;
	fk_parse(kind, m->msgid_plural != NULL ? m->msgid_plural : m->msgid, 1,
	    &id);
	if (!id.valid) {
		fspec_free(&id);
		return;
	}
	for (i = 0; i < m->nstr; i++) {
		int fewer = 0;
		char name[32];

		if (m->msgid_plural != NULL) {
			snprintf(name, sizeof name, "msgstr[%d]", i);
			/* without plural information any form may omit
			 * directives */
			fewer = m->nstr > 1;
			if (pi->have && i < 64) {
				if (pi->unreachable[i])
					continue;
				fewer = pi->few[i];
			}
		} else {
			snprintf(name, sizeof name, "msgstr");
		}
		fk_parse(kind, m->str[i], 0, &st);
		if (!st.valid) {
			report_error(m->file, m->line, 0, "%s is not a valid "
			    "%s, unlike %s (%s)", name, fk_label(kind),
			    m->msgid_plural ? "msgid_plural" : "msgid",
			    st.why);
		} else if (fk_compare(kind, &id, &st, fewer, why,
		    sizeof why)) {
			report_error(m->file, m->line, 0, "%s vs %s: %s",
			    m->msgid_plural ? "msgid_plural" : "msgid", name,
			    why);
		}
		fspec_free(&st);
	}
	fspec_free(&id);
}

static void
check_format_msg(const struct options *o, const struct po_msg *m,
    const struct plural_info *pi)
{
	int k;

	if (!msg_kept(o, m))
		return;
	for (k = 0; k < FK_COUNT; k++)
		if (m->fmt[k] > 0)
			check_format_kind(o, m, pi, k);
}

/*
 * Writes the header text H to B without its first "POT-Creation-Date:"
 * line.  The line must start at a line boundary and the name must be
 * spelled exactly; the whole line up to and including its newline goes.
 */
static void
add_header_text(struct buf *b, const char *h)
{
	static const char field[] = "POT-Creation-Date:";
	const char *p = h;

	while (*p != '\0') {
		const char *nl = strchr(p, '\n');

		if (strncmp(p, field, sizeof field - 1) == 0) {
			buf_addn(b, h, (size_t)(p - h));
			buf_adds(b, nl != NULL ? nl + 1 : "");
			return;
		}
		if (nl == NULL)
			break;
		p = nl + 1;
	}
	buf_adds(b, h);
}

/* ---- merging ---- */

struct entry {
	const struct po_msg *m;
	size_t seq;
	char *key;
	size_t keylen;
};

static int
entry_cmp(const void *a, const void *b)
{
	const struct entry *x = a, *y = b;
	int c = strcmp(x->key, y->key);

	if (c != 0)
		return c;
	return x->seq < y->seq ? -1 : x->seq > y->seq;
}

static char *
make_key(const struct po_msg *m, size_t *len)
{
	struct buf b;
	char *r;

	buf_init(&b);
	if (m->ctxt != NULL) {
		buf_adds(&b, m->ctxt);
		buf_addc(&b, 4);
	}
	buf_adds(&b, m->msgid);
	if (m->msgid_plural != NULL) {
		buf_addc(&b, 0);
		buf_adds(&b, m->msgid_plural);
	}
	*len = b.len;
	r = b.p;
	return r;
}

static struct entry *
build_entries(struct po_list *lists, int nfiles, size_t total, size_t *np)
{
	struct entry *ents = xcalloc(total ? total : 1, sizeof *ents);
	size_t n = 0, i;
	int fi;

	for (fi = 0; fi < nfiles; fi++)
		for (i = 0; i < lists[fi].n; i++) {
			struct entry *e = &ents[n];

			e->m = &lists[fi].v[i];
			e->seq = n++;
			e->key = make_key(e->m, &e->keylen);
		}
	qsort(ents, n, sizeof *ents, entry_cmp);
	*np = n;
	return ents;
}

static void
free_entries(struct entry *ents, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++)
		free(ents[i].key);
	free(ents);
}

struct mitem {
	struct mo_item it;
	int expanded;               /* 1: pre-expanded form, loses ties */
	size_t seq;
};

static int
mitem_cmp(const void *a, const void *b)
{
	const struct mitem *x = a, *y = b;
	int c = strcmp(x->it.key, y->it.key);

	if (c != 0)
		return c;
	if (x->expanded != y->expanded)
		return x->expanded - y->expanded;
	return x->seq < y->seq ? -1 : x->seq > y->seq;
}

/*
 * Adds the pre-expanded forms of the system-dependent messages to the
 * sorted ITEMS (N of them).  A form never replaces a message written
 * out in full, and the first form of a key wins.  The array has room for
 * all of them; the new count is returned.
 */
static size_t
merge_expansions(struct mo_item *items, size_t n, struct sd_state *sd)
{
	size_t ne, i, k, out = 0;
	const struct sd_expansion *ex = sd_expansions(sd, &ne);
	struct mitem *v = xcalloc(n + ne ? n + ne : 1, sizeof *v);

	for (i = 0; i < n; i++) {
		v[i].it = items[i];
		v[i].seq = i;
	}
	for (k = 0; k < ne; k++) {
		v[n + k].it.key = ex[k].key;
		v[n + k].it.keylen = ex[k].keylen;
		v[n + k].it.val = xstrndup(ex[k].val, ex[k].vallen);
		v[n + k].it.vallen = ex[k].vallen;
		v[n + k].expanded = 1;
		v[n + k].seq = n + k;
	}
	qsort(v, n + ne, sizeof *v, mitem_cmp);
	for (i = 0; i < n + ne; i++) {
		if (out > 0 && strcmp(v[i].it.key, items[out - 1].key) == 0) {
			free((void *)v[i].it.val);
			continue;
		}
		items[out++] = v[i].it;
	}
	free(v);
	return out;
}

static void
print_stats(unsigned tr, unsigned fz, unsigned un)
{
	fprintf(stderr, "%u translated message%s", tr, tr == 1 ? "" : "s");
	if (fz > 0)
		fprintf(stderr, ", %u fuzzy translation%s", fz,
		    fz == 1 ? "" : "s");
	if (un > 0)
		fprintf(stderr, ", %u untranslated message%s", un,
		    un == 1 ? "" : "s");
	fputs(".\n", stderr);
}

static void
fatal_summary(void)
{
	fflush(stdout);
	fprintf(stderr, "%s: found %d fatal error%s\n", prog_name,
	    error_count, error_count == 1 ? "" : "s");
}

int
main(int argc, char **argv)
{
	struct options o;
	char **files;
	int nfiles, fi;
	struct po_list *lists;
	char **texts;
	size_t i, total = 0, nent = 0;
	struct entry *ents = NULL;
	struct mo_item *items = NULL;
	size_t nitems = 0, nexp = 0;
	struct sd_state *sd = NULL;
	struct mo_sysdep sdt = { NULL, 0, NULL, NULL, 0, 0 };
	unsigned tr = 0, fz = 0, un = 0;
	int header_fatal = 0, hard = 0;
	struct plural_info *pinfo;
	FILE *out;
	const char *outname;
	struct mo_opts mo;
	int rc = 0;

	prog_name = "msgfmt";
	memset(&o, 0, sizeof o);
	o.big_endian = -1;
	o.align = 1;
	files = opt_parse(argc, argv, optdefs, opt_cb, &o, &nfiles);
	if (o.mode != NULL) {
		fprintf(stderr, "%s: the requested output mode (--java, "
		    "--csharp, --tcl, --qt, --xml, --desktop or a "
		    "properties/stringtable mode) is not supported by "
		    "msgc\n", prog_name);
		free(files);
		free((void *)o.dirs);
		return 1;
	}
	if (nfiles == 0) {
		free(files);
		free((void *)o.dirs);
		usage_error("no input file given");
	}

	lists = xcalloc((size_t)nfiles, sizeof *lists);
	texts = xcalloc((size_t)nfiles, sizeof *texts);
	pinfo = xcalloc((size_t)nfiles, sizeof *pinfo);

	/* parse; charset conversion happens first so that sorting and
	 * duplicate detection see UTF-8 text */
	for (fi = 0; fi < nfiles; fi++) {
		const char *shown;
		FILE *f = open_input(&o, files[fi], &shown);
		size_t len;
		const char *fname = f == stdin ? "<stdin>" : files[fi];

		texts[fi] = read_stream(f, &len);
		if (texts[fi] == NULL)
			die("error reading '%s': %s", shown, strerror(errno));
		if (f != stdin)
			fclose(f);
		if (po_parse(fname, texts[fi], len, &lists[fi]) == 0)
			charset_warn(&o, fname, &lists[fi]);
		total += lists[fi].n;
	}
	/* Problems found so far stop the output, but the header checks
	 * below still run so that every problem is reported at once. */

	/* duplicates are found on the text as written */
	ents = build_entries(lists, nfiles, total, &nent);
	for (i = 1; i < nent; i++)
		if (strcmp(ents[i].key, ents[i - 1].key) == 0) {
			report_error(ents[i].m->file, ents[i].m->id_line, 0,
			    "duplicate message definition");
			report_note(ents[i - 1].m->file, ents[i - 1].m->line,
			    0, "...this is the location of the first "
			    "definition");
		}
	free_entries(ents, nent);
	ents = NULL;
	nent = 0;
	hard = error_count > 0;

	/* header and message checks */
	for (fi = 0; fi < nfiles; fi++) {
		struct po_list *l = &lists[fi];
		const char *fname = lists[fi].n > 0 ? l->v[0].file : files[fi];
		struct po_msg *h = po_find_header(l);
		int plural_line = 0, nplurals_reported = 0;

		/* only plural entries that are written count */
		for (i = 0; i < l->n; i++)
			if (l->v + i != h && l->v[i].msgid_plural != NULL &&
			    msg_kept(&o, &l->v[i])) {
				plural_line = l->v[i].line;
				break;
			}
		/* like the reference, plural forms are examined only with
		 * --check-header */
		if (h != NULL && o.check_header)
			plural_info_load(h, &pinfo[fi]);
		if (o.check_header) {
			if (h == NULL) {
				fflush(stdout);
				fprintf(stderr, "%s: %s: warning: PO file "
				    "header missing or invalid\n", prog_name,
				    fname);
				fprintf(stderr, "%s: %s: warning: charset "
				    "conversion will not work\n", prog_name,
				    fname);
				error_count++;
				header_fatal = 1;
			} else {
				check_header(fname, h, plural_line, &pinfo[fi]);
				check_header_fields(fname, h);
			}
		}
		for (i = 0; i < l->n; i++) {
			struct po_msg *m = &l->v[i];

			if (m == h)
				continue;
			/* one report per catalog, at the first such message */
			if (o.check_header && pinfo[fi].have &&
			    m->msgid_plural != NULL && msg_kept(&o, m) &&
			    m->nstr != pinfo[fi].nplurals &&
			    !nplurals_reported) {
				nplurals_reported = 1;
				report_note(fname, h->line, 0, "the header "
				    "declares nplurals=%d...", pinfo[fi].nplurals);
				report_error(fname, m->line, 0, "...but this "
				    "message has %d plural form%s", m->nstr,
				    m->nstr == 1 ? "" : "s");
			}
			check_newlines(&o, m);
			if (o.check_format)
				check_format_msg(&o, m, &pinfo[fi]);
		}
	}
	if (header_fatal || hard)
		goto fatal;

	/* convert to UTF-8, then sort */
	for (fi = 0; fi < nfiles; fi++)
		charset_convert(&o, lists[fi].n > 0 ? lists[fi].v[0].file :
		    files[fi], &lists[fi]);
	ents = build_entries(lists, nfiles, total, &nent);

	/* system-dependent strings, in the order of the input */
	sd = sd_new();
	for (fi = 0; fi < nfiles; fi++)
		for (i = 0; i < lists[fi].n; i++) {
			struct po_msg *m = &lists[fi].v[i];

			if (m->ctxt == NULL && m->msgid[0] == '\0')
				continue;
			if (m->c_format > 0 && m->str[0][0] != '\0' &&
			    (!m->fuzzy || o.use_fuzzy))
				sd_message(sd, m, !o.no_redundancy);
		}
	sd_expansions(sd, &nexp);

	items = xcalloc(total + nexp ? total + nexp : 1, sizeof *items);
	/* ents is sorted by key already */
	for (i = 0; i < nent; i++) {
		const struct po_msg *m = ents[i].m;
		int is_hdr = m->ctxt == NULL && m->msgid[0] == '\0';
		int translated = m->str[0][0] != '\0';
		struct buf v;
		int j;

		if (!is_hdr) {
			if (!translated)
				un++;
			else if (m->fuzzy)
				fz++;
			else
				tr++;
		}
		if (!translated)
			continue;
		if (m->fuzzy && !is_hdr && !o.use_fuzzy)
			continue;
		if (m->sysdep)
			continue;
		buf_init(&v);
		if (is_hdr) {
			add_header_text(&v, m->str[0]);
		} else {
			for (j = 0; j < m->nstr; j++) {
				if (j > 0)
					buf_addc(&v, 0);
				buf_adds(&v, m->str[j]);
			}
		}
		items[nitems].key = ents[i].key;
		items[nitems].keylen = ents[i].keylen;
		items[nitems].val = v.p;
		items[nitems].vallen = v.len;
		nitems++;
	}
	if (nexp > 0)
		nitems = merge_expansions(items, nitems, sd);
	/* check failures are reported but the catalog is still written */
	if (error_count > 0) {
		fatal_summary();
		rc = 1;
	}
	if (o.stats || o.verbose)
		print_stats(tr, fz, un);

	sd_table(sd, &sdt);
	if (nitems > 0 || sdt.n > 0) {
		outname = o.output != NULL ? o.output : "messages.mo";
		if (strcmp(outname, "-") == 0) {
			out = stdout;
		} else {
			out = fopen(outname, "wb");
			if (out == NULL) {
				fprintf(stderr, "%s: cannot create output file "
				    "'%s': %s\n", prog_name, outname,
				    strerror(errno));
				rc = 1;
				goto cleanup;
			}
		}
		mo.big_endian = o.big_endian;
		mo.no_hash = o.no_hash;
		mo.align = o.align;
		if (mo_write(out, items, nitems, &mo, &sdt) != 0 ||
		    fflush(out) != 0) {
			fprintf(stderr, "%s: error writing '%s': %s\n",
			    prog_name, outname, strerror(errno));
			rc = 1;
		}
		if (out != stdout && fclose(out) != 0 && rc == 0) {
			fprintf(stderr, "%s: error writing '%s': %s\n",
			    prog_name, outname, strerror(errno));
			rc = 1;
		}
	}
	goto cleanup;

fatal:
	fatal_summary();
	rc = 1;
cleanup:
	for (i = 0; i < nitems; i++)
		free((void *)items[i].val);
	free(items);
	sd_free(sd);
	free_entries(ents, nent);
	for (fi = 0; fi < nfiles; fi++) {
		po_list_free(&lists[fi]);
		free(texts[fi]);
		plural_info_free(&pinfo[fi]);
	}
	free(lists);
	free(texts);
	free(pinfo);
	free(files);
	free((void *)o.dirs);
	return rc;
}
