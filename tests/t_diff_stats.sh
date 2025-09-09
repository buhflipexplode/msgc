#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Differential test: --statistics output against the reference msgfmt.
# Run only inside the build container (MSGC_DIFF=1).
. "$TESTS/lib.sh"

fresh dst

# stats_of TOOL OPTIONS... -- FILES...: the statistics line, or nothing.
stats_of() {
	tool=$1
	shift
	"$tool" "$@" 2>&1 >/dev/null | grep -E '^[0-9]+ translated message' || true
}

for f in *.po; do
	for o in "--statistics" "--statistics -f" "--statistics -c" "-v" "--statistics --check-format"; do
		# shellcheck disable=SC2086
		r=$(stats_of "$REAL_MSGFMT" $o -o /dev/null "$f")
		# shellcheck disable=SC2086
		m=$(stats_of "$MSGFMT" $o -o /dev/null "$f")
		eq_text "diff stats: $f $o" "$r" "$m"
	done
done
for n in 0 1 2 3; do
	{
		printf 'msgid ""\nmsgstr ""\n"Content-Type: text/plain; charset=UTF-8\\n"\n\n'
		i=0
		while [ $i -lt $n ]; do
			printf 'msgid "t%d"\nmsgstr "x"\n\n' $i
			printf '#, fuzzy\nmsgid "f%d"\nmsgstr "x"\n\n' $i
			printf 'msgid "u%d"\nmsgstr ""\n\n' $i
			i=$((i + 1))
		done
	} >cnt$n.po
	r=$(stats_of "$REAL_MSGFMT" --statistics -o /dev/null cnt$n.po)
	m=$(stats_of "$MSGFMT" --statistics -o /dev/null cnt$n.po)
	eq_text "diff stats: $n of each kind" "$r" "$m"
done
# several files
r=$(stats_of "$REAL_MSGFMT" --statistics -o /dev/null merge1.po merge2.po)
m=$(stats_of "$MSGFMT" --statistics -o /dev/null merge1.po merge2.po)
eq_text "diff stats: two files" "$r" "$m"
# where the line goes
"$REAL_MSGFMT" --statistics -o /dev/null merge1.po >r.out 2>/dev/null
"$MSGFMT" --statistics -o /dev/null merge1.po >m.out 2>/dev/null
eq_text "diff stats: nothing on standard output" "$(wc -c <r.out | tr -d ' ')" "$(wc -c <m.out | tr -d ' ')"

finish
