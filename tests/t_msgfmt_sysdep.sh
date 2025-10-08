#!/bin/sh
# SPDX-License-Identifier: 0BSD
# System-dependent strings (<PRIxNN> macros), the POT-Creation-Date header
# line and charsets whose second bytes can be 0x5C.
. "$TESTS/lib.sh"

fresh sd

# u32 FILE OFFSET: the 32-bit little-endian word at OFFSET
u32() {
	od -An -tu4 -j "$2" -N4 "$1" | tr -d ' '
}

# --- catalogs are byte for byte what the reference makes
"$MSGFMT" -o sd.mo sysdep.po 2>/dev/null
eq_file "sysdep: catalog bytes" "$TESTS/expected/sysdep.mo" sd.mo
"$MSGFMT" --no-redundancy -o sdnr.mo sysdep.po 2>/dev/null
eq_file "sysdep: --no-redundancy catalog bytes" "$TESTS/expected/sysdep-nr.mo" sdnr.mo
"$MSGFMT" -o sdi.mo sysdep_i.po 2>/dev/null
eq_file "sysdep: catalog with the I flag" "$TESTS/expected/sysdep_i.mo" sdi.mo

# --- the header of the new format revision (little-endian host assumed
# for the word checks, so ask for the byte order)
"$MSGFMT" --endianness=little -o sd_le.mo sysdep.po 2>/dev/null
eq_text "sysdep: revision 1" "1" "$(u32 sd_le.mo 4)"
eq_text "sysdep: tables start after a 48 byte header" "48" "$(u32 sd_le.mo 12)"
eq_text "sysdep: number of segments" "15" "$(u32 sd_le.mo 28)"
eq_text "sysdep: number of system-dependent strings" "13" "$(u32 sd_le.mo 36)"
"$MSGFMT" --endianness=little -o sdi_le.mo sysdep_i.po 2>/dev/null
eq_text "sysdep: the I flag raises the revision" "65537" "$(u32 sdi_le.mo 4)"
"$MSGFMT" --endianness=little -o plain_le.mo basic.po 2>/dev/null
eq_text "sysdep: no macros, revision 0" "0" "$(u32 plain_le.mo 4)"
eq_text "sysdep: no macros, 28 byte header" "28" "$(u32 plain_le.mo 12)"
"$MSGFMT" --endianness=little --no-hash -o nh_le.mo sysdep.po 2>/dev/null
eq_text "sysdep: --no-hash does not remove the hash table" \
    "$(u32 sd_le.mo 20)" "$(u32 nh_le.mo 20)"
"$MSGFMT" --endianness=big -o sd_be.mo sysdep.po 2>/dev/null
"$MSGFMT" -a 16 -o sd_a16.mo sysdep.po 2>/dev/null
rc_is "sysdep: -a 16" 0 test -s sd_a16.mo

# --- which message ids come out
"$MSGUNFMT" sd.mo >sd.out
has_text "sysdep: expanded form for 64-bit long" 'msgid "count=%ld"' sd.out
has_text "sysdep: expanded form for long long" 'msgid "count=%lld"' sd.out
has_text "sysdep: 32-bit macros are not doubled" 'msgid "u32=%u and max=%lu"' sd.out
# shellcheck disable=SC2016 # the $ signs are PO text
has_text "sysdep: positional arguments" 'msgid "args %1$s %2$-8.3lu"' sd.out
has_text "sysdep: context" 'msgid "with context %o"' sd.out
has_text "sysdep: plural id keeps the macro" 'msgid_plural "%<PRId64> files"' sd.out
lacks_text "sysdep: no-c-format entry stays literal" 'msgid "no-c-format %ld"' sd.out
lacks_text "sysdep: entry without the flag stays literal" 'msgid "no flag %ld"' sd.out
lacks_text "sysdep: fuzzy entry is left out" 'fuzzy' sd.out
lacks_text "sysdep: invalid id is not expanded" 'msgid "invalid %q %ld"' sd.out
lacks_text "sysdep: modifier before a macro is not expanded" 'msgid "%lld"' sd.out
has_text "sysdep: unknown macro stays" '%<PRIfoo>' sd.out
has_text "sysdep: explicit entry wins over an expansion" 'msgstr "explicit long %ld"' sd.out
lacks_text "sysdep: expansion does not replace it" 'macro long %ld' sd.out
"$MSGUNFMT" sdnr.mo >sdnr.out
lacks_text "sysdep: --no-redundancy leaves expansions out" 'msgid "count=%ld"' sdnr.out
has_text "sysdep: --no-redundancy keeps explicit entries" 'msgid "long %ld"' sdnr.out

