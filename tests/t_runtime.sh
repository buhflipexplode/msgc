#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Looks up messages in msgfmt output with the C library's libintl.
. "$TESTS/lib.sh"

mkdir -p "$T/rt"
cd "$T/rt" || exit 1
if ! "$CC" -std=c99 -Wall -Wextra -pedantic -Werror -DENABLE_NLS=1 \
    -I"$TESTS/../include" -o runtime "$TESTS/runtime.c" 2>cc.err; then
	fail "runtime: compile the test program" "$(head -20 cc.err)"
	finish
	exit
fi
pass "runtime: test program compiles"

# a catalog with many entries, to exercise the hash table
awk 'BEGIN {
	print "msgid \"\"\nmsgstr \"\"\n\"Content-Type: text/plain; charset=UTF-8\\n\"\n"
	for (i = 1; i <= 700; i++) {
		printf "msgid \"key%d\"\nmsgstr \"val%d\"\n\n", i, i
		printf "msgctxt \"ctx%d\"\nmsgid \"key%d\"\nmsgstr \"cval%d_%d\"\n\n", i % 7, i, i % 7, i
	}
}' >bulk.po

# run NAME MSGFMT-OPTIONS...: compile both catalogs and run the program
run() {
	name=$1
	shift
	d=$T/rt/$name/xx/LC_MESSAGES
	mkdir -p "$d"
	"$MSGFMT" "$@" -o "$d/rt.mo" "$TESTS/data/runtime.po" 2>/dev/null
	"$MSGFMT" "$@" -o "$d/rt2.mo" "$TESTS/data/runtime2.po" 2>/dev/null
	LANGUAGE=xx LC_ALL=$LOC ./runtime "$T/rt/$name" >"$name.out" 2>"$name.err"
	return $?
}

# glibc and musl ignore LANGUAGE when the locale is "C", so pick a real one
LOC=
for l in en_US.UTF-8 en_US.utf8 de_DE.UTF-8 de_DE.utf8 C.UTF-8 C.utf8; do
	LOC=$l
	run default
	rc=$?
	[ $rc -eq 77 ] && continue
	[ "$(sed -n 1p default.out)" = "hello: witaj" ] && break
done
if [ $rc -eq 77 ]; then
	printf '# %s: skipped (no usable locale)\n' "$TESTNAME"
	finish
	exit
fi
printf '# runtime locale: %s\n' "$LOC"
eq_file "runtime: lookups, contexts and plurals" "$(expected runtime.out)" default.out
run nohash --no-hash
eq_file "runtime: catalog without hash table" "$(expected runtime.out)" nohash.out
run big --endianness=big
eq_file "runtime: big-endian catalog" "$(expected runtime.out)" big.out
run little --endianness=little
eq_file "runtime: little-endian catalog" "$(expected runtime.out)" little.out
run aligned -a 8
eq_file "runtime: aligned strings" "$(expected runtime.out)" aligned.out
run noconv --no-convert
eq_file "runtime: --no-convert on a UTF-8 catalog" "$(expected runtime.out)" noconv.out

for opts in "" "--no-hash" "--endianness=big" "-a 4"; do
	d=$T/rt/b/xx/LC_MESSAGES
	mkdir -p "$d"
	# shellcheck disable=SC2086
	"$MSGFMT" $opts -o "$d/rt.mo" bulk.po
	LANGUAGE=xx LC_ALL=$LOC ./runtime "$T/rt/b" bulk 700 >bulk.out 2>&1
	eq_text "runtime: 1400 lookups ${opts:+($opts)}" "bulk 700: ok" "$(cat bulk.out)"
done

# a Latin-1 catalog is converted to UTF-8 by msgfmt and read back as such
d=$T/rt/l1/xx/LC_MESSAGES
mkdir -p "$d"
"$MSGFMT" -o "$d/rt.mo" "$TESTS/data/latin1.po" 2>/dev/null
cat >l1.c <<'C'
#include <locale.h>
#include <stdio.h>
#include "gettext.h"
int main(int argc, char **argv)
{
	(void)argc;
	setlocale(LC_ALL, "");
	bindtextdomain("rt", argv[1]);
	bind_textdomain_codeset("rt", "UTF-8");
	textdomain("rt");
	printf("%s\n", gettext("caf\303\251"));
	printf("%s\n", ngettext("file", "files", 2));
	return 0;
}
C
"$CC" -std=c99 -DENABLE_NLS=1 -I"$TESTS/../include" -o l1prog l1.c &&
    LANGUAGE=xx LC_ALL=$LOC ./l1prog "$T/rt/l1" >l1.out 2>&1
printf 'caf\303\251 \303\244\npliki \303\266\n' >l1.exp
# the msgid is the UTF-8 form of the Latin-1 text
sed -i 's/^/ /;s/^ //' l1.exp
eq_file "runtime: Latin-1 source catalog" l1.exp l1.out

finish
