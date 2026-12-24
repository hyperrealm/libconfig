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

#ifdef HAVE_CONFIG_H
#include "ac_config.h"
#endif

#ifndef _GNU_SOURCE
#define _GNU_SOURCE /* for strtod_l() in glibc */
#endif

#include "util.h"
#include "wincompat.h"

#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(HAVE_XLOCALE_H) || defined(__APPLE__)
#include <xlocale.h>
#endif

#if defined(LIBCONFIG_WINDOWS_OS) && !defined(LIBCONFIG_MINGW_OS)

#define LIBCONFIG_HAVE_C_LOCALE

struct libconfig_locale
{
  _locale_t numeric;
};

#elif defined(__APPLE__) \
  || ((defined HAVE_NEWLOCALE) && (defined HAVE_FREELOCALE) \
      && (defined HAVE_STRTOD_L))

#define LIBCONFIG_HAVE_C_LOCALE

struct libconfig_locale
{
  locale_t numeric;
};

#endif

/* ------------------------------------------------------------------------- */

static const char *const __time_interval_units[] = {
  "d", "h", "m", "s", "ms", "us", "ns"
};

static const int __time_interval_subsec_start_index = 4;

static const uint64_t __time_interval_scales[] = {
      86400ULL, /* d  (in s)  */
       3600ULL, /* h  (in s)  */
         60ULL, /* m  (in s)  */
          1ULL, /* s  (in s)  */
    1000000ULL, /* ms (in ns) */
       1000ULL, /* us (in ns) */
          1ULL  /* ns (in ns) */
};

/* ------------------------------------------------------------------------- */

static int __add_int64_checked(int64_t a, int64_t b, int64_t *out)
{
  if(a > INT64_MAX - b)
    return(0);

  *out = a + b;
  return(1);
}

static int __mul_int64_checked(int64_t a, int64_t b, int64_t *out)
{
  if((b != 0) && (a > (INT64_MAX / b)))
    return(0);

  *out = a * b;
  return(1);
}

/* ------------------------------------------------------------------------- */

void libconfig_fatal_error_handler(const char *message)
{
  if(posix_write(STDERR_FILENO, (const void *)message, strlen(message))) {}
  abort();
}

/* ------------------------------------------------------------------------- */

static void (*__libconfig_fatal_error_func)(const char *) =
  libconfig_fatal_error_handler;

static const char *__libconfig_malloc_failure_message =
  "\alibconfig: memory allocation failure\n";

/* ------------------------------------------------------------------------- */

void libconfig_set_fatal_error_func(void (*func)(const char *))
{
  __libconfig_fatal_error_func = (func ? func
                                  : libconfig_fatal_error_handler);
}

/* ------------------------------------------------------------------------- */

void libconfig_fatal_error(const char *message)
{
  __libconfig_fatal_error_func(message);
}

/* ------------------------------------------------------------------------- */

void *libconfig_malloc(size_t size)
{
  void *ptr = malloc(size);
  if(!ptr)
    libconfig_fatal_error(__libconfig_malloc_failure_message);

  return(ptr);
}

/* ------------------------------------------------------------------------- */

void *libconfig_calloc(size_t nmemb, size_t size)
{
  void *ptr = calloc(nmemb, size);
  if(!ptr)
    libconfig_fatal_error(__libconfig_malloc_failure_message);

  return(ptr);
}

/* ------------------------------------------------------------------------- */

void *libconfig_realloc(void *ptr, size_t size)
{
  ptr = realloc(ptr, size);
  if(!ptr)
    libconfig_fatal_error(__libconfig_malloc_failure_message);

  return(ptr);
}

/* ------------------------------------------------------------------------- */

char *libconfig_strdup(const char *str)
{
  char *copy = NULL;

  if(str)
  {
    copy = strdup(str);
    if(!copy)
      libconfig_fatal_error(__libconfig_malloc_failure_message);
  }

  return(copy);
}

/* ------------------------------------------------------------------------- */

int libconfig_is_literal_representable(const char *str)
{
  if(!str)
    return(0);

  for(const char *p = str; *p; ++p)
  {
    if(iscntrl((unsigned char)*p) || (*p == '\''))
      return(0);
  }

  return(1);
}

/* ------------------------------------------------------------------------- */

void *libconfig_reallocarray(void *ptr, size_t nmemb, size_t size)
{
  if(size && (nmemb > (SIZE_MAX / size)))
  {
    libconfig_fatal_error(__libconfig_malloc_failure_message);
    return(NULL);
  }

  return(libconfig_realloc(ptr, nmemb * size));
}

/* ------------------------------------------------------------------------- */

size_t libconfig_size_add(size_t a, size_t b)
{
  if(a > (SIZE_MAX - b))
  {
    libconfig_fatal_error(__libconfig_malloc_failure_message);
    return(SIZE_MAX); /* no allocation of this size can succeed */
  }

  return(a + b);
}

