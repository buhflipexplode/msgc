/* SPDX-License-Identifier: 0BSD */
#ifndef MSGC_PLURAL_H
#define MSGC_PLURAL_H

/*
 * Plural-Forms expression evaluator (the C subset used by libintl:
 * n, decimal numbers, ! * / % + - < > <= >= == != && || ?: and parentheses).
 */

/* Returns 1 if EXPR is a syntactically valid expression, else 0. */
int plural_valid(const char *expr);

/*
 * Evaluates EXPR for N.  Returns 0 on success and stores the value in
 * *RES; returns -1 on a syntax error or division by zero.
 */
int plural_eval(const char *expr, unsigned long n, unsigned long *res);

#endif
