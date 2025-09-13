/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fmtkind.h"
#include "util.h"

/* ---- argument lists ---- */

void
fspec_init(struct fspec *f)
{
	memset(f, 0, sizeof *f);
	f->valid = 1;
}

void
fspec_free(struct fspec *f)
{
	size_t i;

	for (i = 0; i < f->n; i++)
		free(f->arg[i].name);
	free(f->arg);
	f->arg = NULL;
	f->n = f->cap = 0;
}

void
fspec_fail(struct fspec *f, const char *msg)
{
	if (!f->valid)
		return;
	f->valid = 0;
	snprintf(f->why, sizeof f->why, "%s", msg);
}

/* Makes room for an entry at index AT. */
static struct fk_arg *
insert_at(struct fspec *f, size_t at)
{
	if (f->n == f->cap) {
		f->cap = f->cap ? f->cap * 2 : 8;
		f->arg = xrealloc(f->arg, f->cap * sizeof *f->arg);
	}
	memmove(f->arg + at + 1, f->arg + at, (f->n - at) * sizeof *f->arg);
	f->n++;
	memset(&f->arg[at], 0, sizeof f->arg[at]);
	return &f->arg[at];
}

int
fspec_add_pos(struct fspec *f, unsigned long pos, unsigned type)
{
	size_t i = f->n;
	struct fk_arg *a;

	/* arguments mostly arrive in increasing order */
	while (i > 0 && f->arg[i - 1].pos > pos)
		i--;
	if (i > 0 && f->arg[i - 1].pos == pos) {
		if (f->arg[i - 1].type != type) {
			fspec_fail(f, "an argument is used with conflicting "
			    "types");
			return 0;
		}
		return 1;
	}
	a = insert_at(f, i);
	a->pos = pos;
	a->type = type;
	return 1;
}

int
fspec_add_name(struct fspec *f, const char *name, size_t len, unsigned type)
{
	size_t i;
	struct fk_arg *a;

	for (i = 0; i < f->n; i++) {
		int c = strncmp(f->arg[i].name, name, len);

		if (c == 0 && f->arg[i].name[len] != '\0')
			c = 1;
		if (c == 0) {
			if (f->arg[i].type != type) {
				fspec_fail(f, "a name is used with "
				    "conflicting types");
				return 0;
			}
			return 1;
		}
		if (c > 0)
			break;
	}
	a = insert_at(f, i);
	a->name = xstrndup(name, len);
	a->type = type;
	return 1;
}

/* ---- the table of types ---- */

typedef int (*cmp_fn)(const struct fspec *, const struct fspec *, int,
    char *, unsigned);

static int cmp_pos(const struct fspec *, const struct fspec *, int, char *,
    unsigned);
static int cmp_qt(const struct fspec *, const struct fspec *, int, char *,
    unsigned);
static int cmp_gcc(const struct fspec *, const struct fspec *, int, char *,
    unsigned);
static int cmp_gfc(const struct fspec *, const struct fspec *, int, char *,
    unsigned);
static int cmp_names(const struct fspec *, const struct fspec *, int, char *,
    unsigned);

static const struct kind_def {
	const char *label;
	void (*parse)(const char *, int, struct fspec *);
	cmp_fn cmp;
	int lenient;      /* plural forms for few values of n may drop args */
} kinds[FK_COUNT] = {
	{ "C format string", fk_parse_c, cmp_pos, 1 },
	{ "GCC internal format string", fk_parse_gcc, cmp_gcc, 1 },
	{ "GFC internal format string", fk_parse_gfc, cmp_gfc, 1 },
	{ "Perl format string", fk_parse_perl, cmp_pos, 1 },
	{ "Perl brace format string", fk_parse_perl_brace, cmp_names, 1 },
	{ "Objective C format string", fk_parse_objc, cmp_pos, 1 },
	{ "Tcl format string", fk_parse_tcl, cmp_pos, 1 },
	{ "shell printf format string", fk_parse_sh_printf, cmp_pos, 1 },
	{ "awk format string", fk_parse_awk, cmp_pos, 1 },
	{ "PHP format string", fk_parse_php, cmp_pos, 1 },
	{ "librep format string", fk_parse_librep, cmp_pos, 1 },
	{ "Modula-2 format string", fk_parse_modula2, cmp_pos, 1 },
	{ "YCP format string", fk_parse_ycp, cmp_pos, 1 },
	{ "Smalltalk format string", fk_parse_smalltalk, cmp_pos, 1 },
	{ "Qt format string", fk_parse_qt, cmp_qt, 0 },
};

