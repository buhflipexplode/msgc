/* SPDX-License-Identifier: 0BSD */
#ifndef MSGC_FMTCHECK_H
#define MSGC_FMTCHECK_H

#define CFMT_MAXARGS 64

/* Argument list of a C format string. */
struct cfmt {
	int valid;               /* 0: not a usable format string */
	char why[96];            /* reason when !valid */
	int n;                   /* number of arguments */
	unsigned short type[CFMT_MAXARGS];
};

void cfmt_parse(const char *s, struct cfmt *out);

/*
 * Compares the argument lists of MSGID and MSGSTR.  When FEWER_OK is set
 * the translation may use a prefix of the original's arguments (used for a
 * plural form that is only selected for n == 1).  Returns 0 when they
 * agree, or a diagnostic text in BUF.
 */
int cfmt_compare(const struct cfmt *id, const struct cfmt *str, int fewer_ok,
    char *buf, unsigned buflen);

#endif
