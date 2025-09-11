#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Differential test: catalogs with system-dependent strings, byte for byte
# against the reference msgfmt, under many option sets.  Run only inside the
# build container (MSGC_DIFF=1).
. "$TESTS/lib.sh"

fresh dsd

# one FILE OPTIONS...
one() {
	f=$1
	shift
	rm -f real.mo ours.mo
	"$REAL_MSGFMT" "$@" -o real.mo "$f" >real.out 2>real.err
	rr=$?
	"$MSGFMT" "$@" -o ours.mo "$f" >ours.out 2>ours.err
	ro=$?
	if [ $rr -ne $ro ]; then
		fail "diff sysdep: $f $*" "exit status: reference $rr, msgc $ro
reference: $(head -3 real.err)
msgc:      $(head -3 ours.err)"
	elif [ -e real.mo ] || [ -e ours.mo ]; then
		if cmp -s real.mo ours.mo; then
			pass "diff sysdep: $f $*"
		else
			fail "diff sysdep: $f $*" "$(cmp real.mo ours.mo 2>&1)"
		fi
	else
		pass "diff sysdep: $f $* (no output)"
	fi
}

for f in sysdep.po sysdep_i.po fuzz/sysdep1.po fuzz/sysdep2.po fuzz/sysdep3.po; do
	one "$f"
	one "$f" --no-redundancy
	one "$f" -f
	one "$f" -f --no-redundancy
	one "$f" -a 8
	one "$f" -a 16 --endianness=big
	one "$f" --endianness=big --no-hash
	one "$f" --no-hash --no-redundancy
	one "$f" -c
	one "$f" --no-convert
done
one sysdep.po sysdep_i.po
one fuzz/sysdep1.po fuzz/sysdep2.po

# small cases: the macro table, positions and edge cases
cases=$T/dsd/cases
mkdir -p "$cases"
n=0
case_po() {
	n=$((n + 1))
	{
		printf 'msgid ""\nmsgstr "Content-Type: text/plain; charset=UTF-8\\n"\n\n'
		printf '#, c-format\nmsgid "%s"\nmsgstr "%s"\n' "$1" "$2"
	} >"$cases/c$n.po"
	one "$cases/c$n.po"
	one "$cases/c$n.po" --no-redundancy
}
for conv in d i o u x X; do
	for w in 8 16 32 64 LEAST8 LEAST16 LEAST32 LEAST64 FAST8 FAST16 FAST32 FAST64 MAX PTR; do
		case_po "v %<PRI$conv$w>" "w %<PRI$conv$w>"
	done
done
case_po 'x %<PRIb32>' 'y'
case_po 'x %<PRId128>' 'y'
case_po 'x %<PRId64' 'y'
case_po 'x %5.3<PRIdMAX>' 'y %-<PRIdMAX>'
case_po 'x %1$<PRId64> %2$<PRIu32>' '%2$<PRIu32>'
case_po 'x %*<PRId64>' 'y'
case_po 'x %.*<PRId64>' 'y'
case_po 'x %'"'"'<PRId64>' 'y'
case_po 'x %1$*2$<PRId64>' 'y'
case_po 'x %l<PRId64>' 'y'
case_po 'x %Id %<PRId64>' 'y'
case_po 'x' '%Id'
case_po 'x' '%I5d'
case_po 'x' '%5I<PRId64>'
case_po 'x' '%q%<PRIu32>'
case_po 'x' '%q%ld%.3f%5<PRIu32>'
case_po 'x %% %<PRId64>' 'y'
case_po 'x %<PRId64> %n' 'y'
# shellcheck disable=SC2016 # the $ signs are PO text
case_po 'x %1$s %1$<PRId64>' 'y'
# shellcheck disable=SC2016
case_po 'x %<PRId64> %1$d' 'y'
case_po 'a' 'b %<PRId64>'
case_po 'a' 'b %<PRIu64> %<PRIdPTR>'
case_po '%<PRId64> %<PRId64>' '%<PRId64>'
case_po '%<PRIdPTR> %<PRId64>' '%<PRId64> %<PRIdPTR>'

# a catalog without a header and one with only macro messages
printf '#, c-format\nmsgid "x %%<PRId64>"\nmsgstr "y"\n' >nohdr.po
one nohdr.po
one nohdr.po --no-redundancy

finish
