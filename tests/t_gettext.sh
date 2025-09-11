#!/bin/sh
# SPDX-License-Identifier: 0BSD
# shellcheck disable=SC1003 # backslashes before quotes are part of the tests
# The gettext and ngettext programs.
. "$TESTS/lib.sh"

fresh gt
mkdir -p lc/xx/LC_MESSAGES
"$MSGFMT" -o lc/xx/LC_MESSAGES/d.mo gt.po 2>/dev/null
"$MSGFMT" -o lc/xx/LC_MESSAGES/e.mo gt2.po 2>/dev/null

# glibc and musl ignore LANGUAGE in the "C" locale
LOC=
for l in en_US.UTF-8 en_US.utf8 de_DE.UTF-8 de_DE.utf8 C.UTF-8 C.utf8; do
	if LANGUAGE=xx LC_ALL=$l TEXTDOMAINDIR=$T/gt/lc "$GETTEXT" -d d hello 2>/dev/null |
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
printf '# gettext locale: %s\n' "$LOC"
LANGUAGE=xx
LC_ALL=$LOC
TEXTDOMAINDIR=$T/gt/lc
export LANGUAGE LC_ALL TEXTDOMAINDIR
unset TEXTDOMAIN

# g DESC EXPECTED ARGS...: standard output of gettext
g() {
	d=$1
	e=$2
	shift 2
	"$GETTEXT" "$@" >g.out 2>g.err
	eq_text "gettext: $d" "$e" "$(cat g.out; echo x)"
}
# n DESC EXPECTED ARGS...: standard output of ngettext
n() {
	d=$1
	e=$2
	shift 2
	"$NGETTEXT" "$@" >g.out 2>g.err
	eq_text "ngettext: $d" "$e" "$(cat g.out; echo x)"
}
nl='
'
tab=$(printf '\t')

g "-d" "witajx" -d d hello
g "domain operand" "witajx" d hello
g "no domain: untranslated" "hellox" hello
with_env TEXTDOMAIN 'd' g "TEXTDOMAIN" "witajx" hello
with_env TEXTDOMAIN 'e' g "-d beats TEXTDOMAIN" "witajx" -d d hello
with_env TEXTDOMAIN 'e' g "operand beats TEXTDOMAIN" "witajx" d hello
g "untranslated" "nonexistentx" -d d nonexistent
g "no newline without -s" "witajx" -d d -n hello
g "-e keeps tab of the catalog" "TAB${tab}HEREx" -d d -e 'tab\there'
g "without -e the id is literal" 'tab\therex' -d d 'tab\there'
g "-e on an escaped backslash" "esc-litx" -d d -e 'e\\n'
g "-E" "witajx" -E -d d hello
g "-e newline" "NL!${nl}x" -d d -e 'nl\n'
g "-e octal" "A${tab}Bx" -e 'A\11B'
g "-e unknown escapes stay" 'q\q\x41\"x' -e 'q\q\x41\"'
g "-e NUL ends the text" "ax" -e 'a\0b'
g "-e lone backslash" 'a\x' -e 'a\'
g "-c" "otworz-menux" -d d -c menu open
g "--context" "otworz-menux" -d d --context=menu open
g "unknown context" "openx" -d d -c nomenu open
g "empty context" "openx" -d d -c '' open
g "plain message with context in the catalog" "otworzx" -d d open
g "-s" "witaj two words${nl}x" -d d -s hello 'two words'
g "-s -n" "witaj worldx" -d d -sn hello world
g "-s no operands" "${nl}x" -s
g "-s no operands -n" "x" -s -n
g "-s -e" "a${nl}b c${tab}d${nl}x" -s -e 'a\nb' 'c\td'
g "-s with --" "-a b${nl}x" -s -- -a b
g "--domain=" "witajx" --domain=d hello
g "--domain TEXT" "witajx" --domain d hello
g "abbreviated option" "witajx" --dom=d hello
g "-- ends options" "-dx" -- -d
g "options end at the first operand" "x" hello -d d
g "empty id gives the header" "Content-Type: text/plain; charset=UTF-8${nl}x" -d e ''
rc_is "gettext: no operands" 1 "$GETTEXT"
rc_is "gettext: only -d" 1 "$GETTEXT" -d d
rc_is "gettext: three operands" 1 "$GETTEXT" d hello extra
rc_is "gettext: option after operand" 1 "$GETTEXT" hello -d d
rc_is "gettext: unknown option" 1 "$GETTEXT" --bogus
rc_is "gettext: invalid short option" 1 "$GETTEXT" -z hello
rc_is "gettext: missing argument" 1 "$GETTEXT" -d
rc_is "gettext: --help" 0 "$GETTEXT" --help
rc_is "gettext: -h with operands" 0 "$GETTEXT" -h extra
rc_is "gettext: --version" 0 "$GETTEXT" --version
"$GETTEXT" --version >v.out
eq_text "gettext: first version line" "gettext (msgc, gettext-compatible) 0.26" "$(sed -n 1p v.out)"
"$NGETTEXT" --version >v.out
eq_text "ngettext: first version line" "ngettext (msgc, gettext-compatible) 0.26" "$(sed -n 1p v.out)"
"$GETTEXT" -d d hello extra >g.out 2>&1
eq_text "gettext: two operands name the domain even with -d" "extra" "$(cat g.out)"

