/* SPDX-License-Identifier: 0BSD */
#ifndef MSGC_GTCOMMON_H
#define MSGC_GTCOMMON_H

/*
 * Helpers shared by the gettext and ngettext programs, which look messages
 * up through the C library's libintl.
 */

/*
 * Returns a malloc'ed copy of S with the backslash escapes \a \b \f \n \r
 * \t \v \\ and \NNN (one to three octal digits) replaced.  Other
 * backslashes stay.  The copy ends at the first NUL the escapes produce.
 */
char *gt_unescape(const char *s);

/* Calls setlocale and binds DOMAIN to $TEXTDOMAINDIR when both are set. */
void gt_init(const char *domain);

/* "CONTEXT\004MSGID", malloc'ed. */
char *gt_ctxkey(const char *ctx, const char *msgid);

/* Writes S to standard output, exiting with status 1 on failure. */
void gt_put(const char *s);

/* Flushes standard output; exits with status 1 on a write error. */
void gt_finish(void);

#endif
