#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Differential test: msgfmt -c verdicts and diagnostics locations against
# the reference msgfmt.  Run only inside the build container (MSGC_DIFF=1).
. "$TESTS/lib.sh"

fresh dck

# locs FILE: the "file:line" prefixes of all diagnostic lines, sorted.
locs() {
	grep -oE '^[A-Za-z0-9_./-]+:[0-9]+' "$1" | sort
}
# summary FILE: the "found N fatal errors" count, or 0.
summary() {
	sed -n 's/.*found \([0-9]*\) fatal error.*/\1/p' "$1" | head -1 | sed 's/^$/0/'
}

compare() {
	desc=$1
	shift
	"$REAL_MSGFMT" "$@" >r.out 2>r.err
	rr=$?
	"$MSGFMT" "$@" >m.out 2>m.err
	rm_=$?
	locs r.err >r.loc
	locs m.err >m.loc
	sr=$(summary r.err)
	sm=$(summary m.err)
	if [ $rr -eq $rm_ ] && [ "$sr" = "$sm" ] && cmp -s r.loc m.loc; then
		pass "diff check: $desc"
	else
		fail "diff check: $desc" "reference: rc=$rr errors=$sr
$(cat r.err)
msgc: rc=$rm_ errors=$sm
$(cat m.err)"
	fi
}

n=0
while IFS='|' read -r desc pf id pl s0 s1 s2 expect; do
	case $desc in
	'#'* | '') continue ;;
	esac
	n=$((n + 1))
	mkpo "case$n.po" "$pf" "$id" "$pl" "$s0" "$s1" "$s2"
	"$REAL_MSGFMT" -c -o /dev/null "case$n.po" >/dev/null 2>&1
	rr=$?
	want=0
	[ "$expect" = err ] && want=1
	if [ $rr -ne $want ]; then
		fail "diff check: table row '$desc' agrees with the reference" \
		    "reference exit status $rr, table says $expect"
	fi
	compare "$desc" -c -o /dev/null "case$n.po"
done <"$TESTS/fmtcases.tbl"

for f in *.po; do
	compare "$f -c" -c -o /dev/null "$f"
	compare "$f --check-header" --check-header -o /dev/null "$f"
	compare "$f --check-format" --check-format -o /dev/null "$f"
done

# syntax errors: the same entries are rejected on the same lines
while IFS='|' read -r desc text; do
	case $desc in
	'#'* | '') continue ;;
	esac
	printf '%b' "$text" >syn.po
	compare "syntax: $desc" -o /dev/null syn.po
done <<'TBL'
unterminated string|msgid "a\nmsgstr "b"\n
bad escape|msgid "a\\q"\nmsgstr "b"\n
bad hex escape|msgid "a"\nmsgstr "\\x"\n
EOT in msgstr|msgid "a"\nmsgstr "\\x4"\n
EOT in msgid|msgid "\\004"\nmsgstr "b"\n
missing msgstr|msgid "a"\n
msgstr first|msgstr "a"\n
two msgids|msgid "a"\nmsgid "b"\nmsgstr "c"\n
plural without forms|msgid "a"\nmsgid_plural "b"\nmsgstr "c"\n
index out of order|msgid "a"\nmsgid_plural "b"\nmsgstr[1] "c"\n
index repeated|msgid "a"\nmsgid_plural "b"\nmsgstr[0] "c"\nmsgstr[0] "d"\n
stray text|msgid "a"\nmsgstr "b"\nhello\n
text after string|msgid "a" x\nmsgstr "b"\n
missing quote|msgid a\nmsgstr "b"\n
continuation without keyword|"a"\nmsgid "b"\nmsgstr "c"\n
duplicate|msgid "a"\nmsgstr "b"\n\nmsgid "a"\nmsgstr "c"\n
duplicate with context|msgctxt "x"\nmsgid "a"\nmsgstr "b"\n\nmsgctxt "x"\nmsgid "a"\nmsgstr "c"\n
context twice|msgctxt "x"\nmsgctxt "y"\nmsgid "a"\nmsgstr "b"\n
keyword without string|msgid\nmsgstr "x"\n
keyword then string on the next line|msgid\n"a"\nmsgstr\n"b"\n
obsolete entry with a bad plural form|#~ msgid "a"\n#~ msgid_plural "b"\n#~ msgstr "c"\n
obsolete entry is checked like others|#~ msgid "a\\q"\n#~ msgstr "c"\n
stray msgstr then strings|msgstr "a"\n"b"\n"c"\n
charset not at the start of a line|msgid ""\nmsgstr "X: y"\n"Content-Type: text/plain; charset=ISO-8859-1"\n\nmsgid "a"\nmsgstr "\\351"\n
two errors|msgid "a\\q"\nmsgstr "b"\n\nmsgid "c\\q"\nmsgstr "d"\n
TBL

finish