# ngettext: three plural forms (Polish rule)
n "1" "jeden plikx" -d d "one file" "%d files" 1
n "2" "%d plikix" -d d "one file" "%d files" 2
n "5" "%d plikowx" -d d "one file" "%d files" 5
n "22" "%d plikix" -d d "one file" "%d files" 22
n "11" "%d plikowx" -d d "one file" "%d files" 11
n "0" "%d plikowx" -d d "one file" "%d files" 0
n "domain operand" "%d plikix" d "one file" "%d files" 2
with_env TEXTDOMAIN 'd' n "TEXTDOMAIN" "%d plikix" "one file" "%d files" 2
n "no domain, count 1" "one filex" "one file" "%d files" 1
n "no domain, count 2" "%d filesx" "one file" "%d files" 2
n "context" "rzeczyx" -d d -c c "one thing" "many things" 2
n "unknown context, plural" "many thingsx" -d d -c nope "one thing" "many things" 2
n "unknown context, singular" "one thingx" -d d -c nope "one thing" "many things" 1
n "untranslated, 1" "nopex" -d d nope nopes 1
n "untranslated, 0" "nopesx" -d d nope nopes 0
n "-e" "p${tab}x" -d d -e 'n\t' 'p\t' 2
n "without -e" 'p\tx' -d d 'n\t' 'p\t' 2
n "four operands, first is domain" "ax" -d d x a b 1
# counts that are not decimal numbers count as 99
for c in abc -1 1.5 1abc ' 2' +2 0x2 ''; do
	n "count '$c' is 99" "%d plikowx" -d d "one file" "%d files" "$c"
done
n "count 99 itself" "%d plikowx" -d d "one file" "%d files" 99
n "count 4 (Polish form 1)" "%d plikix" -d d "one file" "%d files" 4
n "huge count" "%d plikowx" -d d "one file" "%d files" 99999999999999999999
n "count with leading zero" "jeden plikx" -d d "one file" "%d files" 01
rc_is "ngettext: missing operands" 1 "$NGETTEXT" -d d nope nopes
rc_is "ngettext: no operands" 1 "$NGETTEXT"
rc_is "ngettext: five operands" 1 "$NGETTEXT" a b c d e
rc_is "ngettext: -n is not an option" 1 "$NGETTEXT" -n -d d nope nopes 1
rc_is "ngettext: -s is not an option" 1 "$NGETTEXT" -s -d d nope nopes 1
rc_is "ngettext: -E" 0 "$NGETTEXT" -E -d d nope nopes 1
rc_is "ngettext: --help" 0 "$NGETTEXT" --help

finish
