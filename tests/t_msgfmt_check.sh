#!/bin/sh
# SPDX-License-Identifier: 0BSD
# msgfmt -c: c-format checks, header checks, plural-form checks.
. "$TESTS/lib.sh"

fresh check
n=0
while IFS='|' read -r desc pf id pl s0 s1 s2 expect; do
	case $desc in
	'#'* | '') continue ;;
	esac
	n=$((n + 1))
	mkpo "case$n.po" "$pf" "$id" "$pl" "$s0" "$s1" "$s2"
	"$MSGFMT" -c -o /dev/null "case$n.po" >"out$n" 2>&1
	rc=$?
	case $expect in
	ok)
		if [ $rc -eq 0 ]; then
			pass "check: $desc"
		else
			fail "check: $desc" "expected success: $(cat out$n)"
		fi
		;;
	err)
		if [ $rc -eq 1 ] && grep -q "found 1 fatal error" "out$n"; then
			pass "check: $desc"
		else
			fail "check: $desc" "expected one error (rc=$rc): $(cat out$n)"
		fi
		;;
	esac
	# without -c nothing is checked
	"$MSGFMT" -o /dev/null "case$n.po" >/dev/null 2>&1 ||
	    fail "check: $desc (no -c)" "unexpected failure"
done <"$TESTS/fmtcases.tbl"

# the flag selects the messages that are checked
cat >flags.po <<'PO'
msgid ""
msgstr ""
"Content-Type: text/plain; charset=UTF-8\n"

msgid "a %s"
msgstr "b %d"

#, no-c-format
msgid "c %s"
msgstr "d %d"

#, fuzzy, c-format
msgid "e %s"
msgstr "f %d"

#, c-format
msgid "g %s"
msgstr ""
PO
rc_is "check: only c-format, non-fuzzy, translated entries are checked" 0 \
    "$MSGFMT" -c --check-format -o /dev/null flags.po
rc_is "check: --check-format alone" 1 "$MSGFMT" --check-format -o /dev/null \
    case2.po
rc_is "check: --check-header alone ignores formats" 0 "$MSGFMT" \
    --check-header -o /dev/null case2.po

# header checks
"$MSGFMT" -c -o /dev/null basic.po >hdr.out 2>&1
eq_text "header: complete header is silent" "0" "$(grep -c warning hdr.out)"
"$MSGFMT" -c -o /dev/null only_header.po >hdr.out 2>&1
rc=$?
eq_text "header: missing fields are warnings only" "0" "$rc"
has_text "header: Project-Id-Version reported" "Project-Id-Version" hdr.out
has_text "header: Language reported" "'Language'" hdr.out
"$MSGFMT" -c -o /dev/null noheader.po >hdr.out 2>&1
eq_text "header: missing header is fatal with -c" "1" "$?"
has_text "header: missing header is reported" "header missing" hdr.out
rc_is "header: missing header is fine without -c" 0 "$MSGFMT" -o /dev/null \
    noheader.po

cat >plural_missing.po <<'PO'
msgid ""
msgstr ""
"Content-Type: text/plain; charset=UTF-8\n"

msgid "a"
msgid_plural "b"
msgstr[0] "x"
msgstr[1] "y"
PO
"$MSGFMT" -c -o /dev/null plural_missing.po >pm.out 2>&1
rc=$?
eq_text "plural: no Plural-Forms is two errors" "1:1" "$rc:$(grep -c 'found 2 fatal errors' pm.out)"
rc_is "plural: no Plural-Forms is fine without -c" 0 "$MSGFMT" -o /dev/null \
    plural_missing.po