# --- checks: a macro is an argument type of its own
mkpo m1.po "nplurals=2; plural=n != 1;" 'x %<PRId64>' '' 'X %<PRId64>'
rc_is "sysdep: -c, same macro" 0 "$MSGFMT" -c -o m1.mo m1.po
mkpo m2.po "nplurals=2; plural=n != 1;" 'x %<PRId64>' '' 'X %<PRIdMAX>'
rc_is "sysdep: -c, different macro" 1 "$MSGFMT" -c -o m2.mo m2.po
mkpo m3.po "nplurals=2; plural=n != 1;" 'x %<PRId64>' '' 'X %ld'
rc_is "sysdep: -c, macro against long" 1 "$MSGFMT" -c -o m3.mo m3.po
mkpo m4.po "nplurals=2; plural=n != 1;" 'x %<PRIfoo>' '' 'X %<PRIfoo>'
rc_is "sysdep: -c, unknown macro is not a format" 0 "$MSGFMT" -c -o m4.mo m4.po

# --- runtime lookups through the C library
if "$CC" -std=c99 -Wall -Wextra -pedantic -Werror -DENABLE_NLS=1 \
    -I"$TESTS/../include" -o rts "$TESTS/runtime_sysdep.c" 2>cc.err; then
	pass "sysdep runtime: test program compiles"
	LOC=
	for l in en_US.UTF-8 en_US.utf8 de_DE.UTF-8 de_DE.utf8 C.UTF-8 C.utf8; do
		LOC=$l
		mkdir -p rt/xx/LC_MESSAGES
		"$MSGFMT" -o rt/xx/LC_MESSAGES/sd.mo sysdep.po 2>/dev/null
		LANGUAGE=xx LC_ALL=$l ./rts "$T/sd/rt" full >rts.out 2>&1
		rc=$?
		[ "$rc" -ne 77 ] && [ "$(sed -n 2p rts.out)" = "ilosc=42" ] && break
		LOC=
	done
	if [ -z "$LOC" ]; then
		printf '# %s: runtime skipped (no usable locale)\n' "$TESTNAME"
	else
		reader=$(sed -n 1p rts.out)
		sed 1d rts.out >rts.body
		eq_file "sysdep runtime: macros in ids find their translation" \
		    "$(expected runtime_sysdep_full.out)" rts.body
		"$MSGFMT" --no-hash -o rt/xx/LC_MESSAGES/sd.mo sysdep.po 2>/dev/null
		LANGUAGE=xx LC_ALL=$LOC ./rts "$T/sd/rt" full 2>&1 | sed 1d >rts2.body
		eq_file "sysdep runtime: --no-hash" "$(expected runtime_sysdep_full.out)" rts2.body
		"$MSGFMT" --endianness=big -o rt/xx/LC_MESSAGES/sd.mo sysdep.po 2>/dev/null
		LANGUAGE=xx LC_ALL=$LOC ./rts "$T/sd/rt" full 2>&1 | sed 1d >rts3.body
		eq_file "sysdep runtime: big-endian" "$(expected runtime_sysdep_full.out)" rts3.body
		"$MSGFMT" -a 8 -o rt/xx/LC_MESSAGES/sd.mo sysdep.po 2>/dev/null
		LANGUAGE=xx LC_ALL=$LOC ./rts "$T/sd/rt" full 2>&1 | sed 1d >rts4.body
		eq_file "sysdep runtime: aligned" "$(expected runtime_sysdep_full.out)" rts4.body
		if [ "$reader" = "reader: glibc" ]; then
			"$MSGFMT" --no-redundancy -o rt/xx/LC_MESSAGES/sd.mo sysdep.po 2>/dev/null
			LANGUAGE=xx LC_ALL=$LOC ./rts "$T/sd/rt" 2>&1 | sed 1d >rts5.body
			eq_file "sysdep runtime: only system-dependent strings" \
			    "$(expected runtime_sysdep.out)" rts5.body
		fi
	fi
