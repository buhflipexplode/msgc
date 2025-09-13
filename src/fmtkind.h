/* SPDX-License-Identifier: 0BSD */
/*
 * Format types that msgfmt --check-format knows.  A catalog entry marked
 * "NAME-format" is checked as a string of that type: the message id (or the
 * plural id) and every translation are reduced to a list of arguments, and
 * the lists are compared.
 */
#ifndef MSGC_FMTKIND_H
#define MSGC_FMTKIND_H

#include <stddef.h>

enum fmt_kind {
	FK_C,
	FK_GCC_INTERNAL,
	FK_GFC_INTERNAL,
	FK_PERL,
	FK_PERL_BRACE,
	FK_OBJC,
	FK_TCL,
	FK_SH_PRINTF,
	FK_AWK,
	FK_PHP,
	FK_LIBREP,
	FK_MODULA2,
	FK_YCP,
	FK_SMALLTALK,
	FK_QT,
	FK_COUNT
};

/* One argument of a format string, or one named placeholder. */
struct fk_arg {
	unsigned long pos;   /* argument number (positional types) */
	char *name;          /* placeholder name (named types), else NULL */
	unsigned type;       /* class of the argument; equal classes agree */
};

/*
 * The arguments of a format string, sorted by position (or by name).
 * "valid" is 0 for a string that is not a usable string of its type; WHY
 * then says what is wrong.
 */
struct fspec {
	int valid;
	char why[96];
	unsigned flags;      /* type specific marks (see the parsers) */
	size_t n;
	size_t cap;
	struct fk_arg *arg;
};

void fspec_init(struct fspec *f);
void fspec_free(struct fspec *f);
/* Marks F invalid with the reason MSG (the first reason is kept). */
void fspec_fail(struct fspec *f, const char *msg);
/*
 * Adds an argument.  A position or name that is already there must have
 * the same type, otherwise F becomes invalid ("conflicting types"); the
 * return value is 0 in that case.  NAME is copied.
 */
int fspec_add_pos(struct fspec *f, unsigned long pos, unsigned type);
int fspec_add_name(struct fspec *f, const char *name, size_t len,
    unsigned type);

/* Looks up a flag word such as "gcc-internal-format"; -1 if unknown. */
int fk_find(const char *word, size_t n);
const char *fk_flag(int kind);       /* "c-format" */
const char *fk_label(int kind);      /* "C format string" */

/*
 * Parses S, a message id (IS_MSGID) or a translation, as a string of type
 * KIND.
 */
void fk_parse(int kind, const char *s, int is_msgid, struct fspec *out);

/*
 * Compares the arguments of the message id and of a translation.  With
 * FEWER_OK a translation of a plural form that is selected for a few values
 * of n may leave arguments out (for the types that allow it).  Returns 0
 * when they agree, or a text in BUF.
 */
int fk_compare(int kind, const struct fspec *id, const struct fspec *str,
    int fewer_ok, char *buf, unsigned buflen);

/* Per-type parsers, one file each. */
void fk_parse_c(const char *s, int is_msgid, struct fspec *out);
void fk_parse_gcc(const char *s, int is_msgid, struct fspec *out);
void fk_parse_gfc(const char *s, int is_msgid, struct fspec *out);
int fk_gfc_flags_differ(const struct fspec *id, const struct fspec *str);
int fk_gcc_flags_differ(const struct fspec *id, const struct fspec *str);
void fk_parse_perl(const char *s, int is_msgid, struct fspec *out);
void fk_parse_perl_brace(const char *s, int is_msgid, struct fspec *out);
void fk_parse_objc(const char *s, int is_msgid, struct fspec *out);
void fk_parse_tcl(const char *s, int is_msgid, struct fspec *out);
void fk_parse_sh_printf(const char *s, int is_msgid, struct fspec *out);
void fk_parse_awk(const char *s, int is_msgid, struct fspec *out);
void fk_parse_php(const char *s, int is_msgid, struct fspec *out);
void fk_parse_librep(const char *s, int is_msgid, struct fspec *out);
void fk_parse_modula2(const char *s, int is_msgid, struct fspec *out);
void fk_parse_ycp(const char *s, int is_msgid, struct fspec *out);
void fk_parse_smalltalk(const char *s, int is_msgid, struct fspec *out);
void fk_parse_qt(const char *s, int is_msgid, struct fspec *out);
int fk_qt_not_simple(const struct fspec *id, const struct fspec *str);

#endif
