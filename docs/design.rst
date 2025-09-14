.. SPDX-License-Identifier: 0BSD

===================
msgc design notes
===================

Scope
=====

Stage 1 provides these programs, written in C99 with POSIX.1-2008
interfaces only, and one data file:

``msgfmt``
    A complete compiler from PO catalogs to binary ``.mo`` files for the
    default output mode, including system-dependent strings (see
    `System-dependent strings`_). The Java, C#, Tcl, Qt, desktop-entry, XML,
    properties and string-table modes are out of scope; the options that
    select them are recognised and refused with a clear message and exit
    status 1.

``gettext``, ``ngettext``
    The command-line lookup programs that shell scripts use. They call the
    C library's ``gettext``, ``dgettext``, ``ngettext`` and
    ``bindtextdomain`` and are described under `gettext and ngettext`_.

``msgmerge``, ``xgettext``, ``msginit``
    Stand-ins that accept the command lines used by package builds and
    produce valid but minimal output. They are described under
    `Stand-ins`_.

``msgunfmt``, ``msgcat``
    Reduced versions: ``msgunfmt`` reads ``.mo`` files of either byte
    order and writes PO text; ``msgcat`` concatenates PO files. Both drop
    comments and do not wrap lines. They are small because they reuse the
    PO parser and the ``.mo`` reader and writer.

``include/gettext.h``
    A convenience header for packages that bundle their own. It is
    installed as data at ``$(PREFIX)/share/msgc/gettext.h``, not into a
    system include directory.

Tools of the gettext family that are not provided: ``msgattrib``,
``msgcmp``, ``msgcomm``, ``msgconv``, ``msgen``, ``msgexec``,
``msgfilter``, ``msggrep``, ``msguniq``, ``recode-sr-latin``,
``envsubst``, ``autopoint`` and the gettext runtime library. The runtime library is the C library's.

References used
===============

* The binary catalog format and the PO syntax, as documented for the
  gettext library interface.
* The observed behaviour of the reference tools, run only as black boxes
  inside the Curve base container image: exit statuses, output files
  (compared byte for byte), standard error, and the files created. The
  reference reports itself as gettext 0.26.
* The reference tools' ``--help`` output was read for the *names* of
  options only. No help or version text is reproduced.
* The C library's libintl, run in the same container, as the consumer of
  the catalogs.
* ``configure`` scripts generated from the reference toolchain's
  autoconf macros were executed, never read, to see which command lines a
  build system issues for gettext (see `Version string`_).

No source code of GNU gettext (the tools, libintl or ``gettext.h``), of
any package that bundles it, or of any other GPL or LGPL implementation
was read. The sources of musl's libintl were not consulted; the format
properties it relies on (a sorted table of originals, and hash-less
lookup) are the ones the tests exercise with the C library's reader.

Source layout
=============

.. list-table::
   :header-rows: 1
   :widths: 25 75

   * - File
     - Role
   * - ``src/posix.h``
     - Feature-test macro; included before any system header.
   * - ``src/version.h``
     - ``MSGC_VERSION`` and ``MSGC_COMPAT_VERSION`` constants.
   * - ``src/util.c``
     - Allocation helpers, growable buffer, diagnostics, option parser,
       ``--version`` text.
   * - ``src/po.c``
     - PO parser (line based, with error recovery) and PO writer.
   * - ``src/charset.c``
     - Header charset lookup and rewrite; conversion to UTF-8 (built in for
       UTF-8, ASCII and ISO-8859-1, ``iconv`` for the rest); the byte
       structure of the multibyte charsets that the PO lexer needs.
   * - ``src/plural.c``
     - Parser and evaluator of ``Plural-Forms`` expressions.
   * - ``src/fmtcheck.c``
     - Parser of C format strings (and of the Objective C variant).
   * - ``src/fmtkind.c`` ``src/fmtname.c``
     - The format types: the table of flag names (shared by every program
       that reads PO files), argument lists, and the comparison of the
       arguments of a message id and a translation.
   * - ``src/fmt_c.c`` ``src/fmt_gcc.c`` ``src/fmt_perl.c``
       ``src/fmt_printf.c`` ``src/fmt_num.c``
     - The parsers of the individual format types.
   * - ``src/mo.c``
     - ``.mo`` writer and reader.
   * - ``src/msgfmt.c``
     - The ``msgfmt`` driver: options, checks, merging, statistics.
   * - ``src/msgmerge.c`` ``src/xgettext.c`` ``src/msginit.c``
     - The stand-ins.
   * - ``src/msgcat.c`` ``src/msgunfmt.c``
     - The reduced tools.
   * - ``src/standin.c``
     - File helpers shared by the stand-ins and a timestamp function.
   * - ``src/sysdep.c``
     - The ``<PRIxNN>`` macro table, the scanner for system-dependent
       parts of format strings, and the table of system-dependent strings
       that ``msgfmt`` writes.
   * - ``src/gettext.c`` ``src/ngettext.c`` ``src/gtcommon.c``
     - The lookup programs and their shared helpers (escape expansion,
       text domain binding).

Options are parsed by ``opt_parse`` in ``src/util.c``: long options with
``=ARG`` or a separate argument, unique abbreviations, clusters of short
options, options after operands, and ``--``. It does not use
``getopt_long``, which is not part of POSIX.

The ``msgfmt`` pipeline
=======================

