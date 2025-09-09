#!/bin/sh
# SPDX-License-Identifier: 0BSD
# gettext.h compiles and behaves the same with translation on and off.
. "$TESTS/lib.sh"

INC=$TESTS/../include
mkdir -p "$T/hdr"
cd "$T/hdr" || exit 1
WARN="-std=c99 -Wall -Wextra -pedantic -Werror"

for v in "-DENABLE_NLS=0" "-DENABLE_NLS=1" "" "-DENABLE_NLS"; do
	name=$(printf '%s' "${v:-undefined}" | tr -c 'A-Za-z0-9\n' '_')
	# shellcheck disable=SC2086
	if "$CC" $WARN -I"$INC" $v -o "h_$name" "$TESTS/hdr_test.c" 2>"cc_$name.err"; then
		pass "gettext.h: compiles without warnings ($v${v:+ }c99 pedantic)"
	else
		fail "gettext.h: compiles ($v)" "$(head -20 "cc_$name.err")"
		continue
	fi
	./"h_$name" >"out_$name" 2>&1
	case $v in
	"-DENABLE_NLS=1") nls=1 ;;
	*) nls=0 ;;
	esac
	if [ "$nls" = 1 ]; then
		LC_ALL=C ./"h_$name" >"out_$name" 2>&1
	fi
	eq_file "gettext.h: output with ${v:-ENABLE_NLS undefined}" \
	    "$(expected gettext_h.out)" "out_$name"
done

# C++ users include the header too; skip quietly when there is no compiler.
if command -v c++ >/dev/null 2>&1; then
	cat >cxx.cc <<'CXX'
#include "gettext.h"
int main() { return gettext("a")[0] == 'a' ? 0 : 1; }
CXX
	if c++ -I"$INC" -DENABLE_NLS=0 -o cxx cxx.cc 2>cxx.err && ./cxx; then
		pass "gettext.h: compiles as C++"
	else
		fail "gettext.h: compiles as C++" "$(head -10 cxx.err)"
	fi
fi

# the header is plain data: it does not include anything of msgc
if grep -q 'msgc' "$INC/gettext.h" && ! grep -q '^#include "' "$INC/gettext.h"; then
	pass "gettext.h: needs no other file"
else
	fail "gettext.h: needs no other file"
fi

finish
