#!/bin/sh
# SPDX-License-Identifier: 0BSD
# msgmerge, xgettext and msginit stand-ins.
. "$TESTS/lib.sh"

fresh stand

# --- msgmerge
"$MSGMERGE" basic.po sample.pot >mm.out
eq_file "msgmerge: DEF.po is copied to standard output" basic.po mm.out
"$MSGMERGE" -o mm.po basic.po sample.pot
eq_file "msgmerge: -o FILE" basic.po mm.po
"$MSGMERGE" --output-file=mm2.po basic.po sample.pot
eq_file "msgmerge: --output-file=FILE" basic.po mm2.po
cp basic.po upd.po
"$MSGMERGE" --update upd.po sample.pot
eq_file "msgmerge: --update leaves DEF.po alone" basic.po upd.po
"$MSGMERGE" -U upd.po sample.pot
eq_file "msgmerge: -U" basic.po upd.po
for o in -q --quiet --no-fuzzy-matching -N --no-wrap --no-location -s --sort-output \
    --for-msgfmt --previous --backup=none --suffix=.bak -w80 --width=79 \
    -C/dev/null --compendium=/dev/null --lang=de --color=never --verbose -v \
    --strict --multi-domain -m; do
	rc_is "msgmerge: accepts $o" 0 "$MSGMERGE" $o -o /dev/null basic.po sample.pot
done
rc_is "msgmerge: --update -q /dev/null /dev/null" 0 "$MSGMERGE" --update -q \
    /dev/null /dev/null
rc_is "msgmerge: one operand" 1 "$MSGMERGE" basic.po
rc_is "msgmerge: three operands" 1 "$MSGMERGE" basic.po sample.pot sample.pot
rc_is "msgmerge: missing DEF.po" 1 "$MSGMERGE" nonexistent.po sample.pot
rc_is "msgmerge: missing REF.pot" 1 "$MSGMERGE" basic.po nonexistent.pot
"$MSGMERGE" --help >mmh.out
has_text "msgmerge: help names --update" "--update" mmh.out
has_text "msgmerge: help names --for-msgfmt" "--for-msgfmt" mmh.out

# --- xgettext
"$XGETTEXT" -o x.pot hello.c
[ -s x.pot ] && pass "xgettext: -o FILE" || fail "xgettext: -o FILE"
has_text "xgettext: header entry" 'msgid ""' x.pot
has_text "xgettext: charset" 'charset=' x.pot
has_text "xgettext: creation date" 'POT-Creation-Date: ' x.pot
has_text "xgettext: MIME-Version" 'MIME-Version: 1.0' x.pot
"$MSGFMT" -c -o /dev/null x.pot >x.err 2>&1
rc_is "xgettext: the template is valid for msgfmt" 0 "$MSGFMT" -o /dev/null x.pot
"$XGETTEXT" hello.c
[ -s messages.po ] && pass "xgettext: default output is messages.po" ||
    fail "xgettext: default output is messages.po"
"$XGETTEXT" -d foo hello.c
[ -s foo.po ] && pass "xgettext: -d NAME writes NAME.po" ||
    fail "xgettext: -d NAME writes NAME.po"
"$XGETTEXT" --default-domain=bar hello.c
[ -s bar.po ] && pass "xgettext: --default-domain=NAME" ||
    fail "xgettext: --default-domain=NAME"
mkdir od
"$XGETTEXT" -p od -d baz hello.c
[ -s od/baz.po ] && pass "xgettext: -p DIR" || fail "xgettext: -p DIR"
"$XGETTEXT" --output-dir=od -o inod.pot hello.c
[ -s od/inod.pot ] && pass "xgettext: -o relative to --output-dir" ||
    fail "xgettext: -o relative to --output-dir"
"$XGETTEXT" -o - hello.c >xs.out
[ -s xs.out ] && [ ! -e - ] && pass "xgettext: -o - writes to standard output" ||
    fail "xgettext: -o - writes to standard output"
"$XGETTEXT" --package-name=pk --package-version=1.2 \
    --msgid-bugs-address=bugs@example.invalid --copyright-holder=Holder \
    -o meta.pot hello.c
has_text "xgettext: package name and version" 'Project-Id-Version: pk 1.2' meta.pot
has_text "xgettext: bug address" 'Report-Msgid-Bugs-To: bugs@example.invalid' meta.pot
has_text "xgettext: copyright holder" 'Copyright (C) YEAR Holder' meta.pot
"$XGETTEXT" --omit-header -o nohdr.pot hello.c
eq_text "xgettext: --omit-header writes an empty template" "0" "$(wc -c <nohdr.pot | tr -d ' ')"
SOURCE_DATE_EPOCH=86400 "$XGETTEXT" -o d1.pot hello.c
SOURCE_DATE_EPOCH=86400 "$XGETTEXT" -o d2.pot hello.c
eq_file "xgettext: SOURCE_DATE_EPOCH makes the output reproducible" d1.pot d2.pot
has_text "xgettext: ... with that date" 'POT-Creation-Date: 1970-01-02 00:00+0000' d1.pot
printf 'hello.c\n' >files.in
rc_is "xgettext: -f FILE" 0 "$XGETTEXT" -f files.in -o /dev/null
rc_is "xgettext: --files-from" 0 "$XGETTEXT" --files-from=files.in -o /dev/null
printf '# comment\n\nhello.c\n' >files2.in
rc_is "xgettext: -f skips comments and blank lines" 0 "$XGETTEXT" -f files2.in -o /dev/null
printf 'nonexistent.c\n' >files3.in
rc_is "xgettext: -f names a missing file" 1 "$XGETTEXT" -f files3.in -o /dev/null
: >empty.in
rm -f nothing.pot
"$XGETTEXT" -f empty.in -o nothing.pot
[ ! -e nothing.pot ] && pass "xgettext: an empty list writes no file" ||
    fail "xgettext: an empty list writes no file"
