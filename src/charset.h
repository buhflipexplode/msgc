/* SPDX-License-Identifier: 0BSD */
#ifndef MSGC_CHARSET_H
#define MSGC_CHARSET_H

#include <stddef.h>

struct buf;

/*
 * Finds the charset named in a PO header ("Content-Type: ...; charset=X").
 * Returns a malloc'ed name, or NULL when the header has none.
 */
char *cs_header_charset(const char *header);

/* Returns a malloc'ed copy of HEADER with the charset replaced by NEWCS. */
char *cs_header_set_charset(const char *header, const char *newcs);

/* 1 if NAME denotes UTF-8. */
int cs_is_utf8(const char *name);

/*
 * Converts the NUL-terminated string S from charset FROM to UTF-8,
 * appending to OUT.  Returns 0 on success, -1 if the input is invalid
 * in FROM and -2 if FROM is not supported.
 */
int cs_to_utf8(const char *from, const char *s, struct buf *out);

/* 1 if S contains a byte >= 0x80. */
int cs_has_non_ascii(const char *s);

#endif
