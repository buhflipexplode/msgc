/* SPDX-License-Identifier: 0BSD */
#ifndef MSGC_VERSION_H
#define MSGC_VERSION_H

/* Release version of msgc itself. */
#ifndef MSGC_VERSION
#define MSGC_VERSION "0.1.0"
#endif

/*
 * Gettext release whose command-line behaviour msgc imitates.  This is the
 * number that "--version" advertises as the tool version, because
 * build-system probes compare it against a minimum.  Override at compile
 * time with -DMSGC_COMPAT_VERSION=\"X.Y\".  The first line of every
 * program's "--version" output is "NAME (msgc, gettext-compatible) X.Y";
 * see docs/design.rst for the evidence behind this form.
 */
#ifndef MSGC_COMPAT_VERSION
#define MSGC_COMPAT_VERSION "0.26"
#endif

#endif
