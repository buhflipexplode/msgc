/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"
#include "version.h"

const char *prog_name = "msgc";
int error_count;

void
die(const char *fmt, ...)
{
	va_list ap;

	fflush(stdout);
	fprintf(stderr, "%s: ", prog_name);
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fputc('\n', stderr);
	exit(1);
}

void *
xmalloc(size_t n)
{
	void *p = malloc(n ? n : 1);

	if (p == NULL)
		die("out of memory");
	return p;
}

void *
xcalloc(size_t n, size_t m)
{
	void *p = calloc(n ? n : 1, m ? m : 1);

	if (p == NULL)
		die("out of memory");
	return p;
}

void *
xrealloc(void *p, size_t n)
{
	p = realloc(p, n ? n : 1);
	if (p == NULL)
		die("out of memory");
	return p;
}

char *
xstrndup(const char *s, size_t n)
{
	char *p = xmalloc(n + 1);

	memcpy(p, s, n);
	p[n] = '\0';
	return p;
}

char *
xstrdup(const char *s)
{
	return xstrndup(s, strlen(s));
}

static void
report(const char *kind, const char *file, int line, int col,
    const char *fmt, va_list ap)
{
	fflush(stdout);
	if (file != NULL) {
		fprintf(stderr, "%s:", file);
		if (line > 0)
			fprintf(stderr, "%d:", line);
		if (line > 0 && col > 0)
			fprintf(stderr, "%d:", col);
		fputc(' ', stderr);
	} else {
		fprintf(stderr, "%s: ", prog_name);
	}
	if (kind != NULL)
		fprintf(stderr, "%s: ", kind);
	vfprintf(stderr, fmt, ap);
	fputc('\n', stderr);
}

void
report_error(const char *file, int line, int col, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	report(NULL, file, line, col, fmt, ap);
	va_end(ap);
	error_count++;
}

void
report_note(const char *file, int line, int col, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	report(NULL, file, line, col, fmt, ap);
	va_end(ap);
}

void
report_warning(const char *file, int line, int col, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	report("warning", file, line, col, fmt, ap);
	va_end(ap);
}

void
buf_init(struct buf *b)
{
	b->cap = 64;
	b->len = 0;
	b->p = xmalloc(b->cap);
	b->p[0] = '\0';
}

static void
buf_reserve(struct buf *b, size_t extra)
{
	size_t need = b->len + extra + 1;

	if (need <= b->cap)
		return;
	while (b->cap < need)
		b->cap *= 2;
	b->p = xrealloc(b->p, b->cap);
}

void
buf_addn(struct buf *b, const char *s, size_t n)
{
	buf_reserve(b, n);
	if (n > 0)
		memcpy(b->p + b->len, s, n);
	b->len += n;
	b->p[b->len] = '\0';
}

void
buf_adds(struct buf *b, const char *s)
{
	buf_addn(b, s, strlen(s));
}

void
buf_addc(struct buf *b, int c)
{
	buf_reserve(b, 1);
	b->p[b->len++] = (char)c;
	b->p[b->len] = '\0';
}

void
buf_printf(struct buf *b, const char *fmt, ...)
{
	char tmp[512];
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = vsnprintf(tmp, sizeof tmp, fmt, ap);
	va_end(ap);
	if (n < 0)
		die("formatting error");
	if ((size_t)n < sizeof tmp) {
		buf_addn(b, tmp, (size_t)n);
		return;
	}
	buf_reserve(b, (size_t)n);
	va_start(ap, fmt);
	vsnprintf(b->p + b->len, (size_t)n + 1, fmt, ap);
	va_end(ap);
	b->len += (size_t)n;
}

void
buf_free(struct buf *b)
{
	free(b->p);
	b->p = NULL;
	b->len = b->cap = 0;
}

char *
read_stream(FILE *f, size_t *len)
{
	struct buf b;
	char tmp[8192];
	size_t n;
	char *r;

	buf_init(&b);
	while ((n = fread(tmp, 1, sizeof tmp, f)) > 0)
		buf_addn(&b, tmp, n);
	if (ferror(f)) {
		buf_free(&b);
		return NULL;
	}
	*len = b.len;
	r = b.p;
	return r;
}

const char *
base_name(const char *path)
{
	const char *s = strrchr(path, '/');

	return s != NULL ? s + 1 : path;
}