hdr() {
	printf '%s\n' 'msgid ""' 'msgstr ""' \
	    '"Content-Type: text/plain; charset=UTF-8\n"' \
	    "\"Plural-Forms: $1\\n\"" ''
}
{ hdr 'nplurals=2; plural=(n != 1);'; printf '%s\n' 'msgid "a"' \
    'msgid_plural "b"' 'msgstr[0] "x"'; } >np_few.po
{ hdr 'nplurals=2; plural=(n != 1);'; printf '%s\n' 'msgid "a"' \
    'msgid_plural "b"' 'msgstr[0] "x"' 'msgstr[1] "y"' 'msgstr[2] "z"'; } >np_many.po
{ hdr 'nplurals=2; plural=(n != 1);'; printf '%s\n' '#, fuzzy' 'msgid "a"' \
    'msgid_plural "b"' 'msgstr[0] "x"'; } >np_fuzzy.po
{ hdr 'nplurals=2; plural=(n +;'; printf '%s\n' 'msgid "a"' 'msgstr "x"'; } >badexpr.po
{ hdr 'nplurals=x; plural=(n != 1);'; printf '%s\n' 'msgid "a"' 'msgstr "x"'; } >badnp.po
{ hdr 'nplurals=2; plural=(n != 1 ? 1 : 0) ? ;'; printf '%s\n' 'msgid "a"' 'msgstr "x"'; } >badexpr2.po
rc_is "plural: too few forms" 1 "$MSGFMT" -c -o /dev/null np_few.po
rc_is "plural: too many forms" 1 "$MSGFMT" -c -o /dev/null np_many.po
rc_is "plural: fuzzy entries are not counted" 0 "$MSGFMT" -c -o /dev/null np_fuzzy.po
rc_is "plural: invalid expression" 1 "$MSGFMT" -c -o /dev/null badexpr.po
rc_is "plural: invalid expression (dangling ?)" 1 "$MSGFMT" -c -o /dev/null badexpr2.po
rc_is "plural: invalid nplurals" 1 "$MSGFMT" -c -o /dev/null badnp.po
rc_is "plural: wrong count without -c" 0 "$MSGFMT" -o /dev/null np_few.po
# a failing check still writes the catalog, like the reference tool
rm -f np_few.mo
"$MSGFMT" -c -o np_few.mo np_few.po >/dev/null 2>&1
[ -s np_few.mo ] && pass "check: catalog is written despite check errors" ||
    fail "check: catalog is written despite check errors"

# plural entries and the header: only entries that are written count
rc_is "plural: untranslated and fuzzy plural entries need no Plural-Forms" 0 \
    "$MSGFMT" -c -o /dev/null plural_nohdr_untr.po
rc_is "plural: a translated plural entry needs Plural-Forms" 1 "$MSGFMT" -c \
    -o /dev/null plural_nohdr_tr.po
rc_is "plural: a fuzzy plural entry counts with -f" 1 "$MSGFMT" -c -f \
    -o /dev/null plural_nohdr_untr.po
rc_is "plural: no Plural-Forms is fine without -c" 0 "$MSGFMT" -o /dev/null \
    plural_nohdr_tr.po
"$MSGFMT" -c -o /dev/null plural_nohdr_tr.po >pn.out 2>&1
eq_text "plural: the first written plural entry is the one named" \
    "2" "$(grep -c 'plural_nohdr_tr.po:13' pn.out)"
rc_is "plural: an empty first form means untranslated" 0 "$MSGFMT" -c \
    -o /dev/null plural_first_empty.po
"$MSGFMT" -c -o /dev/null plural_mismatch.po >pm2.out 2>&1
eq_text "plural: a wrong number of forms is reported once" "1:1" \
    "$?:$(grep -c 'found 1 fatal error' pm2.out)"
"$MSGFMT" -c -f -o /dev/null plural_mismatch.po >pm2.out 2>&1
eq_text "plural: a fuzzy entry with the wrong number counts with -f" "1:1" \
    "$?:$(grep -c 'found 1 fatal error' pm2.out)"

# entries that are not written are not checked, with -f the fuzzy ones are
rc_is "check: fuzzy format mismatches are skipped" 0 "$MSGFMT" -c \
    -o /dev/null fuzzy_formats.po
"$MSGFMT" -c -f -o /dev/null fuzzy_formats.po >ff.out 2>&1
eq_text "check: fuzzy format mismatches count with -f" "1:4" \
    "$?:$(sed -n 's/.*found \([0-9]*\) fatal error.*/\1/p' ff.out)"

finish
