#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Differential test: an autoconf-generated configure script that probes for
# gettext (AM_GNU_GETTEXT) must reach the same conclusions with msgc as with
# the reference tools.  The script is generated and executed here; its text
# is not read.  Needs autoreconf and the gettext m4 files in the container.
. "$TESTS/lib.sh"

M4=/usr/share/gettext/m4
if ! command -v autoreconf >/dev/null 2>&1 || [ ! -d "$M4" ]; then
	printf '# %s: skipped (no autoreconf or gettext m4 files)\n' "$TESTNAME"
	finish
	exit
fi

fresh dcf
mkdir p
cp "$TESTS/data/configure/configure.ac" p/
: >p/Makefile.am
cd p || exit 1
mkdir -p m4 po
: >po/Makefile.in.in
cp /usr/share/gettext/config.rpath . 2>/dev/null
autoreconf -fi -I "$M4" >ar.log 2>&1
if [ ! -x ./configure ]; then
	fail "configure: autoreconf produced a configure script" "$(tail -5 ar.log)"
	finish
	exit
fi

# probe NAME DIR: run configure with the tools of DIR first in PATH.
probe() {
	mkdir -p "wrap_$1"
	for t in msgfmt xgettext msgmerge msginit; do
		printf '#!/bin/sh\nexec %s/%s "$@"\n' "$2" "$t" >"wrap_$1/$t"
		chmod +x "wrap_$1/$t"
	done
	PATH=$PWD/wrap_$1:$PATH ./configure >"conf_$1.log" 2>&1
	grep -E '^(MSGFMT|XGETTEXT|MSGMERGE|USE_NLS|GMSGFMT|MSGFMT_015|GMSGFMT_015|XGETTEXT_015|MSGMERGE_FOR_MSGFMT_OPTION)=' \
	    config.log | sed "s|$PWD/wrap_$1|TOOLS|g" >"vars_$1"
	grep -E '^checking (for (msgfmt|gmsgfmt|xgettext|msgmerge)|whether NLS|whether to use NLS|where the gettext)' \
	    "conf_$1.log" | sed "s|$PWD/wrap_$1|TOOLS|g" >"checks_$1"
}
probe real "$(dirname "$REAL_MSGFMT")"
probe ours "$BIN"
eq_file "configure: the same variables are set" vars_real vars_ours
eq_file "configure: the same checks succeed" checks_real checks_ours
[ -s vars_real ] && pass "configure: the probe found the tools" ||
    fail "configure: the probe found the tools" "$(tail -5 conf_real.log)"

finish
