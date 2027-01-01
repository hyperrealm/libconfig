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
#include <string>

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

static void StringLookups()
{
  Config cfg;

  cfg.readString("name = \"libconfig\";\ngroup = { inner = \"value\"; };");

  std::string value;
  EXPECT(cfg.lookupValue("name", value));
  EXPECT(value == "libconfig");

  value.clear();
  EXPECT(cfg.lookupValue("group.inner", value));
  EXPECT(value == "value");

  value.clear();
  EXPECT(cfg.lookup("group").lookupValue("inner", value));
  EXPECT(value == "value");

  /* A missing setting or one of another type is not a match. */
  value = "unchanged";
  EXPECT(!cfg.lookupValue("missing", value));
  EXPECT(!cfg.lookup("group").lookupValue("missing", value));
  EXPECT(!cfg.lookupValue("group", value));
  EXPECT(value == "unchanged");

  /* A string setting that has not been given a value reads as empty. */
  cfg.getRoot().add("unset", Setting::TypeString);
  value = "unchanged";
  EXPECT(cfg.lookupValue("unset", value));
  EXPECT(value.empty());

  const char *cvalue = NULL;
  EXPECT(cfg.lookupValue("name", cvalue));
  EXPECT(cvalue != NULL && std::string(cvalue) == "libconfig");
}

static void AddTimeIntervalsToArray()
{
  Config cfg;

  /* A time interval can start a new, empty array, like other scalars. */
  Setting &array = cfg.getRoot().add("intervals", Setting::TypeArray);
  try
  {
    Setting &first = array.add(Setting::TypeTimeInterval);
    EXPECT(first.getType() == Setting::TypeTimeInterval);

    TimeInterval value = first;
    EXPECT(value.seconds == 0);
    EXPECT(value.nanoseconds == 0);

    first = TimeInterval(90, 0);
    array.add(Setting::TypeTimeInterval) = TimeInterval(1, 500000000L);
  }
  catch(const SettingTypeException &)
  {
    FAIL("adding a time interval to an empty array threw SettingTypeException");
  }

  EXPECT(array.getLength() == 2);
  if(array.getLength() == 2)
  {
    TimeInterval second = array[1];
    EXPECT(second.seconds == 1);
    EXPECT(second.nanoseconds == 500000000L);
  }

  /* The array still only takes elements of its type. */
  bool threw = false;
  try
  {
    array.add(Setting::TypeInt);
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
  StringLookups();
  AddTimeIntervalsToArray();

  if(failures)
  {
    printf("%d failed test(s)\n", failures);
    return EXIT_FAILURE;
  }

  printf("C++ tests passed\n");
  return EXIT_SUCCESS;
}
