/* SPDX-License-Identifier: 0BSD */
#ifndef MSGC_STANDIN_H
#define MSGC_STANDIN_H

#include <stddef.h>
#include <stdio.h>

struct buf;

/* Reads a whole file ("-" is standard input); fatal on I/O errors. */
char *si_read_file(const char *path, size_t *len);

/*
 * Writes LEN bytes to PATH ("-" is standard output); fatal on I/O errors.
 * Missing parent directories are not created.
 */
void si_write_file(const char *path, const char *data, size_t len);

/* Appends the "Language: ..." style header used by xgettext and msginit. */
void si_timestamp(char *out, size_t n);

#endif
