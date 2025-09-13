/* SPDX-License-Identifier: 0BSD */
#ifndef MSGC_PO_H
#define MSGC_PO_H

#include <stddef.h>

#include "fmtkind.h"

/* One catalog entry.  All strings are NUL-terminated and unescaped. */
struct po_msg {
	char *ctxt;          /* msgctxt, or NULL */
	char *msgid;
	char *msgid_plural;  /* or NULL */
	char **str;          /* msgstr (nstr == 1) or msgstr[0..nstr-1] */
	int nstr;
	int fuzzy;
	int c_format;        /* 1: c-format, -1: no-c-format, 0: absent */
	signed char fmt[FK_COUNT];   /* the same for every format type */
	int line;            /* line of the first msgstr */
	int id_line;         /* line of msgid */
	int sysdep;          /* set by msgfmt: written as a sysdep string */
	const char *file;    /* name used in diagnostics (not owned) */
};

struct po_list {
	struct po_msg *v;
	size_t n;
	size_t cap;
};

/*
 * Parses TEXT (LEN bytes) as a PO file named FNAME.  Appends entries to
 * OUT.  Obsolete ("#~") lines are ignored.  Syntax problems are reported
 * through report_error(); the number of problems found is returned.
 */
int po_parse(const char *fname, const char *text, size_t len,
    struct po_list *out);

void po_list_free(struct po_list *l);

/* The header entry (empty msgid, no context), or NULL. */
struct po_msg *po_find_header(struct po_list *l);

/* Writes one entry in PO syntax (no comments except the fuzzy flag). */
struct buf;
void po_format_msg(struct buf *b, const struct po_msg *m);

#endif
