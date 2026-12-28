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

/* Tests for the C++ API. tinytest's macros are C99-only, so this is a
   plain program: it prints each failed check and exits nonzero if there
   were any. */

#include <cstdio>
#include <cstdlib>

#include <libconfig.h++>

using namespace libconfig;

static int failures = 0;

#define EXPECT(EXPR)                                                    \
  do                                                                    \
  {                                                                     \
    if(!(EXPR))                                                         \
    {                                                                   \
      printf("%s:%d: failed test: %s\n", __FILE__, __LINE__, #EXPR);    \
      ++failures;                                                       \
    }                                                                   \
  }                                                                     \
  while(0)

#define FAIL(MESSAGE)                                                   \
  do                                                                    \
  {                                                                     \
    printf("%s:%d: failed test: %s\n", __FILE__, __LINE__, MESSAGE);    \
    ++failures;                                                         \
  }                                                                     \
  while(0)

/* ------------------------------------------------------------------------- */

static void TimeIntervalSettings()
{
  Config cfg;

  cfg.readString("timeout = 1m30s500ms;\nintervals = [ 1s, 2s ];");

  /* A time interval read from a configuration is typed as one. */
  Setting &timeout = cfg.lookup("timeout");
  EXPECT(timeout.getType() == Setting::TypeTimeInterval);
  EXPECT(timeout.isScalar());
  EXPECT(!timeout.isNumber());

  try
  {
    TimeInterval value = timeout;
    EXPECT(value.seconds == 90);
    EXPECT(value.nanoseconds == 500000000L);
  }
  catch(const SettingTypeException &)
  {
    FAIL("conversion to TimeInterval threw SettingTypeException");
  }

  TimeInterval looked_up(0, 0);
  EXPECT(cfg.lookupValue("timeout", looked_up));
  EXPECT(looked_up.seconds == 90);
  EXPECT(looked_up.nanoseconds == 500000000L);

  looked_up = TimeInterval(0, 0);
  EXPECT(cfg.getRoot().lookupValue("timeout", looked_up));
  EXPECT(looked_up.seconds == 90);

  try
  {
    TimeInterval element = cfg.lookup("intervals")[1];
    EXPECT(element.seconds == 2);
    EXPECT(element.nanoseconds == 0);
  }
  catch(const SettingTypeException &)
  {
    FAIL("conversion of an array element threw SettingTypeException");
  }

  /* An existing time interval can be assigned a new value. */
  try
  {
    timeout = TimeInterval(5, 0);

    TimeInterval value = cfg.lookup("timeout");
    EXPECT(value.seconds == 5);
    EXPECT(value.nanoseconds == 0);
  }
  catch(const SettingTypeException &)
  {
    FAIL("assigning a TimeInterval threw SettingTypeException");
  }

  /* So can one created through the C++ API. */
  try
  {
    Setting &added = cfg.getRoot().add("delay", Setting::TypeTimeInterval);
    EXPECT(added.getType() == Setting::TypeTimeInterval);
    added = TimeInterval(1, 250000000L);

    TimeInterval value = cfg.lookup("delay");
    EXPECT(value.seconds == 1);
    EXPECT(value.nanoseconds == 250000000L);
  }
  catch(const SettingTypeException &)
  {
    FAIL("using an added time interval threw SettingTypeException");
  }

  /* It is still not convertible to or from the other scalar types. */
  bool threw = false;
  try
  {
    int value = timeout;
    (void)value;
  }
  catch(const SettingTypeException &)
  {
    threw = true;
  }
  EXPECT(threw);
}

/* ------------------------------------------------------------------------- */

int main(int argc, char **argv)
{
  (void)argc;
  (void)argv;

  TimeIntervalSettings();

  if(failures)
  {
    printf("%d failed test(s)\n", failures);
    return EXIT_FAILURE;
  }

  printf("C++ tests passed\n");
  return EXIT_SUCCESS;
}
