#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Differential test: .mo output byte for byte against the reference msgfmt.
# Run only inside the build container (MSGC_DIFF=1).
. "$TESTS/lib.sh"

fresh dmo

# cmp_one DESC OPTIONS... -- FILES...
cmp_one() {
	desc=$1
	shift
	opts=
	while [ "$1" != -- ]; do
		opts="$opts $1"
		shift
	done
	shift
	rm -f real.mo ours.mo
	# shellcheck disable=SC2086
	"$REAL_MSGFMT" $opts -o real.mo "$@" >real.out 2>real.err
	rr=$?
	# shellcheck disable=SC2086
	"$MSGFMT" $opts -o ours.mo "$@" >ours.out 2>ours.err
	ro=$?
	if [ $rr -ne $ro ]; then
		fail "diff mo: $desc" "exit status: reference $rr, msgc $ro
reference: $(head -3 real.err)
msgc:      $(head -3 ours.err)"
	elif [ -e real.mo ] || [ -e ours.mo ]; then
		if cmp -s real.mo ours.mo; then
			pass "diff mo: $desc"
		else
			fail "diff mo: $desc" "$(cmp real.mo ours.mo 2>&1)"
		fi
	else
		pass "diff mo: $desc (no output, status $rr)"
	fi
}

for f in *.po; do
	cmp_one "$f" -- "$f"
	cmp_one "$f -f" -f -- "$f"
	cmp_one "$f --no-hash" --no-hash -- "$f"
	cmp_one "$f -c" -c -- "$f"
done
cmp_one "merge1.po merge2.po" -- merge1.po merge2.po
cmp_one "merge2.po merge1.po" -- merge2.po merge1.po
cmp_one "merge1.po twice" -- merge1.po merge1.po
cmp_one "two catalogs with headers" -- basic.po fuzzy_header.po
cmp_one "header-less and header catalogs" -- merge1.po basic.po
cmp_one "-D with a directory" -D . -- merge1.po
printf 'msgid ""\nmsgstr "Content-Type: text/plain; charset=UTF-8\\n"\n\nmsgid "k"\nmsgstr "v\\351"\n' >bad_utf8.po
cmp_one "invalid UTF-8 in a UTF-8 catalog" -- bad_utf8.po
rm -f real.mo ours.mo
"$REAL_MSGFMT" -o real.mo - <basic.po >/dev/null 2>&1
"$MSGFMT" -o ours.mo - <basic.po >/dev/null 2>&1
eq_file "diff mo: standard input" real.mo ours.mo
"$REAL_MSGFMT" -o - basic.po >real.mo 2>/dev/null
"$MSGFMT" -o - basic.po >ours.mo 2>/dev/null
eq_file "diff mo: -o - on standard output" real.mo ours.mo
cmp_one "--endianness=big" --endianness=big -- basic.po
cmp_one "--endianness=little" --endianness=little -- basic.po
cmp_one "-a 2" -a 2 -- basic.po
cmp_one "-a 4" -a 4 -- basic.po
cmp_one "-a 8" -a 8 -- basic.po
cmp_one "-a 16 --no-hash" -a 16 --no-hash -- basic.po
cmp_one "--no-convert" --no-convert -- latin1.po
cmp_one "-f --no-hash --endianness=big" -f --no-hash --endianness=big -- basic.po

