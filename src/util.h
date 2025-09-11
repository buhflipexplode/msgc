/* SPDX-License-Identifier: 0BSD */
#ifndef MSGC_UTIL_H
#define MSGC_UTIL_H

#include <stddef.h>
#include <stdio.h>

extern const char *prog_name;      /* basename used in diagnostics */
extern int error_count;            /* diagnostics reported by report_error */

void die(const char *fmt, ...);
void *xmalloc(size_t n);
void *xcalloc(size_t n, size_t m);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);

/* "FILE:LINE[:COL]: message"; LINE or COL of 0 are omitted. */
void report_error(const char *file, int line, int col, const char *fmt, ...);
/* Like report_error but not counted (a continuation line). */
void report_note(const char *file, int line, int col, const char *fmt, ...);
void report_warning(const char *file, int line, int col, const char *fmt,
    ...);

/* Growable byte buffer; the contents are always followed by a NUL. */
struct buf {
	char *p;
	size_t len;
	size_t cap;
};
void buf_init(struct buf *b);
void buf_addn(struct buf *b, const char *s, size_t n);
void buf_adds(struct buf *b, const char *s);
void buf_addc(struct buf *b, int c);
void buf_printf(struct buf *b, const char *fmt, ...);
void buf_free(struct buf *b);

/* Read a whole stream (NULL on a read error). Caller frees. */
char *read_stream(FILE *f, size_t *len);

/* Command-line option table shared by all programs. */
struct opt_def {
	const char *lname;  /* long name without dashes, or NULL */
	int sname;          /* short option character, or 0 */
	int arg;            /* 0 none, 1 required, 2 optional (long: =ARG) */
	int id;             /* value passed to the callback */
};
/* When non-zero, the first operand ends the options (set before opt_parse). */
extern int opt_stop_at_operand;

/*
 * Parses argv (options may follow operands).  For every option calls
 * cb(id, arg, ctx).  Returns the operands as a malloc'ed array of
 * pointers into argv; *nops is their number.  Unknown options and missing
 * arguments are fatal.
 */
char **opt_parse(int argc, char **argv, const struct opt_def *defs,
    void (*cb)(int id, const char *arg, void *ctx), void *ctx, int *nops);

/* Final path component of argv[0]. */
const char *base_name(const char *path);

/* Print the standard "--version" text for a program. */
void print_version(const char *name);

/* "Try 'NAME --help' ..." and exit status 1. */
void usage_error(const char *fmt, ...);

#endif