else
	fail "sysdep runtime: compile the test program" "$(head -20 cc.err)"
fi

# --- the POT-Creation-Date line is not kept
# pot FILE HEADER-LINES...: a catalog whose header has the given lines
pot() {
	f=$1
	shift
	{
		printf 'msgid ""\nmsgstr ""\n'
		for l in "$@"; do
			printf '"%s\\n"\n' "$l"
		done
		printf '\nmsgid "a"\nmsgstr "b"\n'
	} >"$f.po"
}
CT='Content-Type: text/plain; charset=UTF-8'
pot p1 "$CT" 'POT-Creation-Date: 2020-01-01 00:00+0000' 'X-Foo: bar'
"$MSGFMT" -o p1.mo p1.po && "$MSGUNFMT" p1.mo >p1.out
lacks_text "pot-date: middle line is dropped" "POT-Creation-Date" p1.out
has_text "pot-date: the next line stays" "X-Foo: bar" p1.out
pot p2 'POT-Creation-Date: 2020' "$CT"
"$MSGFMT" -o p2.mo p2.po && "$MSGUNFMT" p2.mo >p2.out
lacks_text "pot-date: first line is dropped" "POT-Creation-Date" p2.out
pot p3 "$CT" 'POT-Creation-Date: 2020' 'POT-Creation-Date: 2021'
"$MSGFMT" -o p3.mo p3.po && "$MSGUNFMT" p3.mo >p3.out
lacks_text "pot-date: only the first line is dropped (2020)" "2020" p3.out
has_text "pot-date: a second line stays" "POT-Creation-Date: 2021" p3.out
for variant in 'pot-creation-date: 2020' ' POT-Creation-Date: 2020' \
    'POT-Creation-Date : 2020' 'X-POT-Creation-Date: 2020'; do
	pot p4 "$CT" "$variant"
	"$MSGFMT" -o p4.mo p4.po && "$MSGUNFMT" p4.mo >p4.out
	has_text "pot-date: '$variant' is kept" "$variant" p4.out
done
pot p5 "$CT" 'POT-Creation-Date:2020'
"$MSGFMT" -o p5.mo p5.po && "$MSGUNFMT" p5.mo >p5.out
lacks_text "pot-date: no space after the colon" "POT-Creation-Date" p5.out
pot p6 'POT-Creation-Date: 2020'
"$MSGFMT" -o p6.mo p6.po 2>/dev/null && "$MSGUNFMT" p6.mo >p6.out
has_text "pot-date: header that becomes empty is still written" 'msgid ""' p6.out
printf 'msgid ""\nmsgstr ""\n"%s\\n"\n"POT-Creation-Date: x charset=ISO-8859-1\\n"\n\nmsgid "a"\nmsgstr "\303\251"\n' \
    "$CT" >p7.po
"$MSGFMT" -o p7.mo p7.po && "$MSGUNFMT" p7.mo >p7.out
has_text "pot-date: charset is read before the line goes" "$(printf '\303\251')" p7.out
printf 'msgid ""\nmsgstr ""\n"POT-Creation-Date: x charset=ISO-8859-1\\n"\n"%s\\n"\n\nmsgid "a"\nmsgstr "\303\251"\n' \
    "$CT" >p8.po
"$MSGFMT" -o p8.mo p8.po && "$MSGUNFMT" p8.mo >p8.out
has_text "pot-date: first charset= decides, even inside the dropped line" \
    "$(printf '\303\203\302\251')" p8.out
