#!/bin/sh
# SPDX-License-Identifier: 0BSD
# msgfmt -c: the check of every supported format type (tests/fmttypes.tbl),
# plural forms for those types, and the way flags select the checks.
. "$TESTS/lib.sh"

fresh fmts
n=0
while IFS='|' read -r desc flag id str expect; do
	case $desc in
	'#'* | '') continue ;;
	esac
	n=$((n + 1))
	mkfmt "row$n.po" "$flag" "$id" "$str"
	"$MSGFMT" -c -o /dev/null "row$n.po" >"out$n" 2>&1
	rc=$?
	case $expect in
	ok)
		if [ $rc -eq 0 ]; then
			pass "formats: $desc"
		else
			fail "formats: $desc" "expected success: $(cat out$n)"
		fi
		;;
	err)
		if [ $rc -eq 1 ] && grep -q "found 1 fatal error" "out$n"; then
			pass "formats: $desc"
		else
			fail "formats: $desc" "expected one error (rc=$rc): $(cat out$n)"
		fi
		;;
	esac
	# without -c nothing is checked
	"$MSGFMT" -o /dev/null "row$n.po" >/dev/null 2>&1 ||
	    fail "formats: $desc (no -c)" "unexpected failure"
done <"$TESTS/fmttypes.tbl"

# the flag names the type, and a "no-" flag or an unknown one checks nothing
mkfmt neg.po no-gcc-internal-format 'a %d' 'b %s'
rc_is "formats: no-gcc-internal-format checks nothing" 0 "$MSGFMT" -c \
    -o /dev/null neg.po
mkfmt unk.po tickle-format 'a %d' 'b %s'
rc_is "formats: an unknown flag checks nothing" 0 "$MSGFMT" -c -o /dev/null \
    unk.po
mkfmt two.po 'gcc-internal-format, perl-format' 'a %d' 'b %s'
"$MSGFMT" -c -o /dev/null two.po >two.out 2>&1
eq_text "formats: two flags are two checks" "1:1" \
    "$?:$(grep -c 'found 2 fatal errors' two.out)"
mkfmt dis.po 'perl-format, no-perl-format' 'a %d' 'b %s'
rc_is "formats: the last of two opposite flags wins" 0 "$MSGFMT" -c \
    -o /dev/null dis.po
rc_is "formats: --check-header does not check formats" 0 "$MSGFMT" \
    --check-header -o /dev/null row1.po

# fuzzy entries: checked only with -f
cat >fz.po <<'PO'
msgid ""
msgstr ""
"Content-Type: text/plain; charset=UTF-8\n"

#, fuzzy, perl-format
msgid "a %d"
msgstr "b %s"

#, fuzzy, c-format
msgid "c %d"
msgstr "d %s"
PO
rc_is "formats: fuzzy entries are not checked" 0 "$MSGFMT" -c -o /dev/null fz.po
"$MSGFMT" -c -f -o /dev/null fz.po >fz.out 2>&1
eq_text "formats: fuzzy entries are checked with -f" "1:1" \
    "$?:$(grep -c 'found 2 fatal errors' fz.out)"

# plural forms
pl() {
	# pl FILE FLAG PLURAL-FORMS ID IDPLURAL S0 S1
	{
		printf '%s\n' 'msgid ""' 'msgstr ""' \
		    '"Content-Type: text/plain; charset=UTF-8\n"'
		printf '"Plural-Forms: %s\\n"\n\n' "$3"
		printf '#, %s\nmsgid "%s"\nmsgid_plural "%s"\n' "$2" "$4" "$5"
		printf 'msgstr[0] "%s"\nmsgstr[1] "%s"\n' "$6" "$7"
	} >"$1"
}
PF='nplurals=2; plural=(n != 1);'
for ty in gcc-internal gfc-internal perl tcl sh-printf awk php librep \
    modula2 objc; do
	pl p.po $ty-format "$PF" '%d x' '%d xs' 'one' '%d xs'
	rc_is "plural $ty: form 0 may drop the directive" 0 "$MSGFMT" -c \
	    -o /dev/null p.po
	pl p.po $ty-format "$PF" '%d x' '%d xs' '%d x' 'many'
	rc_is "plural $ty: form 1 may not drop the directive" 1 "$MSGFMT" -c \
	    -o /dev/null p.po
done
pl p.po perl-brace-format "$PF" '{n} x' '{n} xs' 'one' '{n} xs'
rc_is "plural perl-brace: form 0 may drop the name" 0 "$MSGFMT" -c -o /dev/null p.po
pl p.po perl-brace-format "$PF" '{n} x' '{n} xs' '{n} x' 'many'
rc_is "plural perl-brace: form 1 may not drop the name" 1 "$MSGFMT" -c \
    -o /dev/null p.po
for ty in ycp smalltalk; do
	pl p.po $ty-format "$PF" '%1 x' '%1 xs' 'one' '%1 xs'
	rc_is "plural $ty: form 0 may drop the number" 0 "$MSGFMT" -c \
	    -o /dev/null p.po
done
pl p.po qt-format "$PF" '%1 x' '%1 xs' 'one' '%1 xs'
rc_is "plural qt: no form may drop a number" 1 "$MSGFMT" -c -o /dev/null p.po
pl p.po gcc-internal-format "$PF" '%d x' '%d xs' '%s' '%d xs'
rc_is "plural gcc: the type is still checked" 1 "$MSGFMT" -c -o /dev/null p.po
pl p.po gcc-internal-format "$PF" 'x' '%d xs' 'one' '%d xs'
rc_is "plural gcc: the plural id decides, not the singular id" 0 "$MSGFMT" \
    -c -o /dev/null p.po

finish
