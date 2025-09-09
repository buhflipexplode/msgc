# SPDX-License-Identifier: 0BSD
#
# Writes a pseudo-random catalog of N entries (awk -v n=N -v seed=S).
# Used by the differential tests: the same file goes to both msgfmt
# implementations, so the awk's random numbers need not be portable.
function word(   i, k, s, c) {
	k = 1 + int(rand() * 12)
	s = ""
	for (i = 0; i < k; i++) {
		c = int(rand() * 40)
		if (c < 26)
			s = s sprintf("%c", 97 + c)
		else if (c < 30)
			s = s " "
		else if (c < 33)
			s = s "\\303\\251"
		else if (c < 35)
			s = s "\\342\\202\\254"
		else if (c < 37)
			s = s "%d"
		else if (c < 38)
			s = s "\\n"
		else if (c < 39)
			s = s "A"
		else
			s = s "Z"
	}
	return s
}
BEGIN {
	srand(seed)
	printf "msgid \"\"\nmsgstr \"\"\n"
	printf "\"Project-Id-Version: gen 1\\n\"\n"
	printf "\"Content-Type: text/plain; charset=UTF-8\\n\"\n"
	printf "\"Plural-Forms: nplurals=2; plural=(n != 1);\\n\"\n\n"
	for (i = 1; i <= n; i++) {
		kind = int(rand() * 12)
		id = word() "-" i
		tr = word()
		if (kind == 6) {
			printf "msgctxt \"%s\"\n", word()
			printf "msgid \"%s\"\nmsgstr \"%s\"\n\n", id, tr
		} else if (kind == 7) {
			printf "msgid \"%s\"\nmsgid_plural \"%ss\"\n", id, id
			printf "msgstr[0] \"%s\"\nmsgstr[1] \"%ss\"\n\n", tr, tr
		} else if (kind == 8) {
			printf "#, fuzzy\nmsgid \"%s\"\nmsgstr \"%s\"\n\n", id, tr
		} else if (kind == 9) {
			printf "msgid \"%s\"\nmsgstr \"\"\n\n", id
		} else if (kind == 10) {
			printf "#, c-format\nmsgid \"%s %%d\"\nmsgstr \"%s %%d\"\n\n", id, tr
		} else {
			printf "msgid \"%s\"\nmsgstr \"%s\"\n\n", id, tr
		}
	}
}
