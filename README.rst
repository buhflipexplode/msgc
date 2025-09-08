.. SPDX-License-Identifier: 0BSD

====
msgc
====

``msgc`` provides the gettext tools that Curve Linux package builds need,
written in C99 and licensed 0BSD.

Programs
========

``msgfmt``
    A real compiler from ``.po`` catalogs to binary ``.mo`` files. It
    supports plural forms, message contexts, the ``-c`` checks, and
    ``--statistics``. The ``.mo`` files are read by musl's libintl, and
    by any other libintl that reads the standard format.

``msgmerge``, ``xgettext``, ``msginit``
    Stand-ins that keep builds working. Only package maintainers need the
    real behaviour of these tools.

``gettext.h``
    A clean-room replacement for the ``gettext.h`` convenience header that
    packages such as flex bundle.

Clean-room rule
===============

``msgc`` is written without reference to GNU gettext source code. Its
behaviour is derived from:

* the documented ``.mo`` file format;
* the documented PO file syntax;
* the observed command-line behaviour of the tools;
* the invocations recorded in Curve's build traces.

License
=======

0BSD. See ``COPYING``.
