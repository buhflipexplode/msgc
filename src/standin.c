/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "standin.h"
#include "util.h"

char *
si_read_file(const char *path, size_t *len)
{
	FILE *f;
	char *data;

	if (strcmp(path, "-") == 0) {
		f = stdin;
	} else {
		f = fopen(path, "rb");
		if (f == NULL)
			die("cannot open '%s' for reading: %s", path,
			    strerror(errno));
	}
	data = read_stream(f, len);
	if (data == NULL)
		die("error reading '%s': %s", path, strerror(errno));
	if (f != stdin)
		fclose(f);
	return data;
}

void
si_write_file(const char *path, const char *data, size_t len)
{
	FILE *f;

	if (strcmp(path, "-") == 0) {
		f = stdout;
	} else {
		f = fopen(path, "wb");
		if (f == NULL)
			die("cannot create output file '%s': %s", path,
			    strerror(errno));
	}
	if (fwrite(data, 1, len, f) != len || fflush(f) != 0)
		die("error writing '%s': %s", path, strerror(errno));
	if (f != stdout && fclose(f) != 0)
		die("error writing '%s': %s", path, strerror(errno));
}

/*
 * "YYYY-MM-DD HH:MM+0000" in UTC.  SOURCE_DATE_EPOCH (seconds since the
 * epoch) is honoured so that builds can be reproducible.
 */
void
si_timestamp(char *out, size_t n)
{
	time_t t = time(NULL);
	const char *e = getenv("SOURCE_DATE_EPOCH");
	struct tm *tm;

	if (e != NULL && *e != '\0') {
		char *end;
		long long v = strtoll(e, &end, 10);

		if (*end == '\0')
			t = (time_t)v;
	}
	tm = gmtime(&t);
	if (tm == NULL || strftime(out, n, "%Y-%m-%d %H:%M+0000", tm) == 0)
		snprintf(out, n, "1970-01-01 00:00+0000");
}
