/* SPDX-License-Identifier: 0BSD */
#ifndef MSGC_MO_H
#define MSGC_MO_H

#include <stddef.h>
#include <stdio.h>

/*
 * One catalog string pair.  KEY is "msgid" or "ctxt\004msgid", followed by
 * "\0msgid_plural" for plural entries; VAL holds the translation, plural
 * forms separated by NUL.  Lengths exclude the terminating NUL.
 */
struct mo_item {
	const char *key;
	size_t keylen;
	const char *val;
	size_t vallen;
};

struct mo_opts {
	int big_endian;      /* 1: big endian, 0: little, -1: native */
	int no_hash;
	unsigned align;      /* string alignment, >= 1 */
};

/* Items must already be sorted by key.  Returns 0, or -1 on a write error. */
int mo_write(FILE *f, const struct mo_item *items, size_t n,
    const struct mo_opts *o);

/* Size of the hash table for N strings (smallest prime >= 4N/3, >= 3). */
unsigned mo_hash_size(size_t n);

/* hashpjw over the bytes of S up to the first NUL. */
unsigned long mo_hash(const char *s);

/*
 * Parses a .mo image.  On success returns 0 and fills a malloc'ed array of
 * items pointing into DATA.  Returns -1 for a malformed file.
 */
int mo_read(const unsigned char *data, size_t len, struct mo_item **items,
    size_t *n);

#endif
