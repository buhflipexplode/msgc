#!/bin/sh
# SPDX-License-Identifier: 0BSD
# PO syntax: what ends up in the catalog, read back with msgunfmt.
. "$TESTS/lib.sh"

fresh po
"$MSGFMT" -o basic.mo basic.po 2>/dev/null
"$MSGUNFMT" basic.mo >basic.out 2>&1
has_text "po: plain entry" 'msgid "two"' basic.out
has_text "po: plain translation" 'msgstr "dwa"' basic.out
lacks_text "po: fuzzy entry skipped" 'msgid "three"' basic.out
lacks_text "po: untranslated entry skipped" 'msgid "four"' basic.out
lacks_text "po: untranslated plural skipped" 'untranslated plural' basic.out
lacks_text "po: obsolete entry ignored" 'msgid "old"' basic.out
lacks_text "po: obsolete plural ignored" 'msgid "older"' basic.out
lacks_text "po: previous-msgid comment ignored" 'Old open' basic.out
has_text "po: context kept" 'msgctxt "menu"' basic.out
has_text "po: second context" 'msgctxt "verb"' basic.out
has_text "po: same msgid, other context" 'msgstr "Otwieraj"' basic.out
has_text "po: plural id" 'msgid_plural "%d files"' basic.out
has_text "po: plural form 2" 'msgstr[2] "%d plikow"' basic.out
has_text "po: context with plural" 'msgctxt "dir"' basic.out
has_text "po: continuation of msgid and msgstr" 'msgid "multiline string"' \
    basic.out
has_text "po: continued msgstr" 'msgstr "wiele linii"' basic.out
has_text "po: raw tab in id" 'msgid "tab\there"' basic.out
has_text "po: header continuation" 'n%100>=20) ? 1 : 2);' basic.out
has_text "po: octal escape" 'kawiarnia' basic.out
eq_text "po: nine messages and the header" "10" \
    "$(grep -c '^msgid ' basic.out)"

# each escape in turn, compared byte for byte against the expected value
"$MSGFMT" -o escapes.mo escapes.po 2>/dev/null
"$MSGUNFMT" escapes.mo >esc.out 2>&1
has_text "esc: \\a \\b \\f \\v \\r" 'msgstr "\a"' esc.out
has_text "esc: backspace" 'msgstr "\b"' esc.out
has_text "esc: formfeed" 'msgstr "\f"' esc.out
has_text "esc: vertical tab" 'msgstr "\v"' esc.out
has_text "esc: carriage return" 'msgstr "\r"' esc.out
has_text "esc: quote" 'say \"hi\"' esc.out
has_text "esc: backslash" 'a\\b' esc.out
has_text "esc: octal then digit then bell" 'msgstr "AA8\az"' esc.out
has_text "esc: hex stops at a non-digit" 'msgstr "ABj!"' esc.out
has_text "esc: long hex keeps the low byte" 'msgstr "AK"' esc.out
has_text "esc: NUL ends the string" 'msgstr "keep"' esc.out
lacks_text "esc: text after NUL is dropped" 'drop' esc.out
has_text "esc: newline kept" '"x\n"' esc.out

# input without a trailing newline, CRLF line ends, comments inside entries
printf 'msgid "a"\nmsgstr "b"' >nonl.po
"$MSGFMT" -o nonl.mo nonl.po && "$MSGUNFMT" nonl.mo | grep -q 'msgstr "b"' &&
    pass "po: no newline at end of file" || fail "po: no newline at end of file"
printf 'msgid "a"\r\nmsgstr "b"\r\n' >crlf.po
"$MSGFMT" -o crlf.mo crlf.po && "$MSGUNFMT" crlf.mo | grep -q 'msgstr "b"' &&
    pass "po: CR LF line ends" || fail "po: CR LF line ends"
printf 'msgid "a"\n# note\nmsgstr "b"\n' >cmt.po
"$MSGFMT" -o cmt.mo cmt.po 2>/dev/null && pass "po: comment between msgid and msgstr" ||
    fail "po: comment between msgid and msgstr"
