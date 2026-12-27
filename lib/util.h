/* ----------------------------------------------------------------------------
   libconfig - A library for processing structured configuration files
   Copyright (C) 2005-2026  Mark A Lindner

   This file is part of libconfig.

   This library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public License
   as published by the Free Software Foundation; either version 2.1 of
   the License, or (at your option) any later version.

   This library is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Library General Public
   License along with this library; if not, see
   <http://www.gnu.org/licenses/>.
   ----------------------------------------------------------------------------
*/

#include <string.h>
#include <stdint.h>
#include <sys/types.h>

#define BITS_IN_BYTE 8

extern void libconfig_set_fatal_error_func(void (*func)(const char *));

extern void libconfig_fatal_error(const char *message);

extern void *libconfig_malloc(size_t size);
extern void *libconfig_calloc(size_t nmemb, size_t size);
extern void *libconfig_realloc(void *ptr, size_t size);
extern char *libconfig_strdup(const char *str);

/* A literal string has no escapes, so only a value with no quote and no
   control characters can be written in literal form. */
extern int libconfig_is_literal_representable(const char *str);

/* Overflow-checked size arithmetic for allocations. If the result cannot be
   represented in a size_t, the fatal error handler is called, as for an
   allocation failure. */
extern void *libconfig_reallocarray(void *ptr, size_t nmemb, size_t size);
extern size_t libconfig_size_add(size_t a, size_t b);

#define __new(T) (T *)libconfig_calloc(1, sizeof(T)) /* zeroed */
#define __newa(T, N) (T *)libconfig_calloc((N), sizeof(T)) /* zeroed */
#define __delete(P) free((void *)(P))
#define __zero(P) memset((void *)(P), 0, sizeof(*P))
#define __lengthof(A) (sizeof(A) / sizeof(A[0]))

extern int libconfig_parse_integer(const char *s, int base, long long *val,
                                   int *is_long);

/* Floats in config files always use '.' as the radix character. They are
   converted using a "C" numeric locale object rather than by switching the
   calling thread's locale. The object is NULL on platforms that don't
   support one. */
struct libconfig_locale;

extern struct libconfig_locale *libconfig_locale_create(void);
extern void libconfig_locale_destroy(struct libconfig_locale *loc);

extern double libconfig_parse_double(const char *s,
                                     const struct libconfig_locale *loc);

extern void libconfig_format_double(double val, int precision, int sci_ok,
                                    char *buf, size_t buflen,
                                    const struct libconfig_locale *loc);

extern char *libconfig_format_bin(int64_t val, char *buf);

extern int libconfig_parse_time_interval(const char *s,
					 long long *sec,
					 long *nsec);

extern int libconfig_format_time_interval(long long sec, long nsec,
					  char *buf, size_t buflen);
