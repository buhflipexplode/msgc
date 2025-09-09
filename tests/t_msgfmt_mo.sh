#!/bin/sh
# SPDX-License-Identifier: 0BSD
# The .mo layout: header, tables, sorting, hash table, byte order.
. "$TESTS/lib.sh"

fresh mo
"$MSGFMT" -o basic.mo basic.po 2>/dev/null

# word N of the file as a decimal number (little-endian files)
word() {
	od -An -v -tu4 -j $((4 * $2)) -N 4 "$1" | tr -d ' '
}

eq_text "mo: magic number" "2500072158" "$(word basic.mo 0)"
eq_text "mo: revision" "0" "$(word basic.mo 1)"
n=$(word basic.mo 2)
eq_text "mo: string count (9 messages and the header)" "10" "$n"
eq_text "mo: original table at 28" "28" "$(word basic.mo 3)"
eq_text "mo: translation table follows" "$((28 + 8 * n))" "$(word basic.mo 4)"
eq_text "mo: hash size is the next prime >= 4N/3" "13" "$(word basic.mo 5)"
eq_text "mo: hash table follows the tables" "$((28 + 16 * n))" "$(word basic.mo 6)"
size=$(wc -c <basic.mo | tr -d ' ')
[ "$size" -gt $((28 + 16 * n + 4 * 13)) ] && pass "mo: strings follow the hash table" ||
    fail "mo: strings follow the hash table"

# expected bytes of a small catalog (verified against the reference tool)
cat >small.po <<'PO'
msgid ""
msgstr ""
"Content-Type: text/plain; charset=UTF-8\n"

msgctxt "menu"
msgid "Open"
msgstr "Otworz"

msgid "b"
msgstr "B"

msgid "a"
msgstr "A"

msgid "file"
msgid_plural "files"
msgstr[0] "plik"
msgstr[1] "pliki"
PO
"$MSGFMT" -o small.mo small.po
hexdump small.mo | sed 's/^ //; s/ $//' >small.hex
grep -v '^#' "$TESTS/expected/small.hex" | tr -s ' \n' ' ' | sed 's/^ //; s/ $//' >exp.hex
eq_text "mo: byte-exact small catalog" "$(cat exp.hex)" "$(cat small.hex)"

# options
"$MSGFMT" --no-hash -o nohash.mo small.po
eq_text "mo: --no-hash gives hash size 0" "0" "$(word nohash.mo 5)"
eq_text "mo: --no-hash puts the strings right after the tables" \
    "$((28 + 16 * 5))" "$(word nohash.mo 6)"
"$MSGFMT" --endianness=big -o big.mo small.po
"$MSGFMT" --endianness=little -o little.mo small.po
eq_text "mo: big-endian magic bytes" "95 04 12 de" \
    "$(od -An -tx1 -N 4 big.mo | sed 's/^ //')"
eq_text "mo: little-endian magic bytes" "de 12 04 95" \
    "$(od -An -tx1 -N 4 little.mo | sed 's/^ //')"
"$MSGUNFMT" big.mo >big.out
"$MSGUNFMT" little.mo >little.out
eq_file "mo: both byte orders read back the same" little.out big.out
"$MSGFMT" -a 8 -o al.mo small.po
"$MSGUNFMT" al.mo >al.out
eq_file "mo: aligned strings read back the same" little.out al.out
for s in 1 2 3 4 5 6 7 8 9 10 11 12 13 20 50 100; do
	awk -v n="$s" 'BEGIN { print "msgid \"\"\nmsgstr \"\"\n\"Content-Type: text/plain; charset=UTF-8\\n\"\n"
		for (i = 1; i < n; i++) printf "msgid \"m%d\"\nmsgstr \"t%d\"\n\n", i, i }' >n.po
	"$MSGFMT" -o n.mo n.po
	case $s in
	1|2) e=3 ;; 3|4) e=5 ;; 5) e=7 ;; 6|7|8) e=11 ;; 9|10) e=13 ;;
	11|12|13) e=17 ;; 20) e=29 ;; 50) e=67 ;; 100) e=137 ;;
	esac
	eq_text "mo: hash size for $s strings" "$e" "$(word n.mo 5)"
done

# the originals are sorted bytewise
printf 'msgid "b"\nmsgstr "1"\n\nmsgid "a"\nmsgstr "2"\n\nmsgid "A"\nmsgstr "3"\n\nmsgid "\\303\\251"\nmsgstr "4"\n\nmsgid "a b"\nmsgstr "5"\n\nmsgid ""\nmsgstr "Content-Type: text/plain; charset=UTF-8\\n"\n' >sort.po
"$MSGFMT" -o sort.mo sort.po
"$MSGUNFMT" sort.mo | grep '^msgid' | tr '\n' ' ' >sort.out
eq_text "mo: originals are sorted" 'msgid "" msgid "A" msgid "a" msgid "a b" msgid "b" msgid "é" ' "$(cat sort.out)"

finish