/* ------------------------------------------------------------------------- */

/* Returns 1 on success, 0 on failure. Sets is_long to 1 if value is a
   64-bit int, otherwise to 0.
*/

int libconfig_parse_integer(const char *s, int base, long long *val,
                            int *is_long)
{
  char *endptr;
  int errsave = errno;
  int has_long_suffix = 0;
  int fits_u32 = 0;

  errno = 0;

  if(base == 10)
  {
    *val = strtoll(s, &endptr, base);
  }
  else
  {
    unsigned long long uval = strtoull(s, &endptr, base);
    int64_t s64;

    if (errno)
    {
      errno = errsave;
      return 0; /* parse error */
    }

    /* Reinterpret parsed unsigned 64-bit bits as signed 64-bit. */
    memcpy(&s64, &uval, sizeof(s64));

    fits_u32 = (uval <= UINT32_MAX);

    if((*endptr != 'L') && fits_u32)
      *val = (long long)(int32_t)(uint32_t)uval;
    else
      *val = (long long)s64;
  }

  /* Consume trailing L's first so *is_long reflects both range and suffix. */
  while(!errno && *endptr == 'L')
  {
    has_long_suffix = 1;
    ++endptr;
  }

  if(*endptr || errno)
  {
    errno = errsave;
    return 0; /* parse error */
  }

  if(base == 10)
    *is_long = has_long_suffix || (*val < INT32_MIN) || (*val > INT32_MAX);
  else
    *is_long = has_long_suffix || !fits_u32;

  errno = errsave;
  return 1;
}

/* ------------------------------------------------------------------------- */

struct libconfig_locale *libconfig_locale_create(void)
{
#ifdef LIBCONFIG_HAVE_C_LOCALE

  struct libconfig_locale *loc = __new(struct libconfig_locale);

#if defined(LIBCONFIG_WINDOWS_OS) && !defined(LIBCONFIG_MINGW_OS)
  loc->numeric = _create_locale(LC_NUMERIC, "C");
#else
  loc->numeric = newlocale(LC_NUMERIC_MASK, "C", (locale_t)0);
#endif

  /* The "C" locale always exists, so this can only fail for lack of
     memory. */
  if(!loc->numeric)
    libconfig_fatal_error(__libconfig_malloc_failure_message);

  return(loc);

#else

  return(NULL);

#endif
}

/* ------------------------------------------------------------------------- */

void libconfig_locale_destroy(struct libconfig_locale *loc)
{
#ifdef LIBCONFIG_HAVE_C_LOCALE

  if(!loc)
    return;

#if defined(LIBCONFIG_WINDOWS_OS) && !defined(LIBCONFIG_MINGW_OS)
  _free_locale(loc->numeric);
#else
  freelocale(loc->numeric);
#endif

  __delete(loc);

#endif
}

/* ------------------------------------------------------------------------- */

double libconfig_parse_double(const char *s,
                              const struct libconfig_locale *loc)
{
#ifdef LIBCONFIG_HAVE_C_LOCALE
  double val = strtod_l(s, NULL, loc->numeric);
#else
  double val = strtod(s, NULL);
#endif

  /* A literal too large for a double converts to infinity, which the
     grammar has no syntax for, so config_write() would emit a value that no
     longer parses. Keep the nearest representable value instead. */
  if(val > DBL_MAX)
    val = DBL_MAX;
  else if(val < -DBL_MAX)
    val = -DBL_MAX;

  return(val);
}

/* ------------------------------------------------------------------------- */

void libconfig_format_double(double val, int precision, int sci_ok, char *buf,
                             size_t buflen, const struct libconfig_locale *loc)
{
  const char *fmt = sci_ok ? "%.*g" : "%.*f";
  char *p, *q;

#if defined(LIBCONFIG_WINDOWS_OS) && !defined(LIBCONFIG_MINGW_OS)

  /* Unlike snprintf(), this doesn't terminate a truncated string. */
  _snprintf_l(buf, buflen - 3, fmt, loc->numeric, precision, val);
  buf[buflen - 4] = '\0';

#elif defined(__APPLE__)

  snprintf_l(buf, buflen - 3, loc->numeric, fmt, precision, val);

#else

  /* No snprintf_l(), so replace the current locale's radix character. */
  snprintf(buf, buflen - 3, fmt, precision, val);

  {
    const char *radix = localeconv()->decimal_point;

    if(radix && *radix && strcmp(radix, ".") && (p = strstr(buf, radix)))
    {
      size_t len = strlen(radix);

      *p = '.';
      if(len > 1)
        memmove(p + 1, p + len, strlen(p + len) + 1);
    }
  }

#endif

  /* Check for exponent. */
  p = strchr(buf, 'e');
  if(p) return;

  /* Check for decimal point. */
  p = strchr(buf, '.');
  if(!p)
  {
    /* No decimal point. Add trailing ".0". */
    strcat(buf, ".0");
  }
  else
  {
    /* Remove any excess trailing 0's after decimal point. */
    for(q = buf + strlen(buf) - 1; q > p + 1; --q)
    {
      if(*q == '0')
        *q = '\0';
      else
        break;
    }
  }
}

