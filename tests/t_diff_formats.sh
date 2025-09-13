#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Differential test: the format checks (tests/fmttypes.tbl and generated
# strings) against the reference msgfmt.  Run only inside the build
# container (MSGC_DIFF=1).
. "$TESTS/lib.sh"

fresh dfm

# same_verdict DESC FILE: exit status and number of errors agree
same_verdict() {
	"$REAL_MSGFMT" -c -o /dev/null "$2" >r.out 2>&1
	rr=$?
	"$MSGFMT" -c -o /dev/null "$2" >m.out 2>&1
	rm_=$?
	sr=$(sed -n 's/.*found \([0-9]*\) fatal error.*/\1/p' r.out | head -1)
	sm=$(sed -n 's/.*found \([0-9]*\) fatal error.*/\1/p' m.out | head -1)
	lr=$(grep -oE '^[A-Za-z0-9_./-]+:[0-9]+' r.out | sort -u | tr '\n' ' ')
	lm=$(grep -oE '^[A-Za-z0-9_./-]+:[0-9]+' m.out | sort -u | tr '\n' ' ')
	if [ $rr -eq $rm_ ] && [ "$sr" = "$sm" ] && [ "$lr" = "$lm" ]; then
		pass "diff formats: $1"
	else
		fail "diff formats: $1" "reference: rc=$rr errors=$sr at $lr
$(head -3 r.out)
msgc: rc=$rm_ errors=$sm at $lm
$(head -3 m.out)"
	fi
}

n=0
while IFS='|' read -r desc flag id str expect; do
	case $desc in
	'#'* | '') continue ;;
	esac
	n=$((n + 1))
	mkfmt "row$n.po" "$flag" "$id" "$str"
	"$REAL_MSGFMT" -c -o /dev/null "row$n.po" >/dev/null 2>&1
	rr=$?
	want=0
	[ "$expect" = err ] && want=1
	if [ $rr -ne $want ]; then
		fail "diff formats: table row '$desc' agrees with the reference" \
		    "reference exit status $rr, table says $expect"
	fi
	same_verdict "$desc" "row$n.po"
done <"$TESTS/fmttypes.tbl"

# a catalog with every kind of entry in it
cat >mixed.po <<'PO'
msgid ""
msgstr ""
"Project-Id-Version: t 1\n"
"PO-Revision-Date: 2020-01-01 00:00+0000\n"
"Last-Translator: T <t@example.invalid>\n"
"Language-Team: none\n"
"Language: xx\n"
"MIME-Version: 1.0\n"
"Content-Type: text/plain; charset=UTF-8\n"
"Content-Transfer-Encoding: 8bit\n"
"Plural-Forms: nplurals=2; plural=(n != 1);\n"

#, gcc-internal-format
msgid "bad %<quote"
msgstr "bad %<quote"

#, gcc-internal-format
msgid "a %<b%> %s"
msgstr "a %<b %s"

#, gfc-internal-format
msgid "a %C %d"
msgstr "b %d"

#, perl-brace-format
msgid "a {name}"
msgstr "b"

#, perl-format
msgid "a %s %d"
msgstr "b %d %s"

#, c-format, perl-format
msgid "f %s"
msgstr "g %d"

#, c-format
msgid "a %<PRIu64>"
msgstr "b %<PRIx64>"

#, fuzzy, gcc-internal-format
msgid "h %s"
msgstr "i %d"

#, gcc-internal-format
msgid "j %s"
msgstr ""

#, gcc-internal-format
msgid "a %d file"
msgid_plural "a %d files"
msgstr[0] "un fichier"
msgstr[1] "%d fichiers"
PO
same_verdict "mixed catalog" mixed.po
"$REAL_MSGFMT" -c -f -o /dev/null mixed.po >r.out 2>&1
rr=$?
"$MSGFMT" -c -f -o /dev/null mixed.po >m.out 2>&1
rm_=$?
eq_text "diff formats: mixed catalog with -f" \
    "$rr:$(sed -n 's/.*found \([0-9]*\) fatal.*/\1/p' r.out)" \
    "$rm_:$(sed -n 's/.*found \([0-9]*\) fatal.*/\1/p' m.out)"

finish