# special entries
printf 'msgid ""\nmsgstr ""\n' >hdr_empty.po
cmp_one "empty header" -- hdr_empty.po
printf 'msgid ""\nmsgstr ""\n\nmsgid "a"\nmsgstr "b"\n' >hdr_empty2.po
cmp_one "empty header and one message" -- hdr_empty2.po
printf 'msgid "p"\nmsgid_plural "ps"\nmsgstr[0] ""\nmsgstr[1] "x"\n' >pl_first_empty.po
cmp_one "plural with empty first form" -- pl_first_empty.po
printf 'msgid "p"\nmsgid_plural "ps"\nmsgstr[0] "x"\nmsgstr[1] ""\n' >pl_second_empty.po
cmp_one "plural with empty second form" -- pl_second_empty.po
printf '#, fuzzy\nmsgid "p"\nmsgid_plural "ps"\nmsgstr[0] "x"\nmsgstr[1] "y"\n' >pl_fuzzy.po
cmp_one "fuzzy plural" -- pl_fuzzy.po
cmp_one "fuzzy plural -f" -f -- pl_fuzzy.po
printf 'msgctxt ""\nmsgid "a"\nmsgstr "b"\n' >ctxt_empty.po
cmp_one "empty context" -- ctxt_empty.po
printf 'msgctxt "c"\nmsgid ""\nmsgstr "b"\n' >ctxt_header.po
cmp_one "context on the empty msgid" -- ctxt_header.po
printf 'msgid "a"\nmsgstr "b"\n\nmsgid ""\nmsgstr "Content-Type: text/plain; charset=UTF-8\\n"\n' >hdr_late.po
cmp_one "header after other entries" -- hdr_late.po
printf 'msgid ""\nmsgstr "Content-Type: text/plain; charset=utf-8\\n"\n\nmsgid "a"\nmsgstr "b"\n' >cs_lower.po
cmp_one "lower-case utf-8 charset" -- cs_lower.po
printf 'msgid ""\nmsgstr "Content-Type: text/plain; charset=CHARSET\\n"\n\nmsgid "a"\nmsgstr "b"\n' >cs_placeholder.po
cmp_one "CHARSET placeholder" -- cs_placeholder.po
printf 'msgid ""\nmsgstr "Content-Type: text/plain; charset=ISO-8859-15\\n"\n\nmsgid "a"\nmsgstr "\\244"\n' >cs_l9.po
cmp_one "ISO-8859-15 (euro sign)" -- cs_l9.po
printf 'msgid ""\nmsgstr "Content-Type: text/plain; charset=EUC-JP\\n"\n\nmsgid "a"\nmsgstr "\\244\\242"\n' >cs_eucjp.po
cmp_one "EUC-JP" -- cs_eucjp.po
printf 'msgid ""\nmsgstr "Content-Type: text/plain; charset=KOI8-R\\n"\n\nmsgid "a"\nmsgstr "\\301\\302"\n' >cs_koi8.po
cmp_one "KOI8-R" -- cs_koi8.po
printf 'msgid ""\nmsgstr "Content-Type: text/plain; charset=NOSUCHSET\\n"\n\nmsgid "a"\nmsgstr "b"\n' >cs_unknown.po
cmp_one "unknown charset" -- cs_unknown.po
printf 'msgid ""\nmsgstr "Content-Type: text/plain\\n"\n\nmsgid "a"\nmsgstr "b"\n' >cs_none.po
cmp_one "header without charset" -- cs_none.po
printf 'msgid ""\nmsgstr "Project: x\\n"\n"Content-Type: text/plain; charset=ISO-8859-1\\n"\n"X-Other: y\\n"\n\nmsgid "a"\nmsgstr "\\351"\n' >cs_mid.po
cmp_one "charset in the middle of the header" -- cs_mid.po
printf 'msgid ""\nmsgstr ""\n"Content-Type: text/plain; charset=ISO-8859-1\\n"\n\nmsgctxt "c\\351"\nmsgid "\\351"\nmsgid_plural "\\351s"\nmsgstr[0] "\\351"\nmsgstr[1] "\\351\\351"\n' >cs_ctx.po
cmp_one "Latin-1 context and plural" -- cs_ctx.po
printf 'msgid "a"\nmsgstr "b"\n\nmsgid "a"\nmsgid_plural "as"\nmsgstr[0] "c"\nmsgstr[1] "d"\n' >dup_plural.po
cmp_one "singular and plural with the same id" -- dup_plural.po
printf 'msgid "a"\nmsgstr "b"\n\nmsgctxt "x"\nmsgid "a"\nmsgstr "c"\n\nmsgctxt "y"\nmsgid "a"\nmsgstr "d"\n' >ctxs.po
cmp_one "same id in three contexts" -- ctxs.po

# generated catalogs: hash table sizes and collision layout
n=1
while [ $n -le 40 ]; do
	awk -v n=$n -v seed=$n -f "$TESTS/gen_po.awk" >"gen$n.po"
	cmp_one "generated, $n entries" -- "gen$n.po"
	n=$((n + 1))
done
for n in 50 64 100 257 500 1000 3000 10000; do
	awk -v n=$n -v seed=$((n + 7)) -f "$TESTS/gen_po.awk" >"gen$n.po"
	cmp_one "generated, $n entries" -- "gen$n.po"
	cmp_one "generated, $n entries, -f --endianness=big -a 4" -f --endianness=big -a 4 -- "gen$n.po"
done

finish
