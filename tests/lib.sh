#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# Shared helpers for the msgc test scripts.  Sourced, never run.
#
# Environment (set by run.sh):
#   TESTS       absolute path of the tests directory
#   BUILD       directory holding the built programs
#   T           scratch directory for this run
#   BIN         directory with copies of the programs under test
#   MSGFMT, MSGMERGE, XGETTEXT, MSGINIT, MSGCAT, MSGUNFMT, GETTEXT, NGETTEXT
#               their paths
#   CC          C compiler for the header and runtime tests
#   REAL_*      reference tools; set only when MSGC_DIFF=1

NPASS=0
NFAIL=0

pass() {
	NPASS=$((NPASS + 1))
	printf 'ok - %s\n' "$1"
}

fail() {
	NFAIL=$((NFAIL + 1))
	printf 'not ok - %s\n' "$1"
	if [ -n "${2:-}" ]; then
		printf '%s\n' "$2" | sed 's/^/    /'
	fi
}

finish() {
	printf '# %s: %d passed, %d failed\n' "$TESTNAME" "$NPASS" "$NFAIL"
	[ "$NFAIL" -eq 0 ]
}

# fresh DIR: empty scratch directory populated with the fixtures; cd into it.
fresh() {
	rm -rf "$T/$1"
	mkdir -p "$T/$1"
	cp -R "$TESTS/data/." "$T/$1/"
	cd "$T/$1" || exit 1
}

# eq_text DESC EXPECTED ACTUAL
eq_text() {
	if [ "$2" = "$3" ]; then
		pass "$1"
	else
		fail "$1" "expected: $2
actual:   $3"
	fi
}

# eq_file DESC EXPECTED-FILE ACTUAL-FILE
eq_file() {
	if cmp -s "$2" "$3"; then
		pass "$1"
	else
		fail "$1" "$(diff "$2" "$3" | head -20)"
	fi
}

# has_text DESC NEEDLE FILE: FILE contains the fixed string NEEDLE.
has_text() {
	if grep -F -- "$2" "$3" >/dev/null 2>&1; then
		pass "$1"
	else
		fail "$1" "missing '$2' in: $(head -c 400 "$3")"
	fi
}

# lacks_text DESC NEEDLE FILE
lacks_text() {
	if grep -F -- "$2" "$3" >/dev/null 2>&1; then
		fail "$1" "unexpected '$2' in: $(head -c 400 "$3")"
	else
		pass "$1"
	fi
}

# rc_is DESC EXPECTED-RC COMMAND...: run COMMAND (output discarded).
rc_is() {
	_d=$1
	_e=$2
	shift 2
	"$@" >/dev/null 2>&1
	_r=$?
	if [ "$_r" -eq "$_e" ]; then
		pass "$_d"
	else
		fail "$_d" "expected exit status $_e, got $_r"
	fi
}

# hexdump FILE: bytes as hex, one line, no offsets.
hexdump() {
	od -An -v -tx1 "$1" | tr -d '\n' | tr -s ' '
}

# mkpo FILE PLURAL-FORMS MSGID MSGID_PLURAL S0 S1 S2: write a catalog with a
# full header and one c-format entry (singular when MSGID_PLURAL is empty).
mkpo() {
	{
		printf '%s\n' 'msgid ""' 'msgstr ""'
		printf '%s\n' '"Project-Id-Version: t 1\n"' \
		    '"PO-Revision-Date: 2020-01-01 00:00+0000\n"' \
		    '"Last-Translator: T <t@example.invalid>\n"' \
		    '"Language-Team: none\n"' '"Language: xx\n"' \
		    '"MIME-Version: 1.0\n"' \
		    '"Content-Type: text/plain; charset=UTF-8\n"' \
		    '"Content-Transfer-Encoding: 8bit\n"'
		printf '"Plural-Forms: %s\\n"\n\n' "$2"
		printf '#, c-format\nmsgid "%s"\n' "$3"
		if [ -n "$4" ]; then
			_np=${2#nplurals=}
			_np=${_np%%;*}
			printf 'msgid_plural "%s"\n' "$4"
			printf 'msgstr[0] "%s"\n' "$5"
			[ "$_np" -ge 2 ] && printf 'msgstr[1] "%s"\n' "$6"
			[ "$_np" -ge 3 ] && printf 'msgstr[2] "%s"\n' "$7"
		else
			printf 'msgstr "%s"\n' "$5"
		fi
	} >"$1"
}

# mkfmt FILE FLAG MSGID MSGSTR: write a catalog with a full header and one
# entry marked FLAG (for example c-format).
mkfmt() {
	{
		printf '%s\n' 'msgid ""' 'msgstr ""'
		printf '%s\n' '"Project-Id-Version: t 1\n"' \
		    '"PO-Revision-Date: 2020-01-01 00:00+0000\n"' \
		    '"Last-Translator: T <t@example.invalid>\n"' \
		    '"Language-Team: none\n"' '"Language: xx\n"' \
		    '"MIME-Version: 1.0\n"' \
		    '"Content-Type: text/plain; charset=UTF-8\n"' \
		    '"Content-Transfer-Encoding: 8bit\n"' \
		    '"Plural-Forms: nplurals=2; plural=(n != 1);\n"'
		printf '\n#, %s\nmsgid "%s"\nmsgstr "%s"\n' "$2" "$3" "$4"
	} >"$1"
}

# with_env VAR VALUE COMMAND...: run COMMAND with VAR set to VALUE, then
# restore VAR.  Assignments in front of a shell function would not be
# portable.
with_env() {
	_v=$1
	_x=$2
	shift 2
	eval "_set=\${$_v+x}; _old=\${$_v-}"
	eval "$_v=\$_x; export $_v"
	"$@"
	_r=$?
	if [ -n "$_set" ]; then
		eval "$_v=\$_old; export $_v"
	else
		unset "$_v"
	fi
	return $_r
}

# each_case TABLE VAR...: not used; tables are read with IFS='|' loops.

# expected NAME: path of tests/expected/NAME with SPDX comment lines removed.
expected() {
	grep -v '^# SPDX-License-Identifier:' "$TESTS/expected/$1" >"$T/exp.$1"
	printf '%s\n' "$T/exp.$1"
}
