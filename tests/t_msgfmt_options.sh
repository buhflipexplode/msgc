#!/bin/sh
# SPDX-License-Identifier: 0BSD
# msgfmt command line: output selection, statistics, modes, errors.
. "$TESTS/lib.sh"

fresh opt

# --- output selection
"$MSGFMT" -o a.mo merge1.po
[ -s a.mo ] && pass "opt: -o FILE" || fail "opt: -o FILE"
"$MSGFMT" --output-file=b.mo merge1.po
eq_file "opt: --output-file=FILE" a.mo b.mo
"$MSGFMT" --output-file c.mo merge1.po
eq_file "opt: --output-file FILE" a.mo c.mo
"$MSGFMT" -oc2.mo merge1.po
eq_file "opt: -oFILE" a.mo c2.mo
"$MSGFMT" -o - merge1.po >d.mo
eq_file "opt: -o - writes to standard output" a.mo d.mo
"$MSGFMT" merge1.po
[ -s messages.mo ] && pass "opt: default output is messages.mo" ||
    fail "opt: default output is messages.mo"
eq_file "opt: default output has the same bytes" a.mo messages.mo
"$MSGFMT" merge1.po -o e.mo
eq_file "opt: options after operands" a.mo e.mo
"$MSGFMT" -o f.mo - <merge1.po
eq_file "opt: standard input as input file" a.mo f.mo
mkdir sub
"$MSGFMT" -D sub -o g.mo merge1.po
eq_file "opt: -D falls back to the current directory" a.mo g.mo
cp merge1.po sub/only_in_sub.po
"$MSGFMT" -D sub -o h.mo only_in_sub.po
eq_file "opt: -D searches the directory" a.mo h.mo
"$MSGFMT" --directory=sub -o h2.mo only_in_sub.po
eq_file "opt: --directory=DIR" a.mo h2.mo
rm -f none.mo
"$MSGFMT" -o none.mo empty.po
[ ! -e none.mo ] && pass "opt: a catalog without entries writes no file" ||
    fail "opt: a catalog without entries writes no file"
rc_is "opt: ... and succeeds" 0 "$MSGFMT" -o none.mo empty.po

# --- merging several inputs
"$MSGFMT" -o m.mo merge1.po merge2.po
"$MSGUNFMT" m.mo | grep -c '^msgid' >cnt
eq_text "opt: two inputs are merged" "4" "$(cat cnt)"
"$MSGFMT" -o dup.mo dup.po >dup.err 2>&1
eq_text "opt: duplicate message is fatal" "1" "$?"
has_text "opt: duplicate is reported with a line number" "dup.po:5:" dup.err
has_text "opt: and the first definition" "dup.po:3:" dup.err
[ ! -e dup.mo ] && pass "opt: no output after a duplicate" ||
    fail "opt: no output after a duplicate"
rc_is "opt: the same file twice is a duplicate" 1 "$MSGFMT" -o /dev/null \
    merge1.po merge1.po

# --- statistics
stat() { "$MSGFMT" --statistics -o /dev/null "$@" 2>&1; }
eq_text "stats: mixed" "9 translated messages, 1 fuzzy translation, 2 untranslated messages." \
    "$(stat basic.po)"
eq_text "stats: with --use-fuzzy the same counts" \
    "9 translated messages, 1 fuzzy translation, 2 untranslated messages." \
    "$(stat -f basic.po)"
eq_text "stats: two translated" "2 translated messages." "$(stat merge1.po)"
printf 'msgid "a"\nmsgstr "b"\n' >one.po
eq_text "stats: 1 translated" "1 translated message." "$(stat one.po)"
printf 'msgid "a"\nmsgstr ""\n' >unt.po
eq_text "stats: 1 untranslated" "0 translated messages, 1 untranslated message." "$(stat unt.po)"
printf '#, fuzzy\nmsgid "a"\nmsgstr "x"\n' >fz.po
eq_text "stats: 1 fuzzy" "0 translated messages, 1 fuzzy translation." "$(stat fz.po)"
printf '#, fuzzy\nmsgid "a"\nmsgstr ""\n' >fze.po
eq_text "stats: fuzzy with empty msgstr is untranslated" \
    "0 translated messages, 1 untranslated message." "$(stat fze.po)"
eq_text "stats: only a header" "0 translated messages." "$(stat only_header.po)"
eq_text "stats: the header does not count" \
    "1 translated message, 1 fuzzy translation." "$(stat fuzzy_header.po)"
eq_text "stats: -v prints them as well" "1 translated message." \
    "$("$MSGFMT" -v -o /dev/null one.po 2>&1)"
eq_text "stats: nothing without the option" "" \
    "$("$MSGFMT" -o /dev/null one.po 2>&1)"
eq_text "stats: they go to standard error" "" \
    "$("$MSGFMT" --statistics -o /dev/null one.po 2>/dev/null)"
