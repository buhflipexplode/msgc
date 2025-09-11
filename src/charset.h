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

/*
 * Multibyte charsets whose second byte may be 0x5C (the ASCII backslash),
 * 0x22 or another ASCII character, so that a PO string cannot be scanned
 * byte by byte.  CS_MB_NONE stands for every other charset.
 */
enum cs_mb {
	CS_MB_NONE = 0, CS_MB_BIG5, CS_MB_BIG5HKSCS, CS_MB_GBK,
	CS_MB_GB18030, CS_MB_SJIS, CS_MB_JOHAB
};

/* The class of the charset called NAME (NULL: none). */
enum cs_mb cs_mb_kind(const char *name);

/*
 * Length in bytes of the character that starts at S in a charset of class
 * KIND, where S[0] >= 0x80 and S is NUL-terminated; 0 if the bytes cannot
 * start a character.  Only the byte structure is checked, not whether the
 * code point is assigned.
 */
int cs_mb_len(enum cs_mb kind, const unsigned char *s);

/* 1 if S contains a byte >= 0x80. */
int cs_has_non_ascii(const char *s);

#endif