"$MSGFMT" --no-convert -o p9.mo p8.po && "$MSGUNFMT" p9.mo >p9.out
lacks_text "pot-date: --no-convert drops it too" "POT-Creation-Date" p9.out
printf '#, fuzzy\nmsgid ""\nmsgstr ""\n"POT-Creation-Date: 2020\\n"\n"%s\\n"\n\nmsgid "a"\nmsgstr "b"\n' "$CT" >p10.po
"$MSGFMT" -o p10.mo p10.po && "$MSGUNFMT" p10.mo >p10.out
lacks_text "pot-date: fuzzy header" "POT-Creation-Date" p10.out

# --- charsets with 0x5C as second byte
for cs in big5 big5hkscs gbk gb18030 sjis cp932 johab; do
	f=mb_$cs.po
	_csname=$(printf '%s' "$cs" | tr '[:lower:]' '[:upper:]')
	[ "$_csname" = "SJIS" ] && _csname=SHIFT_JIS
	[ "$_csname" = "BIG5HKSCS" ] && _csname=BIG5-HKSCS
	_probe=A
	[ "$_csname" = "CP932" ] && _probe='\207\100'
	printf '#include <iconv.h>\nint main(void){iconv_t d=iconv_open("UTF-8","%s");if(d==(iconv_t)-1)return 1;char in[]="%s",out[16],*ip=in,*op=out;size_t il=sizeof(in)-1,ol=sizeof(out);if(iconv(d,&ip,&il,&op,&ol)==(size_t)-1){iconv_close(d);return 1;}iconv_close(d);return 0;}\n' "$_csname" "$_probe" >cs_chk.c
	if "$CC" -std=c99 cs_chk.c -o cs_chk 2>/dev/null && ! ./cs_chk; then
		printf '# mbcs: %s skipped (charset unsupported by C library iconv)\n' "$cs"
		continue
	fi
	rc_is "mbcs: $f compiles" 0 "$MSGFMT" -c -o "$cs.mo" "$f"
	"$MSGUNFMT" "$cs.mo" >"$cs.out" 2>/dev/null
	eq_file "mbcs: $f read back" "$(expected mb_$cs.out)" "$cs.out"
done
rc_is "mbcs: --no-convert" 0 "$MSGFMT" --no-convert -o nc.mo mb_big5.po
# a character whose second byte is a backslash, a quote, at the end
printf 'msgid ""\nmsgstr ""\n"Content-Type: text/plain; charset=BIG5\\n"\n\nmsgid "a"\nmsgstr "\245\134"\n' >r3.po
rc_is "mbcs: Big5 character ending in 0x5C" 0 "$MSGFMT" -o r3.mo r3.po
printf 'msgid ""\nmsgstr ""\n"Content-Type: text/plain; charset=BIG5\\n"\n\nmsgid "a"\nmsgstr "b"\n\n#~ msgid "old"\n#~ msgstr "\245\134"\n' >r3b.po
rc_is "mbcs: Big5 character ending in 0x5C in an obsolete entry" 0 "$MSGFMT" -o r3b.mo r3b.po
sed 's/charset=BIG5/charset=SJIS/' r3.po >r3s.po
rc_is "mbcs: SJIS is not in the list, the backslash escapes" 1 "$MSGFMT" -o r3s.mo r3s.po
printf 'msgid ""\nmsgstr ""\n"Content-Type: text/plain; charset=BIG5\\n"\n\nmsgid "a"\nmsgstr "x\201y"\n' >bad1.po
rc_is "mbcs: byte that cannot start a character" 1 "$MSGFMT" -o bad1.mo bad1.po
printf 'msgid ""\nmsgstr ""\n"Content-Type: text/plain; charset=GBK\\n"\n\nmsgid "a"\nmsgstr "x\244"\n' >bad2.po
rc_is "mbcs: lead byte at the end of a string" 1 "$MSGFMT" -o bad2.mo bad2.po
"$MSGFMT" -o bad2.mo bad2.po 2>bad2.err
has_text "mbcs: error text" "invalid multibyte sequence" bad2.err
has_text "mbcs: error position" "bad2.po:6:10:" bad2.err

finish