printf 'msgid "a"\nmsgstr "b"\n\nmsgid "p"\nmsgid_plural "ps"\nmsgstr[0] "x"\nmsgstr[1] ""\n' >pl1.po
eq_text "stats: a plural entry counts once, by its first form" \
    "2 translated messages." "$(stat pl1.po)"

# --- fuzzy entries
"$MSGFMT" -o nofuzzy.mo fz.po 2>/dev/null
"$MSGFMT" -f -o fuzzy.mo fz.po 2>/dev/null
[ ! -e nofuzzy.mo ] && [ -s fuzzy.mo ] &&
    pass "fuzzy: skipped unless -f" || fail "fuzzy: skipped unless -f"
"$MSGFMT" --use-fuzzy -o fuzzy2.mo fz.po 2>/dev/null
eq_file "fuzzy: --use-fuzzy" fuzzy.mo fuzzy2.mo
"$MSGFMT" -o fh.mo fuzzy_header.po
"$MSGUNFMT" fh.mo >fh.out
has_text "fuzzy: a fuzzy header is kept" 'charset=UTF-8' fh.out
lacks_text "fuzzy: other fuzzy entries are not" 'peut-etre' fh.out

# --- accepted and ignored options
for o in --strict -C --check-compatibility --check-domain --no-redundancy \
    --check-accelerators --check-accelerators=_ -v; do
	rc_is "accept: $o" 0 "$MSGFMT" $o -o /dev/null merge1.po
done
rc_is "accept: -a 4" 0 "$MSGFMT" -a 4 -o /dev/null merge1.po
rc_is "accept: --alignment=4" 0 "$MSGFMT" --alignment=4 -o /dev/null merge1.po
rc_is "accept: abbreviated long option" 0 "$MSGFMT" --out=/dev/null merge1.po
rc_is "accept: -l and -d with arguments" 0 "$MSGFMT" -l de -d x -o /dev/null merge1.po

# --- modes that are not provided
for o in --java --java2 -j --csharp --csharp-resources --tcl --qt --desktop \
    --xml -P --stringtable-input --properties-output --stringtable-output; do
	"$MSGFMT" $o -o /dev/null merge1.po >mode.out 2>&1
	rc=$?
	if [ $rc -ne 0 ] && grep -q "not supported" mode.out; then
		pass "mode: $o is refused"
	else
		fail "mode: $o is refused" "rc=$rc $(cat mode.out)"
	fi
done

# --- errors
rc_is "err: no input file" 1 "$MSGFMT"
"$MSGFMT" >noargs.out 2>&1
has_text "err: no input file is explained" "no input file" noargs.out
has_text "err: and points to --help" "--help" noargs.out
rc_is "err: missing input file" 1 "$MSGFMT" -o /dev/null nonexistent.po
"$MSGFMT" -o /dev/null nonexistent.po >noent.out 2>&1
has_text "err: missing input file is named" "nonexistent.po" noent.out
rc_is "err: unknown option" 1 "$MSGFMT" --no-such-option merge1.po
rc_is "err: unknown short option" 1 "$MSGFMT" -Z merge1.po
rc_is "err: option without its argument" 1 "$MSGFMT" merge1.po -o
rc_is "err: bad byte order" 1 "$MSGFMT" --endianness=middle -o /dev/null merge1.po
rc_is "err: bad alignment" 1 "$MSGFMT" -a 0 -o /dev/null merge1.po
rc_is "err: unwritable output" 1 "$MSGFMT" -o /nonexistent-dir/x.mo merge1.po

# --- version and help
for p in msgfmt msgmerge xgettext msginit msgcat msgunfmt; do
	"$BIN/$p" --version >ver.out 2>&1
	rc=$?
	first=$(head -n 1 ver.out)
	case $first in
	"$p (msgc, gettext-compatible) 0."[0-9]*) ok=1 ;;
	*) ok=0 ;;
	esac
	if [ $rc -eq 0 ] && [ $ok -eq 1 ]; then
		pass "version: $p"
	else
		fail "version: $p" "rc=$rc first line: $first"
	fi
	lacks_text "version: $p does not claim to be GNU" "GNU" ver.out
	rc_is "help: $p --help" 0 "$BIN/$p" --help
	"$BIN/$p" -V >ver2.out 2>&1
	eq_file "version: $p -V is --version" ver.out ver2.out
done
# the first number on the first line is the compatibility version
v=$("$MSGFMT" --version | head -n 1 | sed 's/[^0-9]*\([0-9][0-9.]*\).*/\1/')
case $v in
0.*) pass "version: first number on the first line is the gettext version ($v)" ;;
*) fail "version: first number on the first line is the gettext version" "$v" ;;
esac
"$MSGFMT" --help >help.out
has_text "help: lists --statistics" "--statistics" help.out
has_text "help: lists --use-fuzzy" "--use-fuzzy" help.out
has_text "help: names the unsupported modes" "--java" help.out

finish
