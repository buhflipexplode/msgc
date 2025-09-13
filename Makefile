# SPDX-License-Identifier: 0BSD
#
# POSIX make (works with GNU make and bmake).
#
#   make [all]            build the programs
#   make check            run the test suite (tests/run.sh)
#   make install          install under $(DESTDIR)$(PREFIX)
#   make uninstall
#   make clean
#
# Override on the command line, for example:
#   make PREFIX=/usr DESTDIR=/tmp/stage install
#   MSGC_DIFF=1 make check     # also compare against the real tools

CC = cc
STD = -std=c99
WARN = -Wall -Wextra -pedantic
CFLAGS = -O2
CPPFLAGS =
LDFLAGS =

PREFIX = /usr/local
BINDIR = $(PREFIX)/bin
MANDIR = $(PREFIX)/share/man
DATADIR = $(PREFIX)/share
INCLUDEDIR = $(DATADIR)/msgc
DESTDIR =

PROGS = msgfmt msgmerge xgettext msginit msgcat msgunfmt gettext ngettext

HDRS = src/posix.h src/util.h src/version.h src/po.h src/mo.h \
	src/charset.h src/fmtcheck.h src/plural.h src/standin.h src/sysdep.h \
	src/gtcommon.h src/fmtkind.h

COMMON_OBJ = src/util.o src/po.o src/charset.o src/fmtname.o

MSGFMT_OBJ = src/msgfmt.o src/mo.o src/fmtcheck.o src/sysdep.o \
	src/plural.o src/fmtkind.o src/fmt_c.o src/fmt_gcc.o src/fmt_perl.o src/fmt_printf.o src/fmt_num.o \
	$(COMMON_OBJ)
MSGMERGE_OBJ = src/msgmerge.o src/standin.o $(COMMON_OBJ)
XGETTEXT_OBJ = src/xgettext.o src/standin.o $(COMMON_OBJ)
MSGINIT_OBJ = src/msginit.o src/standin.o $(COMMON_OBJ)
MSGCAT_OBJ = src/msgcat.o src/standin.o $(COMMON_OBJ)
MSGUNFMT_OBJ = src/msgunfmt.o src/mo.o src/standin.o $(COMMON_OBJ)
GETTEXT_OBJ = src/gettext.o src/gtcommon.o $(COMMON_OBJ)
NGETTEXT_OBJ = src/ngettext.o src/gtcommon.o $(COMMON_OBJ)

.SUFFIXES: .c .o

all: $(PROGS)

.c.o:
	$(CC) $(STD) $(WARN) $(CFLAGS) $(CPPFLAGS) -c -o $@ $<

$(MSGFMT_OBJ) $(MSGMERGE_OBJ) $(XGETTEXT_OBJ) $(MSGINIT_OBJ) \
	$(MSGCAT_OBJ) $(MSGUNFMT_OBJ) $(GETTEXT_OBJ) $(NGETTEXT_OBJ): $(HDRS)

msgfmt: $(MSGFMT_OBJ)
	$(CC) $(LDFLAGS) -o $@ $(MSGFMT_OBJ)

msgmerge: $(MSGMERGE_OBJ)
	$(CC) $(LDFLAGS) -o $@ $(MSGMERGE_OBJ)

xgettext: $(XGETTEXT_OBJ)
	$(CC) $(LDFLAGS) -o $@ $(XGETTEXT_OBJ)

msginit: $(MSGINIT_OBJ)
	$(CC) $(LDFLAGS) -o $@ $(MSGINIT_OBJ)

msgcat: $(MSGCAT_OBJ)
	$(CC) $(LDFLAGS) -o $@ $(MSGCAT_OBJ)

msgunfmt: $(MSGUNFMT_OBJ)
	$(CC) $(LDFLAGS) -o $@ $(MSGUNFMT_OBJ)

gettext: $(GETTEXT_OBJ)
	$(CC) $(LDFLAGS) -o $@ $(GETTEXT_OBJ)

ngettext: $(NGETTEXT_OBJ)
	$(CC) $(LDFLAGS) -o $@ $(NGETTEXT_OBJ)

check: all
	MSGC_BUILD=`pwd` MSGC_CC='$(CC)' sh tests/run.sh

install: all
	mkdir -p $(DESTDIR)$(BINDIR) $(DESTDIR)$(MANDIR)/man1 \
		$(DESTDIR)$(INCLUDEDIR)
	for p in $(PROGS); do \
		cp $$p $(DESTDIR)$(BINDIR)/$$p || exit 1; \
		chmod 755 $(DESTDIR)$(BINDIR)/$$p; \
		cp man/$$p.1 $(DESTDIR)$(MANDIR)/man1/$$p.1 || exit 1; \
		chmod 644 $(DESTDIR)$(MANDIR)/man1/$$p.1; \
	done
	cp include/gettext.h $(DESTDIR)$(INCLUDEDIR)/gettext.h
	chmod 644 $(DESTDIR)$(INCLUDEDIR)/gettext.h

uninstall:
	for p in $(PROGS); do \
		rm -f $(DESTDIR)$(BINDIR)/$$p $(DESTDIR)$(MANDIR)/man1/$$p.1; \
	done
	rm -f $(DESTDIR)$(INCLUDEDIR)/gettext.h
	-rmdir $(DESTDIR)$(INCLUDEDIR)

clean:
	rm -f $(PROGS) src/*.o