/* ------------------------------------------------------------------------- */

/* buf must be at least 65 bytes. Return value is pointer to most significant
   nonzero bit, or pointer to the least significant zero bit if value is 0. */

char *libconfig_format_bin(int64_t val, char *buf)
{
  static const int num_bits = sizeof(val) * BITS_IN_BYTE;
  char *p = buf + num_bits;
  char *first_bit = NULL;

  *p = '\0';

  for(int i = 0; i < num_bits; ++i)
  {
    int x = val & 1;
    val >>= 1;
    *(--p) = '0' + x;
    if(!first_bit || x) first_bit = p;
  }

  return(first_bit);
}

/* ------------------------------------------------------------------------- */

int libconfig_parse_time_interval(const char *s, long long *sec, long *nsec)
{
  const char *p = s;
  const char *const *next_unit = __time_interval_units;
  const char *const *const end_units = (__time_interval_units
					+ __lengthof(__time_interval_units));
  int64_t total_sec = 0;
  int64_t total_nsec = 0, val, scaled;
  char *end;
  unsigned long long raw_val;
  
  if(!s || !isdigit((char)*s))
    return(0);

  while(*p)
  {
    const char *unit_str;
    size_t ulen, idx;
    const char *const *matched = NULL;

    if(!isdigit((char)*p) || (next_unit >= end_units))
      return(0);

    errno = 0;
    end = NULL;
    raw_val = strtoull(p, &end, 10);
    if((errno == ERANGE) || (p == end) || (raw_val > INT64_MAX))
      return(0);
      
    val = (int64_t)raw_val;

    unit_str = end;
    while(isalpha((char)*end))
      ++end;

    ulen = (size_t)(end - unit_str);
    if(ulen == 0)
      return(0);

    for(const char *const *u = next_unit; u < end_units; ++u)
    {
      if ((strlen(*u) == ulen) && !memcmp(*u, unit_str, ulen))
      {
	matched = u;
	break;
      }
    }
    if(!matched)
      return(0);

    idx = (size_t)(matched - __time_interval_units);
    next_unit = matched + 1;

    scaled = 0;
    if(!__mul_int64_checked(val, __time_interval_scales[idx], &scaled))
      return(0);

    if(idx >= __time_interval_subsec_start_index)
    {
      int64_t extra_sec = scaled / 1000000000ULL;
      int64_t rem_nsec  = scaled % 1000000000ULL;

      if(!__add_int64_checked(total_sec, extra_sec, &total_sec))
	return(0);

      total_nsec += rem_nsec;
      if(total_nsec >= 1000000000LL)
      {
	if(!__add_int64_checked(total_sec, 1ULL, &total_sec))
	  return(0);

	total_nsec -= 1000000000LL;
      }
    }
    else
    {
      if(!__add_int64_checked(total_sec, scaled, &total_sec))
	return(0);
    }
	
    p = end;
  }

  *sec = total_sec;
  *nsec = (int32_t)total_nsec;
  return(1);
}

/* ------------------------------------------------------------------------- */

int libconfig_format_time_interval(long long sec, long nsec,
				   char *buf, size_t buflen)
{
  int total = 0;
  int64_t rem[2];
  
  /* config_setting_set_time_interval() stores the value as given, so a
     negative or unnormalized interval can reach here. Reject it without
     overflowing, and always leave buf NUL-terminated: the caller in
     config_write() fputs() buf without checking the return value, so
     returning -1 with buf untouched would print uninitialized memory. */
  if((sec < 0) || (nsec < 0) ||
     (sec > (INT64_MAX - (nsec / 1000000000L))))
  {
    if(buf && (buflen > 0))
      buf[0] = '\0';
    return(-1);
  }

  /* Normalize components */
  rem[0] = sec + (nsec / 1000000000U);
  rem[1] = nsec % 1000000000U;
  
  if((rem[0] == 0) && (rem[1] == 0))
    return snprintf(buf, buflen, "0s");

  for(size_t i = 0; i < __lengthof(__time_interval_units); ++i)
  {
    size_t bucket = (i >= __time_interval_subsec_start_index) ? 1 : 0;
    uint64_t count = rem[bucket] / __time_interval_scales[i];
    rem[bucket] %= __time_interval_scales[i];

    if(count > 0)
    {
      size_t avail = ((buflen > (size_t)total)
		      ? (buflen - (size_t)total)
		      : 0);
      int n = snprintf(buf ? (buf + total) : NULL, avail,
		       "%lld%s", (long long)count,
		       __time_interval_units[i]);
      if(n < 0)
	return(-1);

      total += n;
    }
  }

  return(total);
}

/* ------------------------------------------------------------------------- */
