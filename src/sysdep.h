/* SPDX-License-Identifier: 0BSD */
#ifndef MSGC_SYSDEP_H
#define MSGC_SYSDEP_H

#include <stddef.h>

#include "mo.h"
#include "po.h"

/*
 * System-dependent parts of C format strings: the <PRIxNN> macro names of
 * <inttypes.h> that stand for the length modifier and conversion of an
 * integer type whose size differs between platforms, and the "I" flag.
 */

#define SD_MACROS 84          /* number of known macro names */
#define SD_FLAG_I 0xffff      /* reference kind of the "I" flag */
#define SD_PLATFORMS 2
/* A macro id is conversion * SD_NWIDTH + width; the conversions are
 * d i o u x X, the widths 8 16 32 64 LEAST8..LEAST64 FAST8..FAST64 MAX PTR. */
#define SD_NWIDTH 14
#define SD_WIDTH_MAX 12

/* Macro id for the NAME[0..N) without the angle brackets, or -1. */
int sd_macro_find(const char *name, size_t n);
const char *sd_macro_name(int id);
/* Text that macro ID stands for on platform PLAT (0 or 1). */
const char *sd_macro_value(int id, int plat);

/* One system-dependent reference inside a format string. */
struct sd_ref {
	size_t start, end;    /* bytes replaced: "<PRId64>" or "I" */
	int id;               /* macro id or SD_FLAG_I */
};

struct sd_scan {
	size_t n;
	struct sd_ref *ref;
};

/*
 * Finds the system-dependent references of the format string S.  A string
 * that is not a valid C format string has none.  The "I" flag makes a
 * message id (IS_MSGID) have none either.
 */
void sd_scan(const char *s, int is_msgid, struct sd_scan *out);
void sd_scan_free(struct sd_scan *sc);

/* The system-dependent strings and expansions found while compiling. */
struct sd_state;
struct sd_state *sd_new(void);
void sd_free(struct sd_state *st);

/* An expanded catalog entry (malloc'ed key and value). */
struct sd_expansion {
	char *key;
	size_t keylen;
	char *val;
	size_t vallen;
};

/*
 * Examines the translated, c-format message M.  If its message id or a
 * translation has system-dependent references, they are recorded, M is
 * marked (m->sysdep) and 1 is returned; with REDUNDANT set, the expansions
 * for each platform are returned through *EXP (array of *NEXP entries,
 * owned by ST).  Otherwise returns 0.
 */
int sd_message(struct sd_state *st, struct po_msg *m, int redundant);

/* Expansions collected so far. */
const struct sd_expansion *sd_expansions(const struct sd_state *st,
    size_t *n);

/* The table to write; valid until sd_free().  n == 0 when empty. */
void sd_table(const struct sd_state *st, struct mo_sysdep *out);

#endif
