/* SPDX-License-Identifier: 0BSD */
/*
 * gettext.h: convenience header for programs that use message catalogs.
 *
 * Include this header instead of <libintl.h>.  Whether translation is
 * compiled in is decided by the macro ENABLE_NLS:
 *
 *   ENABLE_NLS defined and non-zero   the header includes <libintl.h> and
 *                                     the program calls the C library's
 *                                     (or libintl's) gettext functions;
 *   otherwise                         every translation call is a macro
 *                                     that returns its untranslated
 *                                     argument and the binary needs no
 *                                     message-catalog support.
 *
 * Either way the following names are usable:
 *
 *   gettext, dgettext, dcgettext, ngettext, dngettext, dcngettext,
 *   textdomain, bindtextdomain, bind_textdomain_codeset
 *
 * and the message-context calls described in the gettext manual:
 *
 *   pgettext, dpgettext, dcpgettext, npgettext, dnpgettext, dcnpgettext
 *   pgettext_expr, dpgettext_expr, dcpgettext_expr,
 *   npgettext_expr, dnpgettext_expr, dcnpgettext_expr
 *
 * A message with a context is stored in a catalog under the key
 * "CONTEXT" "\004" "MSGID".  The calls without the _expr suffix expect
 * string literals for the context and the message id, because they join
 * them at compile time.  The _expr calls accept any expression and join
 * the strings at run time.
 *
 * Message-context calls look the combined key up with dcgettext or
 * dcngettext.  A lookup that finds nothing returns its message-id argument
 * unchanged, which the helpers recognise by comparing pointers and replace
 * with the message id without the context.
 */
#ifndef MSGC_GETTEXT_H
#define MSGC_GETTEXT_H 1

#include <locale.h>   /* LC_MESSAGES */
#include <stdlib.h>   /* malloc, free */
#include <string.h>   /* memcpy, strlen */

#if defined(ENABLE_NLS) && ENABLE_NLS

#include <libintl.h>

#else /* translation disabled */

#undef gettext
#undef dgettext
#undef dcgettext
#undef ngettext
#undef dngettext
#undef dcngettext
#undef textdomain
#undef bindtextdomain
#undef bind_textdomain_codeset

#define gettext(msgid) ((const char *) (msgid))
#define dgettext(domain, msgid) \
	((void) (domain), (const char *) (msgid))
#define dcgettext(domain, msgid, category) \
	((void) (domain), (void) (category), (const char *) (msgid))
#define ngettext(msgid1, msgid2, n) \
	((n) == 1 ? (const char *) (msgid1) : (const char *) (msgid2))
#define dngettext(domain, msgid1, msgid2, n) \
	((void) (domain), ngettext (msgid1, msgid2, n))
#define dcngettext(domain, msgid1, msgid2, n, category) \
	((void) (domain), (void) (category), ngettext (msgid1, msgid2, n))
#define textdomain(domain) ((const char *) (domain))
#define bindtextdomain(domain, directory) \
	((void) (domain), (const char *) (directory))
#define bind_textdomain_codeset(domain, codeset) \
	((void) (domain), (const char *) (codeset))

#endif /* translation disabled */

/* Separator between the context and the message id inside a catalog key. */
#ifndef GETTEXT_CONTEXT_GLUE
#define GETTEXT_CONTEXT_GLUE "\004"
#endif

/*
 * Literal-string forms.  MSGCTXT and MSGID must be string literals.
 * The helper receives the joined key and the plain message id.
 */
#define pgettext(msgctxt, msgid) \
	msgc_pgettext_aux (NULL, msgctxt GETTEXT_CONTEXT_GLUE msgid, msgid, \
	    LC_MESSAGES)
#define dpgettext(domain, msgctxt, msgid) \
	msgc_pgettext_aux (domain, msgctxt GETTEXT_CONTEXT_GLUE msgid, msgid, \
	    LC_MESSAGES)
#define dcpgettext(domain, msgctxt, msgid, category) \
	msgc_pgettext_aux (domain, msgctxt GETTEXT_CONTEXT_GLUE msgid, msgid, \
	    category)
#define npgettext(msgctxt, msgid, msgid_plural, n) \
	msgc_npgettext_aux (NULL, msgctxt GETTEXT_CONTEXT_GLUE msgid, msgid, \
	    msgid_plural, n, LC_MESSAGES)
