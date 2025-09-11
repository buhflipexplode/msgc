#!/bin/sh
# SPDX-License-Identifier: 0BSD
# shellcheck disable=SC1003 # backslashes before quotes are part of the tests
# Differential test: gettext and ngettext against the reference tools,
# comparing standard output and exit status.  Run only inside the build
# container (MSGC_DIFF=1).
. "$TESTS/lib.sh"

fresh dgt
mkdir -p lc/xx/LC_MESSAGES
"$MSGFMT" -o lc/xx/LC_MESSAGES/d.mo gt.po 2>/dev/null
"$MSGFMT" -o lc/xx/LC_MESSAGES/e.mo gt2.po 2>/dev/null

LOC=
for l in en_US.UTF-8 en_US.utf8 de_DE.UTF-8 de_DE.utf8 C.UTF-8 C.utf8; do
	if LANGUAGE=xx LC_ALL=$l TEXTDOMAINDIR=$T/dgt/lc "$GETTEXT" -d d hello 2>/dev/null |
	    grep -q witaj; then
		LOC=$l
		break
	fi
done
if [ -z "$LOC" ]; then
	printf '# %s: skipped (no usable locale)\n' "$TESTNAME"
	finish
	exit
fi
LANGUAGE=xx
LC_ALL=$LOC
TEXTDOMAINDIR=$T/dgt/lc
export LANGUAGE LC_ALL TEXTDOMAINDIR
unset TEXTDOMAIN

# both KIND ARGS...: KIND is gettext or ngettext
both() {
	kind=$1
	shift
	shown=$(printf '%s' "$*" | tr '\n' '~')
	if [ "$kind" = gettext ]; then
		real=$REAL_GETTEXT
		ours=$GETTEXT
	else
		real=$REAL_NGETTEXT
		ours=$NGETTEXT
	fi
	"$real" "$@" >real.out 2>/dev/null
	rr=$?
	"$ours" "$@" >ours.out 2>/dev/null
	ro=$?
	if [ $rr -ne $ro ]; then
		fail "diff $kind $shown" "exit status: reference $rr, msgc $ro"
	elif cmp -s real.out ours.out; then
		pass "diff $kind $shown"
	else
		fail "diff $kind $shown" "$(od -c real.out | head -3)
$(od -c ours.out | head -3)"
	fi
}

# rc_both KIND ARGS...: the help and version texts are our own, so only the
# exit status is compared
rc_both() {
	kind=$1
	shift
	if [ "$kind" = gettext ]; then
		real=$REAL_GETTEXT
		ours=$GETTEXT
	else
		real=$REAL_NGETTEXT
		ours=$NGETTEXT
	fi
	"$real" "$@" >/dev/null 2>&1
	rr=$?
	"$ours" "$@" >/dev/null 2>&1
	ro=$?
	eq_text "diff $kind $* (exit status)" "$rr" "$ro"
}

for a in "-d d hello" "d hello" "hello" "-d d nonexistent" "-d d -n hello" \
    "-d d -c menu open" "-d d --context=menu open" "-d d -c nomenu open" \
    "-d d -c  open" "-d d open" "-d d -s hello world" "-s hello" "-s" "-s -n" \
    "-d d -sn hello world" "-nd d hello" "-dd hello" "--domain=d hello" \
    "--domain d hello" "--dom=d hello" "-d e hello" "e hello" "-d d -d e hello" \
    "-d e -d d hello" "-c a -c menu -d d open" "-E -d d hello" \
    "-d d hello extra" "d hello extra" "hello -d d" "-d d" "" "-d" "--bogus" \
    "-z" "-d d --" "-- -d" "-s -- -a b"; do
	# shellcheck disable=SC2086
	both gettext $a
done
# arguments with spaces and escapes are given one by one
both gettext -d d ''
both gettext -d e ''
both gettext -d d -c '' open
both gettext -d d -e 'tab\there'
both gettext -d d 'tab\there'
both gettext -d d -e 'e\\n'
both gettext -d d 'e\\n'
both gettext -d d -e 'nl\n'
both gettext -d d 'nl
'
both gettext -e 'a\tb\nc'
both gettext -e 'a\x41\101\0b\cd\e'
both gettext -e 'x\0y'
both gettext -e 'q\qz\"w\'\''v\\'
both gettext -e 'a\a\b\f\n\r\t\vz'
both gettext -e 'end\'
both gettext -e '\'
both gettext -e 'o\1\12\123\1234 z'
both gettext -e 'h\x\x4\x41g\x414'
both gettext -e 'uAz\U00000041'
both gettext -e -s 'a\nb' 'c\td'
both gettext -s -e -- a
both gettext -s 'a
b'
both gettext -d d -s hello 'two words'
both gettext -d d -e -n 'tab\there'
both gettext -c menu -s open
both gettext -c menu -d d -e open
rc_both gettext --help
rc_both gettext -h extra
rc_both gettext --version extra
rc_both gettext -V
with_env TEXTDOMAIN 'd' both gettext hello
with_env TEXTDOMAIN 'd' both gettext -s hello world
with_env TEXTDOMAIN 'd' both gettext -s -n hello world
with_env TEXTDOMAIN 'e' both gettext -d d hello
with_env TEXTDOMAIN 'e' both gettext d hello
with_env TEXTDOMAIN '' both gettext hello
with_env TEXTDOMAIN '' both gettext -s hello
with_env TEXTDOMAINDIR /nonexistent both gettext -d d hello
with_env LANGUAGE 'C' both gettext -d d hello
with_env LANGUAGE '' both gettext -d d hello
with_env LANGUAGE 'xx:yy' both gettext -d d hello
with_env LANGUAGE 'yy' both gettext -d d hello

for a in "-d d one_file %d_files 1" "-d d one_file %d_files 2" "-d d one_file %d_files 5" \
    "-d d one_file %d_files 22" "-d d one_file %d_files 0" "-d d one_file %d_files 11" \
    "d one_file %d_files 2" "one_file %d_files 2" "-d d -c c one_thing many_things 2" \
    "-d d -c nope one_thing many_things 2" "-d d nope nopes 1" "-d d nope nopes 2" \
    "-d d nope nopes 0" "-d d nope nopes abc" "-d d nope nopes -1" "-d d nope nopes 1.5" \
    "-d d nope nopes 99999999999999999999" "-d d nope nopes 18446744073709551615" \
    "-d d nope nopes 18446744073709551616" "-d d nope nopes 0x2" "-d d nope nopes +2" \
    "-d d nope nopes 02" "-d d nope" "-d d nope nopes" "" "-d d nope nopes 2 extra" \
    "a b 1 2" "a b c d" "a b c d e" "-n -d d nope nopes 1" "-s -d d nope nopes 1" \
    "-E -d d nope nopes 1" "-d d x a b 1" "-d e a b 1" \
    "-z" "--bogus" "-d"; do
	# shellcheck disable=SC2086
	both ngettext $a
done
rc_both ngettext --help
rc_both ngettext --version
both ngettext -d d one_file '%d files' ' 2'
both ngettext -d d one_file '%d files' ''
both ngettext -d d -e 'n\t' 'p\t' 1
both ngettext -d d -e 'n\t' 'p\t' 2
both ngettext -d d 'n\t' 'p\t' 2
for c in 1 2 3 4 5 9 10 11 12 14 21 22 24 25 99 100 101 102 111 112 1000 4294967295 \
    4294967296 4294967297 4294967302; do
	both ngettext -d d "one file" "%d files" $c
done
with_env TEXTDOMAIN 'd' both ngettext "one file" "%d files" 2
with_env TEXTDOMAIN 'd' both ngettext d one two 3

finish