printf 'msgid "a" "b"\nmsgstr "c"\n"d" "e"\n' >two.po
"$MSGFMT" -o two.mo two.po && "$MSGUNFMT" two.mo | grep -q 'msgstr "cde"' &&
    pass "po: several strings on one line" || fail "po: several strings on one line"
printf 'msgid "a"\nmsgstr "b"\nmsgid "c"\nmsgstr "d"\n' >nob.po
"$MSGFMT" -o nob.mo nob.po && [ "$("$MSGUNFMT" nob.mo | grep -c '^msgid')" = 2 ] &&
    pass "po: entries without blank lines" || fail "po: entries without blank lines"

# character set conversion
"$MSGFMT" -o latin1.mo latin1.po 2>/dev/null
"$MSGUNFMT" latin1.mo >l1.out 2>&1
has_text "charset: id converted to UTF-8" 'msgid "café"' l1.out
has_text "charset: header says UTF-8" 'charset=UTF-8' l1.out
"$MSGFMT" --no-convert -o latin1n.mo latin1.po 2>/dev/null
"$MSGUNFMT" latin1n.mo >l1n.out 2>&1
has_text "charset: --no-convert keeps the header" 'charset=ISO-8859-1' l1n.out
"$MSGFMT" -o nocs.mo nocharset.po >nocs.err 2>&1
has_text "charset: warning when the header has no charset" "no charset" nocs.err
printf 'msgid "a"\nmsgstr "\\351"\n' >nohdr8.po
rc_is "charset: non-ASCII text without a header charset fails" 1 \
    "$MSGFMT" -o /dev/null nohdr8.po
printf 'msgid ""\nmsgstr "Content-Type: text/plain; charset=ASCII\\n"\n\nmsgid "a"\nmsgstr "\\351"\n' >asc.po
rc_is "charset: invalid input for the declared charset fails" 1 \
    "$MSGFMT" -o /dev/null asc.po

# only the entries that are written are looked at for non-ASCII text
rm -f nu.mo
"$MSGFMT" -o nu.mo nohdr_untranslated.po >nu.err 2>&1
eq_text "charset: untranslated non-ASCII text needs no charset" "0:no" \
    "$?:$([ -e nu.mo ] && echo yes || echo no)"
rc_is "charset: header-less catalog with translated non-ASCII text" 1 \
    "$MSGFMT" -o /dev/null nohdr8.po
rc_is "charset: header-less, translated non-ASCII text, -c" 1 "$MSGFMT" -c \
    -o /dev/null nohdr8.po
rm -f nf.mo
"$MSGFMT" -o nf.mo nocharset_fuzzy.po >nf.err 2>&1
eq_text "charset: fuzzy and untranslated non-ASCII text is left alone" \
    "0:yes" "$?:$([ -e nf.mo ] && echo yes || echo no)"
rc_is "charset: a fuzzy entry with non-ASCII text counts with -f" 1 \
    "$MSGFMT" -f -o /dev/null nocharset_fuzzy.po
rc_is "charset: --no-convert needs no charset" 0 "$MSGFMT" --no-convert \
    -o /dev/null nocharset_fuzzy.po
rc_is "charset: placeholder with non-ASCII text in a translation" 1 \
    "$MSGFMT" -o /dev/null placeholder_nonascii.po
rm -f pu.mo
"$MSGFMT" -o pu.mo placeholder_untranslated.po >pu.err 2>&1
eq_text "charset: placeholder with non-ASCII text only in skipped entries" \
    "0:yes" "$?:$([ -e pu.mo ] && echo yes || echo no)"
has_text "charset: the placeholder is still warned about" "CHARSET" pu.err
rc_is "charset: placeholder, non-ASCII text, --no-convert" 0 "$MSGFMT" \
    --no-convert -o /dev/null placeholder_nonascii.po
rc_is "charset: placeholder, fuzzy non-ASCII text, -f" 1 "$MSGFMT" -f \
    -o /dev/null placeholder_untranslated.po

finish