#define dnpgettext(domain, msgctxt, msgid, msgid_plural, n) \
	msgc_npgettext_aux (domain, msgctxt GETTEXT_CONTEXT_GLUE msgid, msgid, \
	    msgid_plural, n, LC_MESSAGES)
#define dcnpgettext(domain, msgctxt, msgid, msgid_plural, n, category) \
	msgc_npgettext_aux (domain, msgctxt GETTEXT_CONTEXT_GLUE msgid, msgid, \
	    msgid_plural, n, category)

/* Run-time forms: any expression is accepted. */
#define pgettext_expr(msgctxt, msgid) \
	msgc_dcpgettext_expr (NULL, msgctxt, msgid, LC_MESSAGES)
#define dpgettext_expr(domain, msgctxt, msgid) \
	msgc_dcpgettext_expr (domain, msgctxt, msgid, LC_MESSAGES)
#define dcpgettext_expr(domain, msgctxt, msgid, category) \
	msgc_dcpgettext_expr (domain, msgctxt, msgid, category)
#define npgettext_expr(msgctxt, msgid, msgid_plural, n) \
	msgc_dcnpgettext_expr (NULL, msgctxt, msgid, msgid_plural, n, \
	    LC_MESSAGES)
#define dnpgettext_expr(domain, msgctxt, msgid, msgid_plural, n) \
	msgc_dcnpgettext_expr (domain, msgctxt, msgid, msgid_plural, n, \
	    LC_MESSAGES)
#define dcnpgettext_expr(domain, msgctxt, msgid, msgid_plural, n, category) \
	msgc_dcnpgettext_expr (domain, msgctxt, msgid, msgid_plural, n, \
	    category)

static inline const char *
msgc_pgettext_aux (const char *domain, const char *msg_ctxt_id,
		   const char *msgid, int category)
{
  const char *translation = dcgettext (domain, msg_ctxt_id, category);

  return translation == msg_ctxt_id ? msgid : translation;
}

static inline const char *
msgc_npgettext_aux (const char *domain, const char *msg_ctxt_id,
		    const char *msgid, const char *msgid_plural,
		    unsigned long n, int category)
{
  const char *translation =
    dcngettext (domain, msg_ctxt_id, msgid_plural, n, category);

  if (translation == msg_ctxt_id || translation == msgid_plural)
    return n == 1 ? msgid : msgid_plural;
  return translation;
}

/*
 * Joins CTXT, the separator and MSGID in BUF (or in malloc'ed memory when
 * BUF is too small).  Returns the joined key, or NULL if memory ran out.
 */
static inline char *
msgc_join_ctxt (char *buf, size_t bufsize, const char *msgctxt,
		const char *msgid)
{
  size_t ctxt_len = strlen (msgctxt);
  size_t id_len = strlen (msgid) + 1;
  char *key = buf;

  if (ctxt_len + 1 + id_len > bufsize)
    {
      key = (char *) malloc (ctxt_len + 1 + id_len);
      if (key == NULL)
	return NULL;
    }
  memcpy (key, msgctxt, ctxt_len);
  key[ctxt_len] = '\004';
  memcpy (key + ctxt_len + 1, msgid, id_len);
  return key;
}

static inline const char *
msgc_dcpgettext_expr (const char *domain, const char *msgctxt,
		      const char *msgid, int category)
{
  char buf[1024];
  char *key = msgc_join_ctxt (buf, sizeof buf, msgctxt, msgid);
  const char *translation;
  int found;

  if (key == NULL)
    return msgid;
  translation = dcgettext (domain, key, category);
  found = translation != key;
  if (key != buf)
    free (key);
  return found ? translation : msgid;
}

static inline const char *
msgc_dcnpgettext_expr (const char *domain, const char *msgctxt,
		       const char *msgid, const char *msgid_plural,
		       unsigned long n, int category)
{
  char buf[1024];
  char *key = msgc_join_ctxt (buf, sizeof buf, msgctxt, msgid);
  const char *translation;
  int found;

  if (key == NULL)
    return n == 1 ? msgid : msgid_plural;
  translation = dcngettext (domain, key, msgid_plural, n, category);
  found = translation != key && translation != msgid_plural;
  if (key != buf)
    free (key);
  return found ? translation : (n == 1 ? msgid : msgid_plural);
}

#endif /* MSGC_GETTEXT_H */
