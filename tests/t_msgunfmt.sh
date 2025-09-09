#!/bin/sh
# SPDX-License-Identifier: 0BSD
# msgunfmt and msgcat: round trips and simple merging.
. "$TESTS/lib.sh"

fresh unfmt
"$MSGFMT" -o basic.mo basic.po 2>/dev/null
"$MSGUNFMT" basic.mo >rt.po
"$MSGFMT" -o rt.mo rt.po 2>/dev/null
eq_file "msgunfmt: compile, decompile, compile again is stable" basic.mo rt.mo
"$MSGUNFMT" -o rt2.po basic.mo
eq_file "msgunfmt: -o FILE" rt.po rt2.po
"$MSGFMT" --endianness=big -o be.mo basic.po 2>/dev/null
"$MSGUNFMT" be.mo >be.po
eq_file "msgunfmt: big-endian input" rt.po be.po
"$MSGFMT" --no-hash -o nh.mo basic.po 2>/dev/null
"$MSGUNFMT" nh.mo >nh.po
eq_file "msgunfmt: input without hash table" rt.po nh.po
"$MSGUNFMT" <basic.mo >stdin.po 2>/dev/null
eq_file "msgunfmt: standard input" rt.po stdin.po
printf 'not a catalog at all, just text that is long enough\n' >bad.mo
rc_is "msgunfmt: rejects a file that is not a catalog" 1 "$MSGUNFMT" bad.mo
rc_is "msgunfmt: missing file" 1 "$MSGUNFMT" missing.mo

# msgcat
"$MSGCAT" merge1.po merge2.po >cat.po
"$MSGFMT" -o cat.mo cat.po && "$MSGUNFMT" cat.mo | grep -c '^msgid' >cnt
eq_text "msgcat: concatenates" "4" "$(cat cnt)"
"$MSGCAT" -o cat2.po merge1.po merge2.po
eq_file "msgcat: -o FILE" cat.po cat2.po
"$MSGCAT" merge1.po merge1.po >cat3.po
eq_text "msgcat: first definition wins" "2" "$(grep -c '^msgid' cat3.po)"
"$MSGCAT" --use-first --no-wrap merge1.po >cat4.po
rc_is "msgcat: accepted options" 0 "$MSGCAT" --use-first --no-wrap merge1.po
rc_is "msgcat: syntax error in input" 1 "$MSGCAT" bad.mo
rc_is "msgcat: missing file" 1 "$MSGCAT" missing.po

finish
