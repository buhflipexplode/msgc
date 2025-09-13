/* SPDX-License-Identifier: 0BSD */
#ifndef MSGC_FMTCHECK_H
#define MSGC_FMTCHECK_H

#include <stddef.h>

#define CFMT_MAXARGS 64

/* Argument list of a C format string. */
struct cfmt {
	int valid;               /* 0: not a usable format string */
	char why[96];            /* reason when !valid */
	int n;                   /* number of arguments */
	unsigned short type[CFMT_MAXARGS];
};

void cfmt_parse(const char *s, struct cfmt *out);
/* For a message id: the "I" flag is not a flag there. */
void cfmt_parse_msgid(const char *s, struct cfmt *out);
/* The Objective C variant: "%@" is an object argument. */
void cfmt_parse_objc(const char *s, struct cfmt *out, int is_msgid);

/*
 * Like cfmt_parse, and calls CB for every system-dependent reference met
 * on the way: a <PRIxNN> macro (ID is its number from sysdep.h) or the
 * "I" flag (ID is SD_FLAG_I), with the byte range START..END it covers.
 * The calls are made even if the string turns out to be invalid.
 */
typedef void (*cfmt_ref_cb)(void *ctx, int id, size_t start, size_t end);
void cfmt_parse_refs(const char *s, struct cfmt *out, cfmt_ref_cb cb,
    void *ctx);

#endif