const char *
fk_label(int kind)
{
	return kinds[kind].label;
}

void
fk_parse(int kind, const char *s, int is_msgid, struct fspec *out)
{
	fspec_init(out);
	kinds[kind].parse(s, is_msgid, out);
}

int
fk_compare(int kind, const struct fspec *id, const struct fspec *str,
    int fewer_ok, char *buf, unsigned buflen)
{
	return kinds[kind].cmp(id, str, fewer_ok && kinds[kind].lenient, buf,
	    buflen);
}

/* ---- comparison ---- */

/* Arguments identified by number: both lists must name the same ones. */
static int
cmp_pos(const struct fspec *id, const struct fspec *str, int fewer_ok,
    char *buf, unsigned buflen)
{
	size_t i = 0, j = 0;

	while (i < id->n || j < str->n) {
		if (j == str->n || (i < id->n && id->arg[i].pos <
		    str->arg[j].pos)) {
			if (!fewer_ok) {
				snprintf(buf, buflen, "the translation has "
				    "no argument %lu", id->arg[i].pos);
				return 1;
			}
			i++;
		} else if (i == id->n || str->arg[j].pos <
		    id->arg[i].pos) {
			snprintf(buf, buflen, "the translation has an "
			    "argument %lu that the original lacks",
			    str->arg[j].pos);
			return 1;
		} else {
			if (id->arg[i].type != str->arg[j].type) {
				snprintf(buf, buflen, "format specifications "
				    "differ for argument %lu",
				    id->arg[i].pos);
				return 1;
			}
			i++;
			j++;
		}
	}
	return 0;
}

/*
 * Named placeholders: every name of the original must occur in the
 * translation; the translation may use more.
 */
static int
cmp_names(const struct fspec *id, const struct fspec *str, int fewer_ok,
    char *buf, unsigned buflen)
{
	size_t i, j;

	if (fewer_ok)
		return 0;
	for (i = 0; i < id->n; i++) {
		for (j = 0; j < str->n; j++)
			if (strcmp(id->arg[i].name, str->arg[j].name) == 0)
				break;
		if (j == str->n) {
			snprintf(buf, buflen, "the translation lacks the "
			    "placeholder '%s'", id->arg[i].name);
			return 1;
		}
	}
	return 0;
}

static int
cmp_gfc(const struct fspec *id, const struct fspec *str, int fewer_ok,
    char *buf, unsigned buflen)
{
	if (fk_gfc_flags_differ(id, str)) {
		snprintf(buf, buflen, "only one of them uses %%C");
		return 1;
	}
	return cmp_pos(id, str, fewer_ok, buf, buflen);
}

static int
cmp_gcc(const struct fspec *id, const struct fspec *str, int fewer_ok,
    char *buf, unsigned buflen)
{
	if (fk_gcc_flags_differ(id, str)) {
		snprintf(buf, buflen, "only one of them uses %%C or %%m");
		return 1;
	}
	return cmp_pos(id, str, fewer_ok, buf, buflen);
}

static int
cmp_qt(const struct fspec *id, const struct fspec *str, int fewer_ok,
    char *buf, unsigned buflen)
{
	if (fk_qt_not_simple(id, str)) {
		snprintf(buf, buflen, "the translation uses an L flag or a "
		    "two-digit number, the original does not");
		return 1;
	}
	return cmp_pos(id, str, fewer_ok, buf, buflen);
}
