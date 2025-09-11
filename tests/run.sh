#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# Test driver.  Usage: sh tests/run.sh [TEST-FILE...]
#
#   MSGC_BUILD   directory with the built programs (default: parent of this
#                directory)
#   MSGC_CC      C compiler for the header and runtime tests (default: cc)
#   MSGC_DIFF=1  also run the differential tests against the reference
#                tools found in PATH.  Run these only inside the build
#                container.

TESTS=$(cd "$(dirname "$0")" && pwd)
BUILD=${MSGC_BUILD:-$(dirname "$TESTS")}
CC=${MSGC_CC:-cc}
export TESTS BUILD CC

for p in msgfmt msgmerge xgettext msginit msgcat msgunfmt gettext ngettext; do
	if [ ! -x "$BUILD/$p" ]; then
		echo "run.sh: build the programs first (make)" >&2
		exit 2
	fi
done

T=$(mktemp -d "${TMPDIR:-/tmp}/msgc-test.XXXXXX") || exit 2
trap 'rm -rf "$T"' EXIT HUP INT TERM
export T

mkdir "$T/bin"
for p in msgfmt msgmerge xgettext msginit msgcat msgunfmt gettext ngettext; do
	cp "$BUILD/$p" "$T/bin/$p"
done
BIN=$T/bin
MSGFMT=$BIN/msgfmt
MSGMERGE=$BIN/msgmerge
XGETTEXT=$BIN/xgettext
MSGINIT=$BIN/msginit
MSGCAT=$BIN/msgcat
MSGUNFMT=$BIN/msgunfmt
GETTEXT=$BIN/gettext
NGETTEXT=$BIN/ngettext
export BIN MSGFMT MSGMERGE XGETTEXT MSGINIT MSGCAT MSGUNFMT GETTEXT NGETTEXT

if [ "${MSGC_DIFF:-0}" = 1 ]; then
	REAL_MSGFMT=$(command -v msgfmt)
	REAL_MSGMERGE=$(command -v msgmerge)
	REAL_XGETTEXT=$(command -v xgettext)
	REAL_MSGINIT=$(command -v msginit)
	REAL_GETTEXT=$(command -v gettext)
	REAL_NGETTEXT=$(command -v ngettext)
	if [ -z "$REAL_MSGFMT" ] || [ -z "$REAL_MSGMERGE" ] ||
	    [ -z "$REAL_XGETTEXT" ] || [ -z "$REAL_MSGINIT" ] ||
	    [ -z "$REAL_GETTEXT" ] || [ -z "$REAL_NGETTEXT" ]; then
		echo "run.sh: MSGC_DIFF=1 needs the reference tools in PATH" >&2
		exit 2
	fi
	export REAL_MSGFMT REAL_MSGMERGE REAL_XGETTEXT REAL_MSGINIT
	export REAL_GETTEXT REAL_NGETTEXT
fi

if [ $# -eq 0 ]; then
	set -- "$TESTS"/t_*.sh
fi

failed=0
for t in "$@"; do
	name=$(basename "$t" .sh)
	case $name in
	t_diff_*)
		if [ "${MSGC_DIFF:-0}" != 1 ]; then
			printf '# %s: skipped (set MSGC_DIFF=1 in the container)\n' "$name"
			continue
		fi
		;;
	esac
	TESTNAME=$name sh "$t" || failed=$((failed + 1))
done

if [ "$failed" -ne 0 ]; then
	printf 'FAIL: %d test file(s) failed\n' "$failed"
	exit 1
fi
echo "PASS: all test files passed"