1. Each input file is read and parsed. Obsolete (``#~``) entries are parsed
   and validated so that syntax errors in them are reported, then dropped.
2. Warnings about a missing or placeholder charset are issued.
3. Duplicate message definitions are looked for across all files. The key
   is the context, the byte 4, and the message id; a plural entry and a
   singular entry with the same id collide.
4. Header and message checks run, for the messages that are written (see
   `Checks`_). Newline agreement is always checked; format and header
   checks only with ``-c``, ``--check-format`` and ``--check-header``.
5. Messages that are written are converted to UTF-8, the charset in the
   header is rewritten to ``UTF-8``, and the entries are sorted bytewise
   by key.
6. Messages marked ``c-format`` are scanned for system-dependent parts, in
   the order of the input, and their expanded forms are merged into the
   sorted entries (see `System-dependent strings`_).
7. Statistics are counted, the catalog is written. The header entry is
   written without its first ``POT-Creation-Date:`` line.

Errors found in steps 1 to 4 stop the output, except check errors from
step 4, which are reported and still let the catalog be written; the exit
status is then 1, as with the reference. A conversion error ends the
program at once.

Counting
--------

The header does not count. For the other entries, a message is translated
if its first ``msgstr`` is non-empty and the entry is not fuzzy, fuzzy if
non-empty and fuzzy, and untranslated if the first ``msgstr`` is empty
(a fuzzy entry with an empty ``msgstr`` is untranslated). A plural entry
counts once. Untranslated and, without ``-f``, fuzzy entries are not
written; the header always is, even when fuzzy.

If nothing is to be written, for example for a file with comments only, no
output file is created and the exit status is 0.

Statistics text
---------------

``N translated message(s)``, then ``, N fuzzy translation(s)`` if there are
any, then ``, N untranslated message(s)`` if there are any, then a period.
The text goes to standard error and is also printed for ``-v``.

PO syntax details
-----------------

* A string may be split over several lines and several literals may share a
  line. A keyword may be followed by its first string on the next line.
* Escapes: ``\a \b \f \n \r \t \v \" \\``, octal of one to three digits,
  and hexadecimal of any length whose value is truncated to eight bits. Any
  other escape is an error whose column points at the offending character.
* A string ends at a NUL produced by an escape. A byte 4 anywhere in a
  string is an error because it is the context separator.
* Entries need not be separated by blank lines.
* Syntax errors mute further errors in the same entry. A malformed line
  outside an entry reports one error and skips to the next ``msgid``.
  The exit status and the first location agree with the reference for
  the inputs tried; the number of follow-on errors for badly garbled
  input does not.
* ``msgid_plural`` forms must be numbered consecutively from 0.

Charset handling
----------------

The charset is found by searching the header for ``charset=``. Only the
messages that are written are examined and converted: those with a
non-empty first translation that are not fuzzy (or are fuzzy and ``-f`` is
given), and the header. An untranslated or skipped fuzzy entry may contain
any text; a catalog of such entries and no header at all is compiled
without a word and writes no file. If the header names a charset other than
the ``CHARSET`` placeholder, all strings to be written are converted to
UTF-8 and the header is rewritten, so a catalog declared ``utf-8`` is
written with ``UTF-8``. With the placeholder, the header is rewritten and a
warning is given; non-ASCII text in a message that is written is then an
error (exit status 1, no output), because it cannot be converted. With no
charset, a warning is given if there is a header, and non-ASCII text in a
message that is written is an error. ``--no-convert`` turns all of this
off.

The header entry that is written loses its first line that starts with
``POT-Creation-Date:`` (exact spelling, at the start of a line, with the
whole line up to its newline), so that catalogs do not depend on the date
of the template. The charset is read from the header before the line is
removed, as in the reference, and the header is written even if nothing
else remains of it. Other header lines are kept as they are, in order;
only the ``charset=`` value of the first occurrence is rewritten.

Multibyte charsets
~~~~~~~~~~~~~~~~~~

In BIG5, CP950, BIG5-HKSCS, GBK, GB18030, SHIFT_JIS, CP932 and JOHAB the
second byte of a character can be 0x5C (the ASCII backslash) or another
ASCII character. The names are matched without regard to case and exactly;
SJIS, SHIFT-JIS, CP936 and BIG5HKSCS are not in the list, as in the
reference, so for them a 0x5C byte keeps its meaning. The PO lexer learns
the charset when the header entry is complete and from then on reads a
string character by character: a byte of 0x80 or more starts a character
whose length comes from a table of lead and trail byte ranges
(``cs_mb_len`` in ``src/charset.c``), and its trail byte is copied without
interpretation. A sequence that fits no character is reported as
``invalid multibyte sequence`` at the position of its first byte. This
applies to obsolete entries too. The table checks the byte structure only,
not whether the code point is assigned; unassigned code points are
rejected later, when the text is converted.

Checks
------

The check rules were derived from experiments with the reference tool.

Messages that are checked
~~~~~~~~~~~~~~~~~~~~~~~~~

The newline, format and plural-form checks look at the messages that are
written to the catalog: a message whose first translation is not empty and
that is not fuzzy, or that is fuzzy when ``-f`` is given. A plural entry
with an empty first form is untranslated, whatever its other forms hold.
Other entries are not checked, and for plural entries the plural forms of
the header are required only if such a message exists.

Newlines
~~~~~~~~

Always: the message id, the plural id and all translations of a checked
message must agree in whether they begin and end with a newline.

Format strings
~~~~~~~~~~~~~~

A message is checked as a string of each type named by one of its flags
(``c-format`` and so on; a ``no-`` flag switches the check off). For each
type, the message id (the plural id for a plural entry) and each
translation are reduced to a list of arguments, and the lists are compared.

* A string is *valid* if it follows the rules of its type. An invalid
  message id disables the check for that message. An invalid translation is
  an error.
* The arguments are compared by number (or by name). They must have the
  same classes; a class is a conversion with its size, and the classes of
  each type are those that the reference tool tells apart.
* Plural entries compare every ``msgstr[N]`` with the plural id; the
  singular id is not compared. When ``--check-header`` is active and the
  header has a valid ``Plural-Forms`` field, a form that no ``n`` selects
  is skipped and a form selected for at most four values of ``n`` (``n``
  from 0 to 1000) may leave arguments out. The limit of four was found by
  experiment; for example ``(n != 1)`` allows form 0 to say "one file", and
  Russian form 0 (every ``n`` ending in 1) does not. Without plural
  information, forms other than a single one may leave arguments out. All
  the types below follow this rule.
* Entries without a flag are not looked at.

C and Objective C
^^^^^^^^^^^^^^^^^

The flags ``c-format`` and ``objc-format``. A directive is ``%``, an
optional ``N$``, flags (``-+ #0'`` and ``I``), a width or ``*`` or
``*N$``, a precision likewise, a length modifier and a conversion. The
length modifiers are ``hh h l ll q L j z Z t``; ``L`` and ``q`` mean
``ll``. The modifier must fit the conversion: the integer conversions
``d i o u x X b`` take any of them, ``e E f F g G a A`` only none, ``ll``,
``q`` or ``L``, and ``c`` and ``s`` only none or ``l``. A string with
``%lf`` or ``%hs`` is therefore not a valid C format string. ``C``, ``S``,
``p`` and ``n`` take any modifier; ``m`` and ``%`` take no argument.
Objective C adds ``%@``, an object argument.

Arguments are compared by position with these classes: ``d`` and ``i``;
``o u x X b``; the floating-point conversions; ``c``; ``s``; ``C`` and
``lc``; ``S`` and ``ls``; ``p`` with any modifier; ``n``; and the modifiers
(``hh h l ll j z t``), each of which makes a class of its own for the
integer conversions and for ``n``. ``*`` widths count as ``int`` arguments.
Numbered and unnumbered arguments must not be mixed, and numbered ones
leave no gap. The flag ``I`` is a flag only in a translation (see
`System-dependent strings`_); in a message id, ``%Id`` is not a valid
string.

A ``<PRIxNN>`` macro (see `System-dependent strings`_) has the class of
its signedness and width name: ``d`` and ``i`` make one class, ``o u x X``
another, every width name (``8 16 32 64 LEAST8`` and so on, ``PTR``) is a
class of its own, and ``MAX`` is the class of the ``j`` modifier. So
``%<PRIu64>`` agrees with ``%<PRIx64>`` but not with ``%<PRId64>``,
``%<PRIu32>``, ``%<PRIuMAX>`` or ``%llu``, and ``%<PRIuMAX>`` agrees with
``%ju``.

GCC and Fortran compiler diagnostics
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

``gcc-internal-format``: printf-like directives with these rules.

* Directives with no value: ``%%``, ``%'``, and the groups ``%<`` ``%>``
  (quotes), ``%{`` ``%}`` (a URL) and ``%r`` ``%R`` (a colour). A group may
  not open inside a group of its own kind or be left open, and may not
  close without having opened; groups of different kinds may cross.
  ``%{`` and ``%r`` take an argument, with a class of their own.
* ``%C`` and ``%m`` written plainly (no number, flag or modifier) take no
  argument; a translation must use them exactly when the original does.
  ``%C`` with a number, a flag or a modifier is an argument.
* A conversion is ``%``, an optional ``N$``, the flags ``q + #`` (each at
  most once) and one length modifier ``l ll z t w`` (the two ``l`` of
  ``ll`` may be apart), a precision (``.N``, ``.*`` or ``.*N$``, only for
  ``s``), and the conversion character, one of
  ``@ A C D E F H I L O P Q S T V X Z c d e f i o p s u v x { r``. There
  is no width, no ``0``, ``-`` or space flag, no ``h``, ``j`` or ``L``.
  ``%Z`` takes a value and a count (two arguments).
* Classes: ``d i`` and ``o u x`` each with their length modifier; every
  other conversion character is a class of its own, whatever the modifier,
  except that ``C`` with a number, flag or modifier differs from plain
  ``C``.
* Numbers may skip values. Mixing numbered and unnumbered directives is
  invalid. ``%.*s`` takes an ``int`` and then a string; ``%N$.*M$s`` needs
  ``M`` to be ``N - 1``.

``gfc-internal-format``: ``%``, an optional ``N$`` and a conversion from
``c d i s u C L``; ``l`` may precede ``d i u`` and makes another class. No
flags, widths or precisions. Numbered and unnumbered directives may mix: an
unnumbered one takes the number after the previous directive's. Numbers
leave no gap and an argument may not be used with two classes. ``%C``
holds a number but is left out of the comparison; a translation must use it
exactly when the original does.

Perl
^^^^

``perl-format``: ``%``, an optional ``N$``, flags (space ``+ - 0 #``, any
number of them), a vector flag (``v``, ``*v`` or ``*N$v``), a width (digits,
``*`` or ``*N$``), a precision (``.`` with digits, ``*`` or ``*N$`` or
nothing), a size (``h l ll q L V I I32 I64``) and a conversion from
``c s d i u o x X b e E f F g G D U O p n _``. Floating-point conversions
take neither ``h`` nor ``l``; ``%`` after the other parts is a literal
percent sign. Numbered and unnumbered directives may mix, and an
unnumbered one counts on from the unnumbered ones before it, not from the
numbered ones. A ``*`` is an ``int`` argument, read before the value; with
a vector flag, the vector comes first, then the width and precision.
Classes follow conversion and size (``d`` and ``i`` together, ``o u x X b``
together, ``e E f F g G`` together, ``D`` as ``%Vd``, ``O`` and ``U`` as
``%Vu``, and so on); a vector argument is a class of its own, whatever the
conversion. Numbers may skip values.

``perl-brace-format``: a placeholder is ``{name}`` with a name of ASCII
letters, digits and underscores that does not start with a digit. Anything
else, including a doubled brace, is text; no string is invalid. Every name
of the message id must occur in the translation, which may use more.

Printf variants of other languages
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

``tcl-format``, ``sh-printf-format``, ``awk-format``, ``php-format``,
``librep-format`` and ``modula2-format`` share one parser. The rules of
each (flags, widths, ``*``, numbered arguments, length modifiers, which
conversions exist and which share a class) are the entries of a table in
``src/fmt_printf.c``. They differ in small ways: ``%lf`` is valid in Tcl
but not in awk, PHP has a ``'`` padding flag but no ``+``, and numbered and
unnumbered directives mix only in PHP (where they count independently) and
in librep (where an unnumbered one follows the previous number).

Percent and a number
^^^^^^^^^^^^^^^^^^^^

``ycp-format`` and ``smalltalk-format``: ``%`` and one digit from 1 to 9
(a second digit is text); ``%%`` is a percent sign; any other character
after a percent sign makes the string invalid. ``qt-format``: ``%``, an
optional ``L`` and one or two digits, where anything else is text. The
arguments have no type: the numbers in the message id and the translation
must be the same (``qt-format`` allows no omission in plural forms). For Qt
a string without ``L`` and with one-digit numbers is "simple", and the
translation of a simple string must be simple.

Format types that are not checked
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A message with any other flag (``python-format``, ``java-format``,
``csharp-format``, ``go-format``, ``ruby-format``, ``c++-format``,
``rust-format``, ``lisp-format``, ``scheme-format``, ``sh-format``,
``d-format``, ``object-pascal-format``, ``javascript-format`` and the
rest) is not checked. In the sources of the Curve base system these flags
occur only in the example catalogs of one package (gettext), which the
reference accepts, so the exit status agrees with it for every catalog of
those sources.

Header and plurals
~~~~~~~~~~~~~~~~~~

``--check-header``: the fields ``Project-Id-Version``,
``PO-Revision-Date``, ``Last-Translator``, ``Language-Team``,
``MIME-Version``, ``Content-Type``, ``Content-Transfer-Encoding`` and
``Language`` produce a warning when missing, and ``Project-Id-Version``,
``PO-Revision-Date``, ``Last-Translator``, ``Language-Team``,
``Content-Type`` and ``Language`` (when empty) when they still hold the
template value. A missing
header is an error. An invalid ``nplurals`` or plural expression is an
error. A catalog with a message that is written and has plural forms needs
``nplurals`` and ``plural`` in the header (one error for each that is
missing); with only skipped plural entries it needs neither. When both are
present, a message with a number of forms other than ``nplurals`` is
reported once per catalog, at the first such message.

Diagnostic locations (file and line) follow the reference: an entry's
location is the line of its first ``msgstr``, the location of a duplicate
is its ``msgid`` line, and some errors come as a pair of lines. The wording
is msgc's own.

Catalog layout
==============

This is revision 0. Catalogs with system-dependent strings use revision 1
and are described under `System-dependent strings`_.

All numbers are 32 bits in the chosen byte order (the host order by
default; ``--endianness=big|little`` selects the other).

.. code-block:: text

   offset  content
   0       magic 0x950412de
   4       revision 0
   8       N, number of strings
   12      O, offset of the table of original strings (28)
   16      T, offset of the table of translations (28 + 8N)
   20      S, hash table size (0 with --no-hash)
   24      H, hash table offset (28 + 16N)
   O       N pairs: length of original, offset of original
   T       N pairs: length of translation, offset of translation
   H       S words: 0 for empty, or index + 1 of a string
   ...     the original strings, then the translations, each ending in NUL

Strings are NUL-terminated; the lengths do not include the NUL. The
originals are sorted bytewise (``strcmp`` order). A message with a context
is stored as ``context`` ``\004`` ``msgid``; a plural entry as ``msgid``
``\0`` ``msgid_plural`` with its translations separated by ``\0``.

The hash table has ``S`` entries, the smallest prime greater than or equal
to ``max(3, 4N/3)`` (integer division; ``N`` includes the header). The hash
of a string is the classic PJW hash over its bytes up to the first NUL::

   h = (h << 4) + byte;  g = h & 0xf0000000;  if (g) { h ^= g >> 24; h ^= g; }

Strings are inserted in table order; an entry goes to slot ``h mod S``,
and on a collision the probe advances by ``1 + h mod (S - 2)``, modulo
``S``. This is the probe sequence readers follow. Because entries are
inserted in sorted order, the layout matches the reference exactly.

With ``-a ALIGN``, each string starts on a multiple of ``ALIGN`` and
nothing follows the last string. With ``--no-hash`` the strings follow the
tables directly and ``S`` is 0 (``H`` is the end of the tables).

System-dependent strings
========================

Messages marked ``c-format`` may name the integer conversions of
``<inttypes.h>`` by macro, as in ``"%<PRId64> files"``. The format string of
the program is ``"%" PRId64 " files"``, so the text it passes to
``gettext`` depends on the platform: ``%ld`` or ``%lld``. ``msgfmt`` makes
both forms findable.

Macros
------

A macro stands for the length modifier and conversion character of a
directive. It is recognised after the flags, width and precision of a
directive, including positional arguments (``%1$<PRId64>``), ``*`` widths
and the ``'`` flag, but not after a length modifier (``%l<PRId64>`` is not a
valid format string). The names are ``PRI`` followed by one of ``d i o u x
X`` and one of ``8 16 32 64 LEAST8 LEAST16 LEAST32 LEAST64 FAST8 FAST16
FAST32 FAST64 MAX PTR``. Other names, including ``PRIb``, are not macros.
In the ``-c`` checks a macro has the class of its signedness and width name
(see `Checks`_), so ``%<PRIu64>`` agrees with ``%<PRIx64>`` and
``%<PRId64>`` agrees with ``%<PRIi64>``.

Two platforms are known. The first has 32-bit ``long`` and pointers, the
second 64-bit ``long`` and pointers; ``long long`` has 64 bits on both. The
conversion is plain for 8, 16, 32 and the LEAST and FAST widths below 64;
for 64, LEAST64, FAST64 and MAX it is ``ll`` plus the conversion on the
first platform and ``l`` plus the conversion on the second; for PTR it is
the plain conversion on the first and ``l`` plus the conversion on the
second. All macros of a string take the same platform. The macro names and
platform values were determined with the reference tool.

Which strings are scanned
-------------------------

* Only messages with the ``c-format`` flag are scanned, and only if they
  are translated and not left out as fuzzy.
* The message id is scanned if it is a valid C format string. The plural
  id is not scanned; it stays as written, in the catalog key too.
* Each translation is scanned if it is a valid C format string, whatever
  the message id is. A directive ``%%`` after flags, width and length
  modifier (``%5%``) is valid.
* The flag ``I`` is a segment of its own in a translation. It is not
  recognised in a message id: a message id with ``I`` is not scanned at
  all.

Output
------

A message with at least one reference in its id or translations becomes a
system-dependent string. Unless ``--no-redundancy`` is given, the ordinary
tables get the message in expanded form for each platform: the key is the
context, the id with macros replaced, and the plural id as written; the
value holds the translations with macros replaced. A message whose
translation contains the ``I`` flag has no expanded forms. Among entries
with the same key, an entry written out in full wins, and then the first
form met in the input (platform order first, then input order). The
header is not scanned.

``--no-hash`` has no effect when system-dependent strings are present, and
the size of the hash table is computed from the number of ordinary strings
plus the number of system-dependent strings.

Revision 1 layout
-----------------

The header is 48 bytes. After the seven words of revision 0 it has five
more: the number of segments, the offset of the segment table, the number of
system-dependent strings, the offset of the table of originals and the
offset of the table of translations. The revision word is 1, or 0x10001
when a segment named ``I`` exists. Tables are laid out in this order:

.. code-block:: text

   header (48), originals, translations, hash table (as in revision 0)
   segment table:   N_seg pairs (length including NUL, offset)
   original table:  N_sd words, each the offset of a system-dependent string
   translation table: N_sd words, likewise
   the system-dependent strings of the originals, then of the translations
   the ordinary strings (originals, translations), the segment names,
   the static texts of the originals, then of the translations

A system-dependent string is a word with the offset of its static text,
followed by pairs of words (size, segment). The string is the first
*size* bytes of the static text, then the value of the segment, then the next
*size* bytes, and so on; the last pair has the segment number 0xFFFFFFFF
and its size includes the terminating NUL. The text of a plural entry holds
``msgid``, NUL and ``msgid_plural``; the text of translations holds the forms
separated by NULs. A segment is the name of a macro, such as ``PRId64``, in
order of first appearance, original before translations, input order.
With ``-a ALIGN`` each segment name and static text starts on a multiple
of ``ALIGN`` like other strings; the tables do not.

``msgunfmt`` reads the ordinary strings and does not show the
system-dependent ones.

gettext and ngettext
====================

``gettext [OPTION] [[TEXTDOMAIN] MSGID]`` and ``gettext -s [OPTION]
[MSGID]...``, and ``ngettext [OPTION] [TEXTDOMAIN] MSGID MSGID-PLURAL
COUNT``, look messages up through the C library. They call ``setlocale``,
``bindtextdomain`` for the domain in use when ``TEXTDOMAINDIR`` is set, and
``gettext``, ``dgettext``, ``ngettext`` or ``dngettext``. A context given
with ``-c`` is joined to the id with a byte 4 and the id is printed if the
library returns the key unchanged. Behaviour was matched to the reference
by experiments:

* Options end at the first operand. ``-d`` and the ``TEXTDOMAIN`` variable
  give the domain for one operand (``gettext``) or three (``ngettext``);
  with two operands, or four for ``ngettext``, the first one is the
  domain. More operands, or fewer than needed, are an error ("missing
  arguments", "too many arguments", exit status 1).
* ``-e`` expands ``\a \b \f \n \r \t \v \\`` and octal escapes of up to
  three digits; other backslashes stay, and an escape that yields NUL ends
  the text. ``-E`` has no effect.
* Nothing is added to the output except with ``-s``, which translates each
  operand, joins the results with a space and ends with a newline unless
  ``-n`` is given. ``ngettext`` has neither option.
* The count of ``ngettext`` is a plain decimal number that fits an
  unsigned long. Anything else (a sign, a space, ``0x``, a fraction, an
  overflow, nothing) is the number 99.
* ``--help`` and ``--version`` write texts of their own; the first
  version line is ``NAME (msgc, gettext-compatible) 0.26``. Error
  messages have the same form as the reference's, with the bare program
  name.

Stand-ins
=========

``msgmerge DEF.po REF.pot``
    Both files must be readable. The contents of ``DEF.po`` are written
    unchanged to ``-o FILE`` or standard output. With ``-U``/``--update``
    nothing is written. The help text mentions ``--update`` and
    ``--for-msgfmt``, which configuration scripts search for.

``xgettext INPUT...``
    Every input file must be readable. A template with a valid header is
    written to ``-o FILE``, to ``NAME.po`` for ``-d NAME``, or to
    ``messages.po``, below ``-p DIR``. ``--package-name``,
    ``--package-version``, ``--msgid-bugs-address`` and
    ``--copyright-holder`` fill the header. ``SOURCE_DATE_EPOCH`` sets the
    creation date. No messages are extracted. With ``-f LIST`` and no files
    nothing is written, as with the reference. ``-j`` requires the output
    file to exist and leaves it alone.

``msginit``
    The template (``-i``, or the only ``*.pot`` file) is copied with the
    header fields ``PO-Revision-Date``, ``Last-Translator``,
    ``Language-Team``, ``Language``, ``Content-Type`` and
    ``Content-Transfer-Encoding`` filled in, ``Plural-Forms`` added for a
    short list of languages (otherwise the English rule), and the fuzzy
    flag of the header removed. The language comes from ``-l`` or the
    environment. The reference refuses a language-neutral locale; msginit
    here writes an empty ``Language`` field.

All other options of the real tools are accepted and ignored, including
the long list of ``xgettext`` keyword, flag and wrapping options.

``gettext.h``
=============

With ``ENABLE_NLS`` defined and non-zero the header includes
``<libintl.h>``; otherwise it defines ``gettext``, ``dgettext``,
``dcgettext``, ``ngettext``, ``dngettext``, ``dcngettext``,
``textdomain``, ``bindtextdomain`` and ``bind_textdomain_codeset`` as
macros that return their untranslated argument (``ngettext`` selects the
first or second string for ``n == 1``, evaluating ``n`` once).

Both settings provide the context calls ``pgettext``, ``dpgettext``,
``dcpgettext``, ``npgettext``, ``dnpgettext`` and ``dcnpgettext`` for
string literals, and the ``_expr`` forms of each for arbitrary
expressions. The key of a message with a context is
``context``, ``\004``, ``msgid``. A lookup is recognised as failed when
``dcgettext`` or ``dcngettext`` returns its own argument; the helpers then
return the id without context. The ``_expr`` helpers build the key on the
stack (1024 bytes) or with ``malloc`` for longer keys.

The header was written from the library interface alone. It compiles
without warnings under ``-std=c99 -Wall -Wextra -pedantic -Werror`` with
``ENABLE_NLS`` undefined, 0, 1 and defined empty, and as C++.

Version string
==============

``--version`` of every program prints::

   NAME (msgc, gettext-compatible) 0.26
   msgc 0.1.0, a clean-room implementation ...

The number on the first line is ``MSGC_COMPAT_VERSION`` in
``src/version.h`` (default ``0.26``, the release in the Curve base image);
override it with ``-DMSGC_COMPAT_VERSION=\"X.Y\"``. The text does not claim
to be GNU gettext, and the word ``GNU`` appears nowhere.

Evidence. A ``configure.ac`` that calls ``AM_GNU_GETTEXT`` was run
through ``autoreconf`` in the container and the generated ``configure``
was executed with wrappers that log every call. Calls made:

* ``msgfmt --statistics /dev/null`` (twice) and ``msgfmt --version``
* ``xgettext --omit-header --copyright-holder= --msgid-bugs-address=
  /dev/null`` (twice) and ``xgettext --version``
* ``msgmerge --update -q /dev/null /dev/null`` and ``msgmerge --help``

With a first line of ``msgfmt (msgc 0.1.0, gettext-compatible) 0.26`` the
script set ``GMSGFMT_015`` and ``XGETTEXT_015`` to ``:``, as for a tool
older than 0.15: the probe takes the *first* number on the line. Moving
the msgc release to the second line fixed both. The script also chose
``--no-location --quiet`` instead of ``--for-msgfmt`` until the help text
of ``msgmerge`` mentioned ``--for-msgfmt``. With the present form, every
variable and result line of the script (``MSGFMT``, ``GMSGFMT``,
``XGETTEXT``, ``MSGMERGE``, ``USE_NLS``, ``GMSGFMT_015``,
``XGETTEXT_015``, ``MSGMERGE_FOR_MSGFMT_OPTION``) is identical to the one
produced with the reference tools; ``tests/t_diff_configure.sh`` checks
this. The word ``GNU`` was not required by this probe.

The reference prints ``msgfmt (GNU gettext-tools) 0.26``. Other build
systems may probe differently (intltool-style scripts, Meson's gettext
module); if one needs another form, change the macros in ``src/util.c``
and ``src/version.h``.

Command-line compatibility
==========================

``msgfmt``
----------

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Option
     - Behaviour
   * - ``-o``, ``--output-file`` FILE
     - Output file; ``-`` is standard output; default ``messages.mo``.
   * - ``-D``, ``--directory`` DIR
     - Directories searched for relative input names; repeatable.
   * - ``-f``, ``--use-fuzzy``
     - Include fuzzy entries.
   * - ``-c``, ``--check``
     - ``--check-format`` and ``--check-header``.
   * - ``--check-format``, ``--check-header``
     - As described under Checks.
   * - ``--check-domain``, ``-C``, ``--check-compatibility``,
       ``--check-accelerators[=CHAR]``
     - Accepted, no effect.
   * - ``--statistics``, ``-v``, ``--verbose``
     - Counts on standard error.
   * - ``-a``, ``--alignment`` N
     - Align strings.
   * - ``--endianness`` big|little
     - Byte order of the output.
   * - ``--no-hash``
     - Omit the hash table.
   * - ``--no-convert``
     - Keep the input charset.
   * - ``--no-redundancy``
     - Leave out the expanded forms of system-dependent messages.
   * - ``--strict``
     - Accepted, no effect.
   * - ``-l``, ``-L``, ``-r``, ``-d``, ``--source``, ``--template``,
       ``--replace-text``, ``-k``
     - Accepted; only meaningful in the unsupported modes.
   * - ``-j``, ``--java``, ``--java2``, ``--csharp``,
       ``--csharp-resources``, ``--tcl``, ``--qt``, ``--desktop``,
       ``--xml``, ``-P``, ``--stringtable-input``,
       ``--properties-output``, ``--stringtable-output``
     - Refused: "not supported", exit status 1.
   * - ``-h``, ``--help``, ``-V``, ``--version``
     - Own text; see Version string.
   * - input ``-``
     - Standard input.

Unknown options and a missing argument print a message with a pointer to
``--help`` and exit with status 1, as does a missing input file.

Other programs
--------------

.. list-table::
   :header-rows: 1
   :widths: 20 80

   * - Program
     - Behaviour
   * - ``msgmerge``
     - ``-o``, ``-U``/``--update``, ``-h``, ``-V``; about 30 other options
       accepted and ignored.
   * - ``xgettext``
     - ``-o``, ``-d``, ``-p``, ``-D``, ``-f``, ``-j``, ``--force-po``,
       ``--omit-header``, header-filling options, ``-h``, ``-V``; about 40
       other options accepted and ignored.
   * - ``msginit``
     - ``-i``, ``-o``, ``-l``, ``-D``, ``-h``, ``-V``; the rest accepted
       and ignored.
   * - ``msgcat``
     - ``-o``, ``-h``, ``-V``; the rest accepted and ignored.
   * - ``msgunfmt``
     - ``-o``, ``-h``, ``-V``; the rest accepted and ignored.
   * - ``gettext``
     - ``-d``/``--domain``, ``-c``/``--context``, ``-e``, ``-E``, ``-n``,
       ``-s``, ``-h``/``--help``, ``-V``/``--version``; environment
       variables ``TEXTDOMAIN`` and ``TEXTDOMAINDIR``.
   * - ``ngettext``
     - As ``gettext`` without ``-n`` and ``-s``.

Tests
=====

``make check`` runs ``tests/run.sh`` against the programs just built.
``MSGC_DIFF=1 make check`` also runs the ``t_diff_*`` files; run these only
in the base container, where the reference tools are in ``PATH``. Test
data is written from scratch; the awk script ``tests/gen_po.awk``
generates large catalogs.

.. list-table::
   :header-rows: 1
   :widths: 30 12 58

   * - Test file
     - Checks
     - Subject
   * - ``t_msgfmt_po.sh``
     - 55
     - PO syntax, escapes, obsolete entries, contexts, plurals, charsets
       (which messages are examined for non-ASCII text).
   * - ``t_msgfmt_mo.sh``
     - 32
     - ``.mo`` layout, hash sizes, sorting, byte orders, alignment, a
       byte-exact catalog.
   * - ``t_msgfmt_check.sh``
     - 86
     - C format, header and plural checks (``tests/fmtcases.tbl``), plural
       entries that are not written, the number of plural forms, fuzzy
       entries with ``-f``.
   * - ``t_msgfmt_formats.sh``
     - 200
     - The other format types (``tests/fmttypes.tbl``), flag handling,
       plural leniency per type.
   * - ``t_msgfmt_options.sh``
     - 101
     - Options, statistics, merging, modes, errors, ``--version``.
   * - ``t_msgfmt_sysdep.sh``
     - 75
     - System-dependent strings (byte-exact catalogs, header words,
       ``-c``), the header date line, multibyte charsets, and runtime
       lookups of ``<PRIxNN>`` ids through the C library
       (``tests/runtime_sysdep.c``).
   * - ``t_gettext.sh``
     - 84
     - ``gettext`` and ``ngettext``: domains, contexts, escapes, ``-s``,
       counts, errors.
   * - ``t_msgunfmt.sh``
     - 13
     - ``msgunfmt`` round trips and ``msgcat``.
   * - ``t_standins.sh``
     - 125
     - ``msgmerge``, ``xgettext`` and ``msginit``.
   * - ``t_gettext_h.sh``
     - 10
     - ``gettext.h`` with ``ENABLE_NLS`` undefined, 0 and 1, and as C++.
   * - ``t_runtime.sh``
     - 12
     - Lookups through the C library's libintl.
   * - ``t_diff_msgfmt.sh``
     - 225
     - Byte-for-byte comparison of catalogs with the reference.
   * - ``t_diff_stats.sh``
     - 171
     - ``--statistics`` text.
   * - ``t_diff_check.sh``
     - 348
     - ``-c`` verdicts and diagnostic locations, syntax errors, for every
       catalog of ``tests/data``.
   * - ``t_diff_formats.sh``
     - 168
     - The rows of ``tests/fmttypes.tbl`` and a mixed catalog: exit status,
       number of errors and their lines.
   * - ``t_diff_standins.sh``
     - 47
     - Exit statuses and files created by the stand-ins.
   * - ``t_diff_configure.sh``
     - 3
     - A generated ``configure`` for ``AM_GNU_GETTEXT``.
   * - ``t_diff_sysdep.sh``
     - 270
     - Catalogs with system-dependent strings under ten option sets:
       the macro table, ``tests/data/fuzz`` (generated format strings),
       and single messages.
   * - ``t_diff_gettext.sh``
     - 150
     - Standard output and exit status of ``gettext`` and ``ngettext``.

Results in the base container (gcc 15, C library 2.42, gettext 0.26 as
reference, found first in ``PATH``): 793 checks without ``MSGC_DIFF`` and
2175 with it, all passing.
The build has no warnings with ``-std=c99 -Wall -Wextra -pedantic`` at
``-O0``, ``-O2`` and ``-O3``, and with ``-Wshadow -Wstrict-prototypes
-Wmissing-prototypes -Wformat=2``. The whole suite, differential tests
included, passes with ``-fsanitize=address,undefined``.

Byte identity
-------------

Every catalog compiled in the differential tests is byte-identical to the
reference's: the PO files of ``tests/data`` with each of ``-f``, ``-c``
and ``--no-hash``, merged inputs, both byte orders, alignments of 2, 4, 8
and 16, charsets (UTF-8 in two spellings, the ``CHARSET`` placeholder,
ISO-8859-1, ISO-8859-15, KOI8-R, EUC-JP), and generated catalogs of 1 to
40, 50, 64, 100, 257, 500, 1000, 3000 and 10000 entries, which exercise the
hash table sizes and the placement of colliding entries.

Further identity checks: catalogs with system-dependent strings (the
macro table, positional arguments, contexts, plural entries, ``I`` flags,
generated format strings, both redundancy modes, alignments, byte orders)
and catalogs in the multibyte charsets, one file per charset, in which
every translation uses characters whose second byte is 0x5C.

Runtime test
------------

``tests/runtime.c`` uses ``bindtextdomain``, ``gettext``, ``ngettext``,
``pgettext`` and the related calls through ``gettext.h`` against the C
library's libintl, with a made-up language ``xx`` and the Polish plural
rule (three forms) in the catalog. It checks single messages, an
untranslated message, a fuzzy and an empty translation, three messages with
the same id in different contexts, sixteen values of ``n`` for plain and
context plurals, a second text domain, and 1400 lookups in a catalog
of 1400 messages. The same expected output is required from catalogs with
the hash table, without it, in both byte orders, with aligned strings, and
with ``--no-convert``. A Latin-1 source catalog is read back as UTF-8.
The test needs a locale other than ``C`` (because the C library ignores
``LANGUAGE`` there) and skips itself if none can be set.

Known gaps
==========

* The format types listed under "Format types that are not checked" are
  not checked, and neither are the accelerator check (``--check-accelerators``)
  and the other checks of ``--check-domain`` and ``--check-compatibility``.
* The parsers of the printf variants and of the compiler formats were
  compared with the reference on tens of thousands of generated strings
  per type; the differences that remain are rare spellings, for example
  a percent sign with flags and a number in a librep string
  (``%1$-0.0%``).
* The reference reads every string of a catalog with the charset of the
  header in mind and rejects byte sequences that are not valid in it
  (``invalid multibyte sequence``) in all entries, also untranslated and
  fuzzy ones and with ``--no-convert``. msgc does this for the charsets
  of `Multibyte charsets`_ only, and finds other errors when the messages
  that are written are converted. A raw invalid byte in an untranslated
  entry of a UTF-8 or EUC-JP catalog is therefore accepted.
* A translation such as ``"%I %<PRId64>"``, where a flag ``I`` is followed
  by a space and the directive is not otherwise valid, is segmented
  differently from the reference: msgc finds no segment, the reference
  finds one for ``I``.
* The multibyte lexer checks the byte structure only. The reference also
  rejects unassigned code points while reading, so with ``--no-convert``
  it reports ``invalid multibyte sequence`` where msgc writes the bytes.
  The recognised charset names are those listed under Charset handling.
* ``msgunfmt`` does not print system-dependent strings.
* The output modes listed under Scope are not available.
* The plural-form rule "at most four values of n" is an inference; unusual
  ``Plural-Forms`` expressions may be judged differently from the
  reference. Without ``--check-header`` the rule for plural forms is also
  approximate (a catalog with a single form is checked strictly, others
  leniently).
* Diagnostic wording is msgc's own. File and line locations match for the
  inputs tried, but a garbled string can produce a different number of
  follow-on errors. An obsolete entry that is continued by a non-obsolete
  string line is not rejected.
* Conversion from charsets other than UTF-8, ASCII and ISO-8859-1 depends
  on the C library's ``iconv``. On musl this covers fewer charsets. The
  tests were not run against musl; the programs use only C99 and POSIX
  interfaces.
* ``msgmerge`` does not merge; ``xgettext`` extracts nothing; ``msginit``
  has a short plural-form table and no translator lookup; ``msgcat`` and
  ``msgunfmt`` are reduced; the other gettext tools are absent.
* More than one input file with a header each is an error (duplicate empty
  msgid), as in the reference.
* Header charset detection searches for ``charset=`` in the whole header,
  as the reference appears to.

Settled decisions
=================

* The compatibility version stays ``0.26``, and the first ``--version``
  line keeps the form described in Version string.
* The stand-ins stay lenient. They succeed wherever a build would
  otherwise stop, and fail only on real I/O errors.