"$XGETTEXT" -f empty.in --force-po -o forced.pot
[ -s forced.pot ] && pass "xgettext: --force-po writes it" || fail "xgettext: --force-po writes it"
rc_is "xgettext: no input at all" 1 "$XGETTEXT" -o /dev/null
rc_is "xgettext: -j without the file" 1 "$XGETTEXT" -j -o nonexistent.pot hello.c
rc_is "xgettext: -D DIR" 0 "$XGETTEXT" -D . -o /dev/null hello.c
cp x.pot keep.pot
"$XGETTEXT" -j -o keep.pot hello.c
eq_file "xgettext: -j leaves an existing file" x.pot keep.pot
for o in -k_ --keyword=_ -kN_ -k --flag=_:1:c-format -c -cTRANS: --add-comments \
    --from-code=UTF-8 -LC --language=C++ -a --extract-all -n --add-location \
    --no-location -s --sort-output -F --sort-by-file --no-wrap -w80 --width=80 \
    --force-po --foreign-user --strict --color=never --check=ellipsis-unicode \
    --boost -T --trigraphs -x/dev/null --exclude-file=/dev/null -i --indent \
    --sentence-end=single -v; do
	rc_is "xgettext: accepts $o" 0 "$XGETTEXT" $o -o /dev/null hello.c
done
rc_is "xgettext: missing input file" 1 "$XGETTEXT" -o /dev/null nonexistent.c
rc_is "xgettext: missing -f list" 1 "$XGETTEXT" -f nonexistent.in -o /dev/null
rc_is "xgettext: unwritable output" 1 "$XGETTEXT" -o /nonexistent-dir/x.pot hello.c

# --- msginit
"$MSGINIT" -i sample.pot -l de_DE.UTF-8 -o de.po --no-translator
[ -s de.po ] && pass "msginit: -i, -l and -o" || fail "msginit: -i, -l and -o"
has_text "msginit: language filled in" 'Language: de_DE' de.po
has_text "msginit: charset" 'charset=UTF-8' de.po
has_text "msginit: translator" 'Last-Translator: ' de.po
lacks_text "msginit: placeholder translator removed" 'FULL NAME' de.po
lacks_text "msginit: placeholder date removed" 'YEAR-MO-DA' de.po
lacks_text "msginit: fuzzy header flag removed" '#, fuzzy' de.po
has_text "msginit: messages are copied" 'msgid "hello"' de.po
has_text "msginit: plural forms added" 'Plural-Forms: nplurals=2; plural=(n != 1);' de.po
rc_is "msginit: the result compiles with -c" 0 "$MSGFMT" -o /dev/null de.po
"$MSGINIT" -i sample.pot -l pl -o pl.po --no-translator
has_text "msginit: Polish plural forms" 'nplurals=3;' pl.po
"$MSGINIT" -i sample.pot -l ja -o ja.po --no-translator
has_text "msginit: Japanese plural forms" 'nplurals=1; plural=0;' ja.po
"$MSGINIT" -i sample.pot -l fr --no-translator
[ -s fr.po ] && pass "msginit: output defaults to LOCALE.po" ||
    fail "msginit: output defaults to LOCALE.po"
"$MSGINIT" -i sample.pot -l sv -o - --no-translator >sv.out
has_text "msginit: -o - writes to standard output" 'Language: sv' sv.out
mkdir tdir
cp sample.pot tdir/only.pot
(cd tdir && "$MSGINIT" -l it --no-translator) && [ -s tdir/it.po ] &&
    pass "msginit: finds the only .pot file" || fail "msginit: finds the only .pot file"
LC_ALL=es_ES.UTF-8 "$MSGINIT" -i sample.pot -o es.po --no-translator
has_text "msginit: language from the environment" 'Language: es_ES' es.po
rc_is "msginit: missing template" 1 "$MSGINIT" -i nonexistent.pot -l de -o /dev/null
rc_is "msginit: no template to find" 1 sh -c "cd tdir && rm only.pot && '$MSGINIT' -l it"
for o in --no-wrap -w80 --width=80 --color=never; do
	rc_is "msginit: accepts $o" 0 "$MSGINIT" $o -i sample.pot -l de -o /dev/null
done

finish
