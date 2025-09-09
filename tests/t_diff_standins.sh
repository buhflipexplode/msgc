#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Differential test: command lines accepted by the stand-ins, compared with
# the reference msgmerge, xgettext and msginit.  Only exit status and the
# files created are compared.  Run only inside the build container.
. "$TESTS/lib.sh"

fresh dsi

# both TOOL-NAME ARGS...: run the reference and the stand-in in fresh
# copies of the directory and compare status and file list.
both() {
	desc=$1
	tool=$2
	shift 2
	for who in real ours; do
		rm -rf "w_$who"
		mkdir "w_$who"
		cp basic.po sample.pot hello.c merge1.po "w_$who/"
		(
			cd "w_$who" || exit 99
			if [ $who = real ]; then
				eval "\$REAL_$tool" '"$@"' >out 2>err
			else
				eval "\$$tool" '"$@"' >out 2>err
			fi
			echo $? >rc
			find . -type f ! -name out ! -name err | sort >files
		)
	done
	if cmp -s w_real/rc w_ours/rc && cmp -s w_real/files w_ours/files; then
		pass "diff standin: $desc"
	else
		fail "diff standin: $desc" "reference: rc=$(cat w_real/rc) files=$(tr '\n' ' ' <w_real/files)
msgc:      rc=$(cat w_ours/rc) files=$(tr '\n' ' ' <w_ours/files)"
	fi
}

both "msgmerge to stdout" MSGMERGE basic.po sample.pot
both "msgmerge -o" MSGMERGE -o out.po basic.po sample.pot
both "msgmerge --output-file" MSGMERGE --output-file=out.po basic.po sample.pot
both "msgmerge -U (backup file is the only difference)" MSGMERGE --backup=none -U basic.po sample.pot
both "msgmerge --update -q /dev/null /dev/null" MSGMERGE --update -q /dev/null /dev/null
both "msgmerge --no-fuzzy-matching" MSGMERGE -N -o out.po basic.po sample.pot
both "msgmerge --no-wrap --no-location" MSGMERGE --no-wrap --no-location -o out.po basic.po sample.pot
both "msgmerge --for-msgfmt" MSGMERGE --for-msgfmt -o out.po basic.po sample.pot
both "msgmerge one operand" MSGMERGE basic.po
both "msgmerge no operand" MSGMERGE
both "msgmerge missing DEF" MSGMERGE missing.po sample.pot
both "msgmerge missing REF" MSGMERGE basic.po missing.pot

both "xgettext -o" XGETTEXT -o x.pot hello.c
both "xgettext default output" XGETTEXT hello.c
both "xgettext -d" XGETTEXT -d dom hello.c
both "xgettext --default-domain" XGETTEXT --default-domain=dom hello.c
both "xgettext -p -d" XGETTEXT -p . -d dom hello.c
both "xgettext --keyword" XGETTEXT --keyword=_ --keyword=N_ -o x.pot hello.c
both "xgettext -k_ -kN_" XGETTEXT -k_ -kN_ -o x.pot hello.c
both "xgettext --from-code" XGETTEXT --from-code=UTF-8 -o x.pot hello.c
both "xgettext --package-name" XGETTEXT --package-name=p --package-version=1 -o x.pot hello.c
both "xgettext --msgid-bugs-address" XGETTEXT --msgid-bugs-address=a@b.c --copyright-holder=H -o x.pot hello.c
both "xgettext --add-comments" XGETTEXT --add-comments=TRANS: -o x.pot hello.c
both "xgettext -c" XGETTEXT -c -o x.pot hello.c
both "xgettext -s -n" XGETTEXT -s -n -o x.pot hello.c
both "xgettext --no-location --no-wrap" XGETTEXT --no-location --no-wrap -o x.pot hello.c
both "xgettext --sort-output" XGETTEXT --sort-output -o x.pot hello.c
both "xgettext -j (no file yet)" XGETTEXT -j -o x.pot hello.c
both "xgettext --force-po" XGETTEXT --force-po -o x.pot hello.c
both "xgettext -o -" XGETTEXT -o - hello.c
both "xgettext -D" XGETTEXT -D . -o x.pot hello.c
both "xgettext -L C" XGETTEXT -L C -o x.pot hello.c
both "xgettext --language=C" XGETTEXT --language=C -o x.pot hello.c
both "xgettext --flag" XGETTEXT --flag=_:1:c-format -o x.pot hello.c
both "xgettext --omit-header" XGETTEXT --omit-header -o x.pot hello.c
both "xgettext --msgstr-prefix" XGETTEXT -m -M -o x.pot hello.c
both "xgettext --width" XGETTEXT -w 100 -o x.pot hello.c
both "xgettext missing input" XGETTEXT -o x.pot missing.c
both "xgettext -f" XGETTEXT -f /dev/null -o x.pot

both "msginit" MSGINIT -i sample.pot -l de -o de.po --no-translator
both "msginit locale with charset" MSGINIT -i sample.pot -l de_DE.UTF-8 -o de.po --no-translator
both "msginit default output" MSGINIT -i sample.pot -l fr --no-translator
both "msginit -o -" MSGINIT -i sample.pot -l fr -o - --no-translator
both "msginit --no-wrap" MSGINIT -i sample.pot -l fr --no-wrap --no-translator
both "msginit --locale" MSGINIT --input=sample.pot --locale=fr --output-file=f.po --no-translator
both "msginit finds the pot" MSGINIT -l fr --no-translator
both "msginit missing input" MSGINIT -i missing.pot -l de --no-translator

finish