void
usage_error(const char *fmt, ...)
{
	va_list ap;

	fflush(stdout);
	fprintf(stderr, "%s: ", prog_name);
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fprintf(stderr, "\nTry '%s --help' for more information.\n",
	    prog_name);
	exit(1);
}

void
print_version(const char *name)
{
	/*
	 * The first number on the first line must be the compatibility
	 * version: build-system probes take the first number they find.
	 */
	printf("%s (msgc, gettext-compatible) %s\n", name, MSGC_COMPAT_VERSION);
	printf("msgc %s, a clean-room implementation of the gettext tools "
	    "that Curve Linux\npackage builds need.\n", MSGC_VERSION);
	printf("License 0BSD: you may use, copy, modify and distribute it "
	    "with or without fee.\nThere is NO WARRANTY.\n");
}

/* ---- option parsing ---- */

static const struct opt_def *
find_long(const struct opt_def *defs, const char *name, size_t nlen,
    int *ambiguous)
{
	const struct opt_def *d, *hit = NULL;

	*ambiguous = 0;
	for (d = defs; d->lname != NULL || d->sname != 0; d++) {
		if (d->lname == NULL)
			continue;
		if (strlen(d->lname) == nlen &&
		    memcmp(d->lname, name, nlen) == 0)
			return d;
	}
	for (d = defs; d->lname != NULL || d->sname != 0; d++) {
		if (d->lname == NULL || strncmp(d->lname, name, nlen) != 0)
			continue;
		if (hit != NULL && hit->id != d->id) {
			*ambiguous = 1;
			return NULL;
		}
		hit = d;
	}
	return hit;
}

int opt_stop_at_operand;

char **
opt_parse(int argc, char **argv, const struct opt_def *defs,
    void (*cb)(int id, const char *arg, void *ctx), void *ctx, int *nops)
{
	char **ops = xmalloc(((size_t)argc + 1) * sizeof *ops);
	int n = 0, i;
	int only_ops = 0;

	for (i = 1; i < argc; i++) {
		char *a = argv[i];

		if (only_ops || a[0] != '-' || a[1] == '\0') {
			ops[n++] = a;
			if (opt_stop_at_operand)
				only_ops = 1;
			continue;
		}
		if (a[1] == '-') {
			const struct opt_def *d;
			const char *eq;
			size_t nlen;
			int amb;

			if (a[2] == '\0') {
				only_ops = 1;
				continue;
			}
			eq = strchr(a + 2, '=');
			nlen = eq != NULL ? (size_t)(eq - (a + 2)) :
			    strlen(a + 2);
			d = find_long(defs, a + 2, nlen, &amb);
			if (d == NULL) {
				free(ops);
				usage_error(amb ? "option '%s' is ambiguous" :
				    "unrecognized option '%s'", a);
			}
			if (d->arg == 0) {
				if (eq != NULL) {
					free(ops);
					usage_error("option '--%s' doesn't "
					    "allow an argument", d->lname);
				}
				cb(d->id, NULL, ctx);
			} else if (eq != NULL) {
				cb(d->id, eq + 1, ctx);
			} else if (d->arg == 1) {
				if (i + 1 >= argc) {
					free(ops);
					usage_error("option '--%s' requires "
					    "an argument", d->lname);
				}
				cb(d->id, argv[++i], ctx);
			} else {
				cb(d->id, NULL, ctx);
			}
			continue;
		}
		/* cluster of short options */
		{
			const char *p = a + 1;

			while (*p != '\0') {
				const struct opt_def *d;

				for (d = defs; d->lname != NULL ||
				    d->sname != 0; d++)
					if (d->sname == (unsigned char)*p)
						break;
				if (d->lname == NULL && d->sname == 0) {
					char c = *p;

					free(ops);
					usage_error("invalid option -- '%c'",
					    c);
				}
				p++;
				if (d->arg == 0 || (d->arg == 2 &&
				    *p == '\0')) {
					cb(d->id, NULL, ctx);
					continue;
				}
				if (*p != '\0') {
					cb(d->id, p, ctx);
				} else if (d->arg == 1 && i + 1 < argc) {
					cb(d->id, argv[++i], ctx);
				} else {
					int c = d->sname;

					free(ops);
					usage_error("option requires an "
					    "argument -- '%c'", c);
				}
				break;
			}
		}
	}
	ops[n] = NULL;
	*nops = n;
	return ops;
}
