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

#include <limits.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef __APPLE__
#include <xlocale.h>
#endif

#ifdef _MSC_VER
#define snprintf _snprintf
#endif

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include <libconfig.h>
#include <tinytest.h>

/* ------------------------------------------------------------------------- */

static void parse_and_compare(const char *input_file, const char *output_file)
{
  config_t cfg;
  int ok;

  config_init(&cfg);
  config_set_include_dir(&cfg, "./testdata");

  ok = config_read_file(&cfg, input_file);
  if(!ok)
  {
    printf("error: %s:%d\n", config_error_text(&cfg),
           config_error_line(&cfg));
  }
  TT_ASSERT_TRUE(ok);

  remove("temp.cfg");
  TT_ASSERT_TRUE(config_write_file(&cfg, "temp.cfg"));

  TT_ASSERT_TXTFILE_EQ("temp.cfg", output_file);
  remove("temp.cfg");

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

static void parse_file_and_compare_error(const char *input_file,
                                         const char *parse_error)
{
  config_t cfg;
  char actual_error[256];
  char expected_error[256];

  config_init(&cfg);
  TT_ASSERT_FALSE(config_read_file(&cfg, input_file));

  snprintf(expected_error, sizeof(expected_error), "%s:%s",
           input_file, parse_error);

  snprintf(actual_error, sizeof(actual_error), "%s:%d %s\n",
           config_error_file(&cfg), config_error_line(&cfg),
           config_error_text(&cfg));

  config_destroy(&cfg);

  TT_ASSERT_STR_EQ(actual_error, expected_error);
}

/* ------------------------------------------------------------------------- */

static void parse_string_and_compare_error(const char *input_text,
                                           const char *parse_error)
{
  config_t cfg;
  char actual_error[256];
  char expected_error[256];

  config_init(&cfg);
  TT_ASSERT_FALSE(config_read_string(&cfg, input_text));

  snprintf(expected_error, sizeof(expected_error), "(null):%s", parse_error);

  snprintf(actual_error, sizeof(actual_error), "%s:%d %s\n",
           config_error_file(&cfg), config_error_line(&cfg),
           config_error_text(&cfg));

  config_destroy(&cfg);

  TT_ASSERT_STR_EQ(actual_error, expected_error);
}

/* ------------------------------------------------------------------------- */

static const char *read_file_to_string(const char *file)
{
  struct stat stbuf;
  FILE *fp;
  int size;
  char *buf;
  size_t r;

  TT_ASSERT_INT_EQ(0, stat(file, &stbuf));

  size = stbuf.st_size;
  buf = (char *)malloc(size + 1);
  TT_ASSERT_PTR_NOTNULL(buf);

  fp = fopen(file, "rb");
  TT_ASSERT_PTR_NOTNULL(fp);

  r = fread(buf, 1, size, fp);
  fclose(fp);

  TT_ASSERT_INT_EQ(size, r);

  *(buf + size) = 0;
  return(buf);
}

/* ------------------------------------------------------------------------- */

TT_TEST(ParsingAndFormatting)
{
  int i;

  for(i = 0;; ++i)
  {
    char input_file[128], output_file[128];
    sprintf(input_file, "testdata/input_%d.cfg", i);
    sprintf(output_file, "testdata/output_%d.cfg", i);
    printf("parsing %s\n", input_file);

    if(!tt_file_exists(input_file) || !tt_file_exists(output_file))
      break;

    parse_and_compare(input_file, output_file);
  }
}

/* ------------------------------------------------------------------------- */

TT_TEST(ParseInvalidFiles)
{
  int i;

  for(i = 0;; ++i)
  {
    char input_file[128], error_file[128];
    char error_text[128];
    FILE *fp;

    sprintf(input_file, "testdata/bad_input_%d.cfg", i);
    sprintf(error_file, "testdata/parse_error_%d.txt", i);

    if(!tt_file_exists(input_file) || !tt_file_exists(error_file))
      break;

    fp = fopen(error_file, "rt");
    TT_ASSERT_PTR_NOTNULL(fp);
    TT_ASSERT_PTR_NOTNULL(fgets(error_text, sizeof(error_text), fp));
    fclose(fp);

    parse_file_and_compare_error(input_file, error_text);
  }
}

/* ------------------------------------------------------------------------- */

TT_TEST(ParseInvalidStrings)
{
  int i;

  for(i = 0;; ++i)
  {
    char input_file[128], error_file[128];
    const char *input_text;
    char error_text[128];
    FILE *fp;

    sprintf(input_file, "testdata/bad_input_%d.cfg", i);
    sprintf(error_file, "testdata/parse_error_%d.txt", i);

    if(!tt_file_exists(input_file) || !tt_file_exists(error_file))
      break;

    input_text = read_file_to_string(input_file);

    fp = fopen(error_file, "rt");
    TT_ASSERT_PTR_NOTNULL(fp);
    TT_ASSERT_PTR_NOTNULL(fgets(error_text, sizeof(error_text), fp));
    fclose(fp);

    parse_string_and_compare_error(input_text, error_text);

    free((void *)input_text);
  }
}

/* ------------------------------------------------------------------------- */

TT_TEST(BigInt1)
{
  char *buf;
  config_t cfg;
  int rc;
  int ival;
  long long llval;

  buf = "someint=5;";

  config_init(&cfg);
  rc = config_read_string(&cfg, buf);
  TT_ASSERT_TRUE(rc);

  rc = config_lookup_int(&cfg, "someint", &ival);
  TT_ASSERT_TRUE(rc);
  TT_ASSERT_INT_EQ(ival, 5);

  rc = config_lookup_int64(&cfg, "someint", &llval);
  TT_ASSERT_TRUE(rc);
  TT_ASSERT_INT_EQ(llval, 5);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(BigInt2)
{
  char *buf;
  config_t cfg;
  int rc;
  int ival = 123;
  long long llval;

  buf = "someint=8589934592;"; /* 2^33 */

  config_init(&cfg);
  rc = config_read_string(&cfg, buf);
  TT_ASSERT_TRUE(rc);

  /* Should fail because value was parsed as an int64. */
  rc = config_lookup_int(&cfg, "someint", &ival);
  TT_ASSERT_FALSE(rc);
  TT_ASSERT_INT_EQ(ival, 123);

  rc = config_lookup_int64(&cfg, "someint", &llval);
  TT_ASSERT_TRUE(rc);
  TT_ASSERT_INT64_EQ(llval, 8589934592LL);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(BigInt3)
{
  char *buf;
  config_t cfg;
  int rc;
  int ival = 123;
  long long llval;

  buf = "someint=-8589934592;"; /* -2^33 */

  config_init(&cfg);
  rc = config_read_string(&cfg, buf);
  TT_ASSERT_TRUE(rc);

  /* Should fail because value was parsed as an int64. */
  rc = config_lookup_int(&cfg, "someint", &ival);
  TT_ASSERT_FALSE(rc);
  TT_ASSERT_INT_EQ(ival, 123);

  rc = config_lookup_int64(&cfg, "someint", &llval);
  TT_ASSERT_TRUE(rc);
  TT_ASSERT_INT64_EQ(llval, -8589934592LL);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(BigInt4)
{
  char *buf;
  config_t cfg;
  int rc;
  int ival = 123;
  long long llval;

  buf = "someint=2147483647;";  /* 2^31-1 */

  config_init(&cfg);
  rc = config_read_string(&cfg, buf);
  TT_ASSERT_TRUE(rc);

  rc = config_lookup_int(&cfg, "someint", &ival);
  TT_ASSERT_TRUE(rc);
  TT_ASSERT_INT_EQ(ival, 2147483647);

  rc = config_lookup_int64(&cfg, "someint", &llval);
  TT_ASSERT_TRUE(rc);
  TT_ASSERT_INT64_EQ(llval, 2147483647LL);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(BigInt5)
{
  char *buf;
  config_t cfg;
  int rc;
  int ival = 123;
  long long llval;

  buf = "someint=2147483648;"; /* 2^31 */

  config_init(&cfg);
  rc = config_read_string(&cfg, buf);
  TT_ASSERT_TRUE(rc);

  /* Should fail because value was parsed as an int64. */
  rc = config_lookup_int(&cfg, "someint", &ival);
  TT_ASSERT_FALSE(rc);
  TT_ASSERT_INT_EQ(ival, 123);

  rc = config_lookup_int64(&cfg, "someint", &llval);
  TT_ASSERT_TRUE(rc);
  TT_ASSERT_INT64_EQ(llval, 2147483648LL);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(BigInt6)
{
  char *buf;
  config_t cfg;
  int rc;
  int ival;
  long long llval;

  buf = "someint=-2147483648;"; /* -2^31 */

  config_init(&cfg);
  rc = config_read_string(&cfg, buf);
  TT_ASSERT_TRUE(rc);

  rc = config_lookup_int(&cfg, "someint", &ival);
  TT_ASSERT_TRUE(rc);
  TT_ASSERT_INT_EQ(ival, -2147483648LL);

  rc = config_lookup_int64(&cfg, "someint", &llval);
  TT_ASSERT_TRUE(rc);
  TT_ASSERT_INT64_EQ(llval, -2147483648LL);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(BigInt7)
{
  char *buf;
  config_t cfg;
  int rc;
  int ival = 123;
  long long llval;

  buf = "someint=-2147483649;"; /* -2^31-1 */

  config_init(&cfg);
  rc = config_read_string(&cfg, buf);
  TT_ASSERT_TRUE(rc);

  /* Should fail because value was parsed as an int64. */
  rc = config_lookup_int(&cfg, "someint", &ival);
  TT_ASSERT_FALSE(rc);
  TT_ASSERT_INT_EQ(ival, 123);

  rc = config_lookup_int64(&cfg, "someint", &llval);
  TT_ASSERT_TRUE(rc);
  TT_ASSERT_INT64_EQ(llval, -2147483649LL);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(RemoveSetting)
{
  char *buf;
  config_t cfg;
  int rc;
  config_setting_t* rootSetting;

  buf = "a:{b:3;c:4;} books=({title=\"a\";},{title=\"b\";});"
        " arr=[10,20,30];";

  config_init(&cfg);
  rc = config_read_string(&cfg, buf);
  TT_ASSERT_TRUE(rc);

  rootSetting = config_root_setting(&cfg);
  rc = config_setting_remove(rootSetting, "a.c");
  TT_ASSERT_TRUE(rc);

  /* a and a.b are found */
  rootSetting = config_lookup(&cfg, "a");
  TT_EXPECT_PTR_NOTNULL(rootSetting);
  rootSetting = config_lookup(&cfg, "a.b");
  TT_EXPECT_PTR_NOTNULL(rootSetting);
  rootSetting = config_lookup(&cfg, "a.c");
  TT_EXPECT_PTR_NULL(rootSetting);

  /* Paths ending in an index remove the list/array element they name. */
  rootSetting = config_root_setting(&cfg);
  rc = config_setting_remove(rootSetting, "books.[1]");
  TT_ASSERT_TRUE(rc);
  TT_ASSERT_INT_EQ(1, config_setting_length(config_lookup(&cfg, "books")));
  TT_EXPECT_PTR_NULL(config_lookup(&cfg, "books.[1]"));

  rc = config_setting_remove(rootSetting, "arr.[0]");
  TT_ASSERT_TRUE(rc);
  TT_ASSERT_INT_EQ(2, config_setting_length(config_lookup(&cfg, "arr")));
  TT_ASSERT_INT_EQ(20,
                   config_setting_get_int_elem(config_lookup(&cfg, "arr"), 0));

  rc = config_setting_remove(rootSetting, "arr.[9]");
  TT_ASSERT_FALSE(rc);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(ListGrowAndRemove)
{
  config_t cfg;
  config_setting_t *array, *group, *setting;
  char name[16];
  int i, expected;

  config_init(&cfg);
  array = config_setting_add(config_root_setting(&cfg), "array",
                             CONFIG_TYPE_ARRAY);
  group = config_setting_add(config_root_setting(&cfg), "group",
                             CONFIG_TYPE_GROUP);
  TT_ASSERT_PTR_NOTNULL(array);
  TT_ASSERT_PTR_NOTNULL(group);

  /* Grow well past the list allocation chunk size. */
  for(i = 0; i < 200; ++i)
  {
    TT_ASSERT_PTR_NOTNULL(config_setting_set_int_elem(array, -1, i));

    snprintf(name, sizeof(name), "s%d", i);
    setting = config_setting_add(group, name, CONFIG_TYPE_INT);
    TT_ASSERT_PTR_NOTNULL(setting);
    TT_ASSERT_TRUE(config_setting_set_int(setting, i));
  }
  TT_ASSERT_INT_EQ(200, config_setting_length(array));
  TT_ASSERT_INT_EQ(200, config_setting_length(group));

  /* Remove the last, first and a middle element. */
  TT_ASSERT_TRUE(config_setting_remove_elem(array, 199));
  TT_ASSERT_TRUE(config_setting_remove_elem(array, 0));
  TT_ASSERT_TRUE(config_setting_remove_elem(array, 99));
  TT_ASSERT_FALSE(config_setting_remove_elem(array, 197));

  TT_ASSERT_TRUE(config_setting_remove(group, "s199"));
  TT_ASSERT_TRUE(config_setting_remove(group, "s0"));
  TT_ASSERT_TRUE(config_setting_remove(group, "s100"));
  TT_ASSERT_FALSE(config_setting_remove(group, "s100"));

  /* Remaining elements are 1..99 and 101..198, in order. */
  TT_ASSERT_INT_EQ(197, config_setting_length(array));
  TT_ASSERT_INT_EQ(197, config_setting_length(group));
  for(i = 0; i < 197; ++i)
  {
    expected = (i < 99) ? i + 1 : i + 2;
    TT_EXPECT_INT_EQ(expected, config_setting_get_int_elem(array, i));

    setting = config_setting_get_elem(group, i);
    TT_ASSERT_PTR_NOTNULL(setting);
    snprintf(name, sizeof(name), "s%d", expected);
    TT_EXPECT_STR_EQ(name, config_setting_name(setting));
    TT_EXPECT_INT_EQ(expected, config_setting_get_int(setting));
  }

  /* Written output reads back the same. */
  remove("temp.cfg");
  TT_ASSERT_TRUE(config_write_file(&cfg, "temp.cfg"));
  config_destroy(&cfg);

  config_init(&cfg);
  TT_ASSERT_TRUE(config_read_file(&cfg, "temp.cfg"));
  remove("temp.cfg");
  array = config_lookup(&cfg, "array");
  group = config_lookup(&cfg, "group");
  TT_ASSERT_PTR_NOTNULL(array);
  TT_ASSERT_PTR_NOTNULL(group);
  TT_ASSERT_INT_EQ(197, config_setting_length(array));
  TT_ASSERT_INT_EQ(197, config_setting_length(group));
  TT_EXPECT_INT_EQ(99, config_setting_get_int_elem(array, 98));
  TT_EXPECT_INT_EQ(101, config_setting_get_int_elem(array, 99));
  TT_EXPECT_INT_EQ(198, config_setting_get_int_elem(array, 196));
  TT_EXPECT_STR_EQ("s101", config_setting_name(config_setting_get_elem(group,
                                                                     99)));

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(ListRegrowAfterRemovals)
{
  config_t cfg;
  config_setting_t *array, *list, *group, *setting;
  char name[16];
  int i;

  config_init(&cfg);
  array = config_setting_add(config_root_setting(&cfg), "array",
                             CONFIG_TYPE_ARRAY);
  list = config_setting_add(config_root_setting(&cfg), "list",
                            CONFIG_TYPE_LIST);
  group = config_setting_add(config_root_setting(&cfg), "group",
                             CONFIG_TYPE_GROUP);
  TT_ASSERT_PTR_NOTNULL(array);
  TT_ASSERT_PTR_NOTNULL(list);
  TT_ASSERT_PTR_NOTNULL(group);

  /* Grow past several allocation boundaries. */
  for(i = 0; i < 300; ++i)
  {
    TT_ASSERT_PTR_NOTNULL(config_setting_set_int_elem(array, -1, i));
    TT_ASSERT_PTR_NOTNULL(config_setting_set_int_elem(list, -1, i));

    snprintf(name, sizeof(name), "s%d", i);
    setting = config_setting_add(group, name, CONFIG_TYPE_INT);
    TT_ASSERT_PTR_NOTNULL(setting);
    TT_ASSERT_TRUE(config_setting_set_int(setting, i));
  }

  /* Shrink back below those boundaries. The element storage is not
     reallocated on removal, so the capacity has to stay consistent with the
     shortened length. */
  for(i = 0; i < 280; ++i)
  {
    TT_ASSERT_TRUE(config_setting_remove_elem(array, 0));
    TT_ASSERT_TRUE(config_setting_remove_elem(list, 0));

    snprintf(name, sizeof(name), "s%d", i);
    TT_ASSERT_TRUE(config_setting_remove(group, name));
  }
  TT_ASSERT_INT_EQ(20, config_setting_length(array));
  TT_ASSERT_INT_EQ(20, config_setting_length(list));
  TT_ASSERT_INT_EQ(20, config_setting_length(group));

  /* Grow past them again. */
  for(i = 300; i < 600; ++i)
  {
    TT_ASSERT_PTR_NOTNULL(config_setting_set_int_elem(array, -1, i));
    TT_ASSERT_PTR_NOTNULL(config_setting_set_int_elem(list, -1, i));

    snprintf(name, sizeof(name), "s%d", i);
    setting = config_setting_add(group, name, CONFIG_TYPE_INT);
    TT_ASSERT_PTR_NOTNULL(setting);
    TT_ASSERT_TRUE(config_setting_set_int(setting, i));
  }
  TT_ASSERT_INT_EQ(320, config_setting_length(array));
  TT_ASSERT_INT_EQ(320, config_setting_length(list));
  TT_ASSERT_INT_EQ(320, config_setting_length(group));

  /* Every surviving element is still readable and in order: 280..599. */
  for(i = 0; i < 320; ++i)
  {
    TT_EXPECT_INT_EQ(280 + i, config_setting_get_int_elem(array, i));
    TT_EXPECT_INT_EQ(280 + i, config_setting_get_int_elem(list, i));

    setting = config_setting_get_elem(group, i);
    TT_ASSERT_PTR_NOTNULL(setting);
    snprintf(name, sizeof(name), "s%d", 280 + i);
    TT_EXPECT_STR_EQ(name, config_setting_name(setting));
    TT_EXPECT_INT_EQ(280 + i, config_setting_get_int(setting));
  }

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(LongStrings)
{
  char part1[301], part2[201], expected[512], text[600];
  config_t cfg;
  const char *str;

  /* Spans several string buffer blocks; adjacent literals are joined. */
  memset(part1, 'a', sizeof(part1) - 1);
  part1[sizeof(part1) - 1] = '\0';
  memset(part2, 'b', sizeof(part2) - 1);
  part2[sizeof(part2) - 1] = '\0';
  snprintf(expected, sizeof(expected), "%s%s\tend\n", part1, part2);
  snprintf(text, sizeof(text), "str = \"%s\" \"%s\" \"\\tend\\n\";\n",
           part1, part2);

  config_init(&cfg);
  TT_ASSERT_TRUE(config_read_string(&cfg, text));
  TT_ASSERT_TRUE(config_lookup_string(&cfg, "str", &str));
  TT_ASSERT_STR_EQ(expected, str);

  /* Written output reads back the same. */
  remove("temp.cfg");
  TT_ASSERT_TRUE(config_write_file(&cfg, "temp.cfg"));
  config_destroy(&cfg);

  config_init(&cfg);
  TT_ASSERT_TRUE(config_read_file(&cfg, "temp.cfg"));
  remove("temp.cfg");
  TT_ASSERT_TRUE(config_lookup_string(&cfg, "str", &str));
  TT_ASSERT_STR_EQ(expected, str);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

#define NUM_INCLUDE_FILES 40

static const char **many_files_include_func(config_t *config,
                                            const char *include_dir,
                                            const char *path,
                                            const char **error)
{
  static const char *file = "testdata/input_0.cfg"; /* empty file */
  const char **files;
  int i;

  files = (const char **)malloc(sizeof(const char *)
                                * (NUM_INCLUDE_FILES + 1));
  for(i = 0; i < NUM_INCLUDE_FILES; ++i)
  {
    char *copy = (char *)malloc(strlen(file) + 1);
    memcpy(copy, file, strlen(file) + 1);
    files[i] = copy;
  }
  files[NUM_INCLUDE_FILES] = NULL;

  *error = NULL;
  return(files);
}

TT_TEST(IncludeFiles)
{
  config_t cfg;
  const char *str;
  int val;

  /* Relative include path is joined to the include directory. */
  config_init(&cfg);
  config_set_include_dir(&cfg, "./testdata/../testdata");
  TT_ASSERT_TRUE(config_read_string(&cfg, "@include \"more.cfg\"\n"));
  TT_ASSERT_TRUE(config_lookup_string(&cfg, "message", &str));
  TT_ASSERT_STR_EQ("Hello, world!", str);
  config_destroy(&cfg);

  /* More included files than the file name list allocation chunk size. */
  config_init(&cfg);
  config_set_include_func(&cfg, many_files_include_func);
  TT_ASSERT_TRUE(config_read_string(&cfg,
                                    "@include \"many\"\nafter = 1;\n"));
  TT_ASSERT_TRUE(config_lookup_int(&cfg, "after", &val));
  TT_ASSERT_INT_EQ(1, val);
  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(EscapedStrings)
{
  config_t cfg;
  int ok;
  const char *str;

  config_init(&cfg);
  config_set_include_dir(&cfg, "./testdata");

  ok = config_read_file(&cfg, "testdata/strings.cfg");
  if(!ok)
  {
    printf("error: %s:%d\n", config_error_text(&cfg),
           config_error_line(&cfg));
  }
  TT_ASSERT_TRUE(ok);

  ok = config_lookup_string(&cfg, "escape_seqs.str", &str);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_STR_EQ("abc", str);

  ok = config_lookup_string(&cfg, "escape_seqs.newline", &str);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_STR_EQ("abc\ndef\n", str);

  ok = config_lookup_string(&cfg, "escape_seqs.cr", &str);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_STR_EQ("abc\rdef\r", str);

  ok = config_lookup_string(&cfg, "escape_seqs.tab", &str);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_STR_EQ("abc\tdef\t", str);

  ok = config_lookup_string(&cfg, "escape_seqs.feed", &str);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_STR_EQ("abc\fdef\f", str);

  ok = config_lookup_string(&cfg, "escape_seqs.backslash", &str);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_STR_EQ("abc\\def\\", str);

  ok = config_lookup_string(&cfg, "escape_seqs.dquote", &str);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_STR_EQ("abc\"def\"", str);

  ok = config_lookup_string(&cfg, "escape_seqs.dquote.[0]", &str);
  TT_ASSERT_FALSE(ok);

  ok = config_lookup_string(&cfg, "escape_seqs.dquote.extrajunk", &str);
  TT_ASSERT_FALSE(ok);

  ok = config_lookup_string(&cfg, "escape_seqs.dquote.", &str);
  TT_ASSERT_TRUE(ok);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(OverrideSetting)
{
  config_t cfg;
  int ok;
  int ival;
  const char *str;

  config_init(&cfg);
  config_set_options(&cfg, CONFIG_OPTION_ALLOW_OVERRIDES);
  config_set_include_dir(&cfg, "./testdata");

  ok = config_read_file(&cfg, "testdata/override_setting.cfg");
  if(!ok)
  {
    printf("error: %s:%d\n", config_error_text(&cfg),
           config_error_line(&cfg));
  }
  TT_ASSERT_TRUE(ok);

  ok = config_lookup_string(&cfg, "group.message", &str);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_STR_EQ("overridden", str);

  ok = config_lookup_string(&cfg, "group.inner.name", &str);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_STR_EQ("overridden", str);

  ok = config_lookup_string(&cfg, "group.inner.other", &str);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_STR_EQ("other", str);

  ok = config_lookup_string(&cfg, "group.inner.none", &str);
  TT_ASSERT_FALSE(ok);

  ok = config_lookup_string(&cfg, "group.inner.other", &str);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_STR_EQ("other", str);

  ok = config_lookup_string(&cfg, "string", &str);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_STR_EQ("overridden", str);

  ok = config_lookup_int(&cfg, "int", &ival);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_INT_EQ(ival, 2);

  ok = config_lookup_int(&cfg, "group.array.[0]", &ival);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_INT_EQ(ival, 3);

  ok = config_lookup_int(&cfg, "group.array.[1]", &ival);
  TT_ASSERT_FALSE(ok);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(SettingLookups)
{
  config_t cfg;
  int ok;
  int ival;
  const char *str;
  config_setting_t *setting, *parent;

  config_init(&cfg);
  config_set_options(&cfg, CONFIG_OPTION_ALLOW_OVERRIDES);
  config_set_include_dir(&cfg, "./testdata");

  ok = config_read_file(&cfg, "testdata/nesting.cfg");
  if(!ok)
  {
    printf("error: %s:%d\n", config_error_text(&cfg),
           config_error_line(&cfg));
  }
  TT_ASSERT_TRUE(ok);

  ok = config_lookup_string(&cfg, "foo.[0].string", &str);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_STR_EQ("orange", str);

  ok = config_lookup_int(&cfg, "foo.[1].array.[3]", &ival);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_INT_EQ(4, ival);

  ok = config_lookup_bool(&cfg, "foo.[1].flag", &ival);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_INT_EQ(CONFIG_TRUE, ival);

  ok = config_lookup_int(&cfg, "foo.[2].number", &ival);
  TT_ASSERT_TRUE(ok);
  TT_ASSERT_INT_EQ(7, ival);

  ok = config_lookup_string(&cfg, "foo.[0].string.blah", &str);
  TT_ASSERT_FALSE(ok);

  ok = config_lookup_string(&cfg, "foo.[0].string.[0]", &str);
  TT_ASSERT_FALSE(ok);

  ok = config_lookup_string(&cfg, "foo.[0].[1]", &str);
  TT_ASSERT_FALSE(ok);

  ok = config_lookup_string(&cfg, "foo.[0].array.[0].blah", &str);
  TT_ASSERT_FALSE(ok);

  ok = config_lookup_string(&cfg, "[0]", &str);
  TT_ASSERT_FALSE(ok);

  setting = config_lookup(&cfg, "foo.[0].array.[0]");
  TT_ASSERT_PTR_NOTNULL(setting);

  setting = config_lookup(&cfg, "foo.[0].array.[0");
  TT_ASSERT_PTR_NULL(setting);

  setting = config_lookup(&cfg, "/foo.[0].array.[0]");
  TT_ASSERT_PTR_NOTNULL(setting);

  setting = config_lookup(&cfg, "/foo/[0]/array/[0]");
  TT_ASSERT_PTR_NOTNULL(setting);

  parent = config_lookup(&cfg, ".foo");
  TT_ASSERT_PTR_NOTNULL(parent);

  setting = config_setting_lookup(parent, ".[0]");
  TT_ASSERT_PTR_NOTNULL(setting);

  setting = config_setting_lookup(parent, ".[0].array");
  TT_ASSERT_PTR_NOTNULL(setting);

  setting = config_setting_lookup(parent, ".[0].array.[1]");
  TT_ASSERT_PTR_NOTNULL(setting);

  setting = config_setting_lookup(parent, "[0].array.[1000]");
  TT_ASSERT_PTR_NULL(setting);

  /* Out-of-range or empty indexes must not alias a valid element. */
  setting = config_setting_lookup(parent, "[0].array.[4294967296]");
  TT_ASSERT_PTR_NULL(setting);

  setting = config_setting_lookup(parent, "[0].array.[-4294967295]");
  TT_ASSERT_PTR_NULL(setting);

  setting = config_setting_lookup(parent, "[0].array.[]");
  TT_ASSERT_PTR_NULL(setting);

  ok = config_lookup_int(&cfg, "foo.[4294967297].number", &ival);
  TT_ASSERT_FALSE(ok);

  setting = config_setting_lookup(parent, "[0].array.[0].blah");
  TT_ASSERT_PTR_NULL(setting);

  TT_ASSERT_PTR_NOTNULL(config_lookup(&cfg, "foo.[3].nested"));
  TT_ASSERT_PTR_NOTNULL(config_lookup(&cfg, "foo.[3].nested.deeper"));
  TT_ASSERT_PTR_NOTNULL(config_lookup(&cfg, "foo.[3].nested.deeper.color"));

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(IncludeReadError)
{
  config_t cfg;

  config_init(&cfg);
  TT_ASSERT_FALSE(config_read_string(&cfg, "@include \".\""));
  TT_ASSERT_PTR_NOTNULL(config_error_text(&cfg));
  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(IncludeUnterminated)
{
  config_t cfg;
  int val;

  config_init(&cfg);
  config_set_include_dir(&cfg, "./testdata");

  /* A comment or string left open in an included file must not swallow
     the settings that follow the @include. */
  TT_ASSERT_FALSE(config_read_string(&cfg,
                                     "@include \"unterminated_comment.cfg\"\n"
                                     "admin = false;\n"));
  TT_ASSERT_STR_EQ("unexpected end of include file", config_error_text(&cfg));
  TT_ASSERT_PTR_NOTNULL(strstr(config_error_file(&cfg),
                               "unterminated_comment.cfg"));

  TT_ASSERT_FALSE(config_read_string(&cfg,
                                     "@include \"unterminated_string.cfg\"\n"
                                     "name = \"x\";\n"));
  TT_ASSERT_STR_EQ("unexpected end of include file", config_error_text(&cfg));
  TT_ASSERT_PTR_NOTNULL(strstr(config_error_file(&cfg),
                               "unterminated_string.cfg"));

  /* A line comment ends at the end of the file. */
  TT_ASSERT_TRUE(config_read_string(&cfg, "@include \"trailing_comment.cfg\""
                                    " b = 2;\n"));
  TT_ASSERT_TRUE(config_lookup_int(&cfg, "a", &val));
  TT_ASSERT_TRUE(config_lookup_int(&cfg, "b", &val));
  TT_ASSERT_INT_EQ(2, val);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

static char include_path_seen[64];

static const char **record_path_include_func(config_t *config,
                                             const char *include_dir,
                                             const char *path,
                                             const char **error)
{
  snprintf(include_path_seen, sizeof(include_path_seen), "%s", path);

  *error = NULL;
  return(NULL); /* include nothing */
}

TT_TEST(IncludePathBackslash)
{
  config_t cfg;

  config_init(&cfg);
  config_set_include_func(&cfg, record_path_include_func);

  /* A lone backslash is kept, as it is in string values. */
  include_path_seen[0] = '\0';
  TT_ASSERT_TRUE(config_read_string(&cfg, "@include \"conf.d\\extra.cfg\"\n"));
  TT_ASSERT_STR_EQ("conf.d\\extra.cfg", include_path_seen);

  /* An escaped backslash still yields a single one. */
  include_path_seen[0] = '\0';
  TT_ASSERT_TRUE(config_read_string(&cfg,
                                    "@include \"conf.d\\\\extra.cfg\"\n"));
  TT_ASSERT_STR_EQ("conf.d\\extra.cfg", include_path_seen);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(UnterminatedTopLevel)
{
  config_t cfg;
  int val;

  config_init(&cfg);

  /* A comment, string or @include path left open at the top level must
     not silently drop the rest of the input. */
  TT_ASSERT_FALSE(config_read_string(&cfg, "x = 1; /*\nadmin = false;"));
  TT_ASSERT_STR_EQ("unexpected end of file", config_error_text(&cfg));

  TT_ASSERT_FALSE(config_read_string(&cfg, "s = \"a\" \"unterminated"));
  TT_ASSERT_STR_EQ("unexpected end of file", config_error_text(&cfg));

  TT_ASSERT_FALSE(config_read_string(&cfg, "x = 1;\n@include \"foo"));
  TT_ASSERT_STR_EQ("unexpected end of file", config_error_text(&cfg));

  TT_ASSERT_FALSE(config_read_string(&cfg, "s = \"abc"));
  TT_ASSERT_STR_EQ("unexpected end of file", config_error_text(&cfg));

  /* Closed constructs and a line comment at the end of the input still
     parse. */
  TT_ASSERT_TRUE(config_read_string(&cfg,
                                    "x = 1; /* closed */ admin = false;"));
  TT_ASSERT_TRUE(config_lookup_int(&cfg, "x", &val));
  TT_ASSERT_INT_EQ(1, val);
  TT_ASSERT_PTR_NOTNULL(config_lookup(&cfg, "admin"));

  TT_ASSERT_TRUE(config_read_string(&cfg, "x = 1; // notes"));
  TT_ASSERT_TRUE(config_read_string(&cfg, "x = 1; # notes"));

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(ErrorStateOnReread)
{
  config_t cfg;

  config_init(&cfg);

  TT_ASSERT_FALSE(config_read_file(&cfg, "testdata/bad_input_0.cfg"));
  TT_ASSERT_INT_EQ(config_error_line(&cfg), 2);

  /* A second parse error must report its own line and text. */
  TT_ASSERT_FALSE(config_read_file(&cfg, "testdata/bad_input_1.cfg"));
  TT_ASSERT_STR_EQ(config_error_file(&cfg), "testdata/bad_input_1.cfg");
  TT_ASSERT_INT_EQ(config_error_line(&cfg), 6);
  TT_ASSERT_STR_EQ(config_error_text(&cfg), "duplicate setting name");

  /* The re-read frees the file names that error_file pointed into. */
  TT_ASSERT_TRUE(config_read_file(&cfg, "testdata/input_0.cfg"));
  TT_ASSERT_INT_EQ(config_error_type(&cfg), CONFIG_ERR_NONE);
  TT_ASSERT_PTR_NULL(config_error_text(&cfg));
  TT_ASSERT_PTR_NULL(config_error_file(&cfg));

  TT_ASSERT_FALSE(config_read_file(&cfg, "testdata/no_such_file.cfg"));
  TT_ASSERT_INT_EQ(config_error_type(&cfg), CONFIG_ERR_FILE_IO);
  TT_ASSERT_PTR_NULL(config_error_file(&cfg));
  TT_ASSERT_INT_EQ(config_error_line(&cfg), 0);

  TT_ASSERT_FALSE(config_read_file(&cfg, "testdata/bad_input_0.cfg"));
  TT_ASSERT_PTR_NOTNULL(config_error_file(&cfg));
  config_clear(&cfg);
  TT_ASSERT_PTR_NULL(config_error_file(&cfg));

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

/* Open or remove a file by its UTF-8 name, independently of libconfig. */

static FILE *fopen_utf8(const char *path, const char *mode)
{
#ifdef _WIN32
  wchar_t wpath[MAX_PATH], wmode[8];

  if(!MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, MAX_PATH)
     || !MultiByteToWideChar(CP_UTF8, 0, mode, -1, wmode, 8))
    return(NULL);

  return(_wfopen(wpath, wmode));
#else
  return(fopen(path, mode));
#endif
}

static void remove_utf8(const char *path)
{
#ifdef _WIN32
  wchar_t wpath[MAX_PATH];

  if(MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, MAX_PATH))
    _wremove(wpath);
#else
  remove(path);
#endif
}

TT_TEST(Utf8FileNames)
{
  /* "Vozdukh" in Cyrillic, encoded as UTF-8. */
  const char *main_file =
    "temp_\xD0\x92\xD0\xBE\xD0\xB7\xD0\xB4\xD1\x83\xD1\x85.cfg";
  const char *include_file =
    "temp_inc_\xD0\x92\xD0\xBE\xD0\xB7\xD0\xB4\xD1\x83\xD1\x85.cfg";
  char include_text[128];
  config_t cfg;
  config_setting_t *setting;
  FILE *fp;
  int val;

  remove_utf8(main_file);
  remove_utf8(include_file);

  /* The file is written under its UTF-8 name. */
  config_init(&cfg);
  setting = config_setting_add(config_root_setting(&cfg), "value",
                               CONFIG_TYPE_INT);
  TT_ASSERT_PTR_NOTNULL(setting);
  TT_ASSERT_TRUE(config_setting_set_int(setting, 42));
  TT_ASSERT_TRUE(config_write_file(&cfg, main_file));
  config_destroy(&cfg);

  fp = fopen_utf8(main_file, "rb");
  TT_ASSERT_PTR_NOTNULL(fp);
  fclose(fp);

  /* And read back from it. */
  config_init(&cfg);
  TT_ASSERT_TRUE(config_read_file(&cfg, main_file));
  TT_ASSERT_TRUE(config_lookup_int(&cfg, "value", &val));
  TT_EXPECT_INT_EQ(42, val);
  config_destroy(&cfg);

  /* An included file can have a UTF-8 name too. */
  fp = fopen_utf8(include_file, "wb");
  TT_ASSERT_PTR_NOTNULL(fp);
  fputs("included = 7;\n", fp);
  fclose(fp);

  snprintf(include_text, sizeof(include_text), "@include \"%s\"\n",
           include_file);
  config_init(&cfg);
  TT_ASSERT_TRUE(config_read_string(&cfg, include_text));
  TT_ASSERT_TRUE(config_lookup_int(&cfg, "included", &val));
  TT_EXPECT_INT_EQ(7, val);
  config_destroy(&cfg);

  remove_utf8(main_file);
  remove_utf8(include_file);
}

/* ------------------------------------------------------------------------- */

TT_TEST(ReadStream)
{
  config_t cfg;
  int ok;
  FILE *stream;

  config_init(&cfg);
  config_set_include_dir(&cfg, "./testdata");

  stream = fopen("testdata/nesting.cfg", "rt");
  TT_ASSERT_PTR_NOTNULL(stream);

  ok = config_read(&cfg, stream);

  fclose(stream);

  if(!ok)
  {
    printf("error: %s:%d\n", config_error_text(&cfg),
           config_error_line(&cfg));
  }
  TT_ASSERT_TRUE(ok);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(NonDecimalInt64Suffix)
{
  static const struct
  {
    const char *text;
    long long value;
    int type;
  } cases[] = {
    { "v = 0x7FFFFFFFL;", 2147483647LL, CONFIG_TYPE_INT64 },
    { "v = 0x80000000L;", 2147483648LL, CONFIG_TYPE_INT64 },
    { "v = 0xFFFFFFFFLL;", 4294967295LL, CONFIG_TYPE_INT64 },
    { "v = 0x100000000L;", 4294967296LL, CONFIG_TYPE_INT64 },
    { "v = 0b10000000000000000000000000000000L;", 2147483648LL,
      CONFIG_TYPE_INT64 },
    { "v = 0b11111111111111111111111111111111LL;", 4294967295LL,
      CONFIG_TYPE_INT64 },
    { "v = 0o20000000000L;", 2147483648LL, CONFIG_TYPE_INT64 },
    { "v = 0q37777777777LL;", 4294967295LL, CONFIG_TYPE_INT64 },
    { "v = 0xFFFFFFFF;", -1LL, CONFIG_TYPE_INT },
    { "v = 0b11111111111111111111111111111111;", -1LL, CONFIG_TYPE_INT },
    { "v = 0o37777777777;", -1LL, CONFIG_TYPE_INT },
    { "v = 4294967295L;", 4294967295LL, CONFIG_TYPE_INT64 },
    { "v = -2147483649L;", -2147483649LL, CONFIG_TYPE_INT64 },
    { "v = 0x7FFFFFFFFFFFFFFFL;", 9223372036854775807LL,
      CONFIG_TYPE_INT64 }
  };
  unsigned int i;

  for(i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
  {
    config_t cfg;
    config_setting_t *setting;
    config_init(&cfg);
    TT_ASSERT_TRUE(config_read_string(&cfg, cases[i].text));
    setting = config_lookup(&cfg, "v");
    TT_ASSERT_PTR_NE(setting, NULL);
    if(setting)
    {
      TT_ASSERT_INT_EQ(config_setting_type(setting), cases[i].type);
      TT_ASSERT_INT64_EQ(config_setting_get_int64(setting), cases[i].value);
    }
    config_destroy(&cfg);
  }

  parse_and_compare("./testdata/int64-suffix.cfg",
                    "./testdata/int64-suffix.txt");
}

/* ------------------------------------------------------------------------- */

TT_TEST(IntegerBases)
{
  typedef struct
  {
    const char *name;
    const char *literal;
    int expected_type;     /* CONFIG_TYPE_INT or CONFIG_TYPE_INT64 */
    long long expected_val;
    int expected_format;   /* e.g. CONFIG_FORMAT_DEFAULT */
    int check_int;           /* 1 to verify config_lookup_int succeeds */
    int expected_int_val;    /* used when check_int == 1 */
  } bin_hex_case_t;
  
  static const bin_hex_case_t cases[] = {
    /* Binary cases */
    { "largest_32bit_bin",
      "0b11111111111111111111111111111111",
      CONFIG_TYPE_INT, -1LL, CONFIG_FORMAT_BIN, 1, -1 },
    { "largest_64bit_bin",
      "0b1111111111111111111111111111111111111111111111111111111111111111",
      CONFIG_TYPE_INT64, -1LL, CONFIG_FORMAT_BIN, 1, -1 },
    { "bin_int32_min",
      "0b10000000000000000000000000000000",
      CONFIG_TYPE_INT, (long long)TT_INT32_MIN, CONFIG_FORMAT_BIN, 1, TT_INT32_MIN },
    { "somebin",
      "0b1010101",
      CONFIG_TYPE_INT, 85LL, CONFIG_FORMAT_BIN, 1, 85 },
    { "somebigbin",
      "0b111111111111111111111111111111111L",
      CONFIG_TYPE_INT64, 0x1ffffffffLL, CONFIG_FORMAT_BIN, 0, 0 },
    { "someautobigbin",
      "0b111111111111111111111111111111111",
      CONFIG_TYPE_INT64, 0x1ffffffffLL, CONFIG_FORMAT_BIN, 0, 0 },
    { "bin_int32_max",
      "0b01111111111111111111111111111111",
      CONFIG_TYPE_INT, (long long)TT_INT32_MAX, CONFIG_FORMAT_BIN, 1, TT_INT32_MAX },
    { "bin_int64_min",
      "0b1000000000000000000000000000000000000000000000000000000000000000",
      CONFIG_TYPE_INT64, TT_INT64_MIN, CONFIG_FORMAT_BIN, 0, 0 },
    { "bin_int64_max",
      "0b0111111111111111111111111111111111111111111111111111111111111111",
      CONFIG_TYPE_INT64, TT_INT64_MAX, CONFIG_FORMAT_BIN, 0, 0 },

    /* Octal cases */
    { "largest_32bit_oct",
      "0o37777777777",
      CONFIG_TYPE_INT, -1LL, CONFIG_FORMAT_OCT, 1, -1 },
    { "largest_64bit_oct",
      "0o1777777777777777777777",
      CONFIG_TYPE_INT64, -1LL, CONFIG_FORMAT_OCT, 1, -1 },
    { "somebigoctal",
      "0o7777777777777",
      CONFIG_TYPE_INT64, 549755813887LL, CONFIG_FORMAT_OCT, 0, 0 },
    { "oct_int32_min",
      "0o20000000000",
      CONFIG_TYPE_INT, (long long)TT_INT32_MIN, CONFIG_FORMAT_OCT, 1, TT_INT32_MIN },
    { "oct_int32_max",
      "0o17777777777",
      CONFIG_TYPE_INT, (long long)TT_INT32_MAX, CONFIG_FORMAT_OCT, 1, TT_INT32_MAX },
    { "oct_int64_min",
      "0o1000000000000000000000",
      CONFIG_TYPE_INT64, TT_INT64_MIN, CONFIG_FORMAT_OCT, 0, 0 },
    { "oct_int64_max",
      "0o777777777777777777777",
      CONFIG_TYPE_INT64, TT_INT64_MAX, CONFIG_FORMAT_OCT, 0, 0 },

    /* Hexadecimal cases */
    { "largest_32bit_hex",
      "0xFFFFFFFF",
      CONFIG_TYPE_INT, -1LL, CONFIG_FORMAT_HEX, 1, -1 },
    { "largest_64bit_hex",
      "0xFFFFFFFFFFFFFFFF",
      CONFIG_TYPE_INT64, -1LL, CONFIG_FORMAT_HEX, 1, -1 },
    { "somehex",
      "0xbeef",
      CONFIG_TYPE_INT, 48879LL, CONFIG_FORMAT_HEX, 1, 48879 },
    { "negativehex",
      "0xaabbccdd",
      CONFIG_TYPE_INT, -1430532899LL, CONFIG_FORMAT_HEX, 1, -1430532899 },
    { "someautobighex",
      "0x100000000",
      CONFIG_TYPE_INT64, 0x100000000LL, CONFIG_FORMAT_HEX, 0, 0 },
    { "somebighex",
      "0x100000000L",
      CONFIG_TYPE_INT64, 0x100000000LL, CONFIG_FORMAT_HEX, 0, 0 },
    { "hex_int32_min",
      "0x80000000",
      CONFIG_TYPE_INT, (long long)TT_INT32_MIN, CONFIG_FORMAT_HEX, 1, TT_INT32_MIN },
    { "hex_int32_max",
      "0x7FFFFFFF",
      CONFIG_TYPE_INT, (long long)TT_INT32_MAX, CONFIG_FORMAT_HEX, 1, TT_INT32_MAX },
    { "hex_int64_min",
      "0x8000000000000000",
      CONFIG_TYPE_INT64, TT_INT64_MIN, CONFIG_FORMAT_HEX, 0, 0 },
    { "hex_int64_max",
      "0x7FFFFFFFFFFFFFFF",
      CONFIG_TYPE_INT64, TT_INT64_MAX, CONFIG_FORMAT_HEX, 0, 0 }
  };

  const size_t ncases = sizeof(cases) / sizeof(cases[0]);
  char buf[8192];
  size_t pos = 0;
  config_t cfg;
  int rc;

  buf[0] = '\0';
  for (size_t i = 0; i < ncases; ++i)
  {
    int written = snprintf(buf + pos, sizeof(buf) - pos, "%s=%s;\n",
                           cases[i].name, cases[i].literal);
    TT_ASSERT_TRUE(written > 0 && (pos + (size_t)written) < sizeof(buf));
    pos += (size_t)written;
  }

  config_init(&cfg);

  rc = config_read_string(&cfg, buf);
  if (!rc)
  {
    printf("error on line %d: %s\n", config_error_line(&cfg),
           config_error_text(&cfg));
  }
  TT_ASSERT_TRUE(rc);

  for (size_t i = 0; i < ncases; ++i)
  {
    const bin_hex_case_t *tc = &cases[i];
    config_setting_t *setting = config_lookup(&cfg, tc->name);
    int ival = 0;
    long long llval = 0;

    TT_ASSERT_TRUE(setting != NULL);
    TT_ASSERT_INT_EQ(config_setting_type(setting), tc->expected_type);
    TT_ASSERT_INT_EQ(config_setting_get_format(setting), tc->expected_format);

    if (tc->check_int)
    {
      rc = config_lookup_int(&cfg, tc->name, &ival);
      TT_ASSERT_TRUE(rc);
      TT_ASSERT_INT_EQ(ival, tc->expected_int_val);
    }
    else if (tc->expected_type == CONFIG_TYPE_INT64)
    {
      rc = config_lookup_int(&cfg, tc->name, &ival);
      TT_ASSERT_FALSE(rc);
    }

    if (tc->expected_type == CONFIG_TYPE_INT64)
    {
      rc = config_lookup_int64(&cfg, tc->name, &llval);
      TT_ASSERT_TRUE(rc);
      TT_ASSERT_INT64_EQ(llval, tc->expected_val);
    }
  }

  parse_and_compare("./testdata/binhex.cfg", "./testdata/binhex.cfg");

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(BinaryIntegerRoundTrip)
{
  static const struct
  {
    int value;
    const char *text;
  } cases[] = {
    { (-2147483647 - 1), "v = 0b10000000000000000000000000000000;\n" },
    { -2147483647, "v = 0b10000000000000000000000000000001;\n" },
    { -2, "v = 0b11111111111111111111111111111110;\n" },
    { -1, "v = 0b11111111111111111111111111111111;\n" },
    { 0, "v = 0b0;\n" },
    { 1, "v = 0b1;\n" },
    { 2147483647, "v = 0b1111111111111111111111111111111;\n" }
  };
  unsigned int i;
  int use_default;

  for(use_default = 0; use_default < 2; ++use_default)
  {
    for(i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
      config_t cfg, restored;
      config_setting_t *setting;
      FILE *stream = tmpfile();
      char text[128];
      int ok;

      TT_ASSERT_TRUE(stream != NULL);
      if(!stream)
        continue;

      config_init(&cfg);
      config_init(&restored);
      setting = config_setting_add(config_root_setting(&cfg), "v",
                                   CONFIG_TYPE_INT);
      TT_ASSERT_TRUE(config_setting_set_int(setting, cases[i].value));
      if(use_default)
        config_set_default_format(&cfg, CONFIG_FORMAT_BIN);
      else
        TT_ASSERT_TRUE(config_setting_set_format(setting, CONFIG_FORMAT_BIN));

      config_write(&cfg, stream);
      rewind(stream);
      TT_ASSERT_TRUE(fgets(text, sizeof(text), stream) != NULL);
      TT_ASSERT_STR_EQ(text, cases[i].text);
      TT_ASSERT_INT_EQ(fgetc(stream), EOF);

      rewind(stream);
      ok = config_read(&restored, stream);
      TT_ASSERT_TRUE(ok);
      if(ok)
      {
        setting = config_lookup(&restored, "v");
        TT_ASSERT_INT_EQ(config_setting_type(setting), CONFIG_TYPE_INT);
        TT_ASSERT_INT_EQ(config_setting_get_int(setting), cases[i].value);
        TT_ASSERT_INT_EQ(config_setting_get_format(setting), CONFIG_FORMAT_BIN);
      }

      fclose(stream);
      config_destroy(&restored);
      config_destroy(&cfg);
    }
  }
}

/* ------------------------------------------------------------------------- */

TT_TEST(AutoConvertIntegerToFloat)
{
  static const int values[] =
    { 0, 42, 16777215, 16777216, 16777217, -16777217, 2147483647 };
  static const long long values64[] =
    { 0LL, 42LL, 16777217LL, -16777217LL, 4294967297LL,
      -4294967297LL, 9007199254740991LL, 9007199254740992LL };
  config_t cfg;
  config_setting_t *setting;
  unsigned int i;

  config_init(&cfg);
  setting = config_setting_add(config_root_setting(&cfg), "value",
                               CONFIG_TYPE_FLOAT);
  TT_ASSERT_PTR_NE(setting, NULL);
  TT_ASSERT_TRUE(config_setting_set_float(setting, 1.5));

  TT_EXPECT_FALSE(config_setting_set_int(setting, 16777217));
  TT_EXPECT_FALSE(config_setting_set_int64(setting, 4294967297LL));
  TT_EXPECT_TRUE(config_setting_get_float(setting) == 1.5);

  config_set_auto_convert(&cfg, CONFIG_TRUE);
  for(i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
  {
    TT_EXPECT_TRUE(config_setting_set_int(setting, values[i]));
    TT_EXPECT_TRUE(config_setting_get_float(setting) == (double)values[i]);
    TT_EXPECT_INT_EQ(config_setting_type(setting), CONFIG_TYPE_FLOAT);
  }
  for(i = 0; i < sizeof(values64) / sizeof(values64[0]); ++i)
  {
    TT_EXPECT_TRUE(config_setting_set_int64(setting, values64[i]));
    TT_EXPECT_TRUE(config_setting_get_float(setting) == (double)values64[i]);
    TT_EXPECT_INT_EQ(config_setting_type(setting), CONFIG_TYPE_FLOAT);
  }

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(WriteLargeFloat)
{
  static const double values[] =
    { 1e60, 1e61, 1e62, -1e62, 1e100, 1e300, 1.7976931348623157e308,
      -1.7976931348623157e308 };
  unsigned int i;

  for(i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
  {
    config_t cfg, restored;
    config_setting_t *setting;
    FILE *stream = tmpfile();
    int ok;

    TT_ASSERT_TRUE(stream != NULL);
    if(!stream)
      continue;

    config_init(&cfg);
    config_init(&restored);
    setting = config_setting_add(config_root_setting(&cfg), "v",
                                 CONFIG_TYPE_FLOAT);
    TT_ASSERT_TRUE(config_setting_set_float(setting, values[i]));

    config_write(&cfg, stream);
    rewind(stream);
    ok = config_read(&restored, stream);
    TT_ASSERT_TRUE(ok);
    if(ok)
    {
      setting = config_lookup(&restored, "v");
      TT_EXPECT_DOUBLE_EQ(config_setting_get_float(setting), values[i]);
    }

    fclose(stream);
    config_destroy(&restored);
    config_destroy(&cfg);
  }
}

/* ------------------------------------------------------------------------- */

TT_TEST(FloatPrecisionClamp)
{
  config_t cfg, restored;
  config_setting_t *setting;
  FILE *stream = tmpfile();
  double value = 0.0;
  int ok;

  TT_ASSERT_TRUE(stream != NULL);
  if(!stream)
    return;

  config_init(&cfg);
  config_init(&restored);
  config_set_option(&cfg, CONFIG_OPTION_ALLOW_SCIENTIFIC_NOTATION,
                    CONFIG_TRUE);

  /* Values above the documented maximum of 255 are clamped, like the
     tab width. Unclamped, this precision made the writer truncate the
     formatted value and cut off the exponent, so the value read back
     was larger by a factor of 10^308. */
  config_set_float_precision(&cfg, 65535);
  TT_EXPECT_INT_EQ(config_get_float_precision(&cfg), 255);

  setting = config_setting_add(config_root_setting(&cfg), "v",
                               CONFIG_TYPE_FLOAT);
  TT_ASSERT_TRUE(config_setting_set_float(setting,
                                          2.2250738585072014e-308));

  config_write(&cfg, stream);
  rewind(stream);
  ok = config_read(&restored, stream);
  TT_ASSERT_TRUE(ok);
  if(ok)
  {
    TT_EXPECT_TRUE(config_lookup_float(&restored, "v", &value));
    TT_EXPECT_TRUE(value == 2.2250738585072014e-308);
  }

  fclose(stream);
  config_destroy(&restored);
  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(OverflowingFloatLiteral)
{
  static const char *inputs[] = { "v = 1e999;\n", "v = -1e999;\n" };
  static const double expected[] =
    { 1.7976931348623157e308, -1.7976931348623157e308 };
  unsigned int i;

  for(i = 0; i < sizeof(inputs) / sizeof(inputs[0]); ++i)
  {
    config_t cfg, restored;
    double value = 0.0;
    FILE *stream = tmpfile();
    int ok;

    TT_ASSERT_TRUE(stream != NULL);
    if(!stream)
      continue;

    config_init(&cfg);
    config_init(&restored);

    TT_ASSERT_TRUE(config_read_string(&cfg, inputs[i]));
    TT_EXPECT_TRUE(config_lookup_float(&cfg, "v", &value));
    TT_EXPECT_TRUE(value == expected[i]);

    config_write(&cfg, stream);
    rewind(stream);
    ok = config_read(&restored, stream);
    TT_ASSERT_TRUE(ok);
    if(ok)
    {
      value = 0.0;
      TT_EXPECT_TRUE(config_lookup_float(&restored, "v", &value));
      TT_EXPECT_TRUE(value == expected[i]);
    }

    fclose(stream);
    config_destroy(&restored);
    config_destroy(&cfg);
  }
}

/* ------------------------------------------------------------------------- */

TT_TEST(AutoConvertFloatToInteger)
{
  config_t cfg;
  config_setting_t *setting;
  int ival = -1;
  long long llval = -1LL;

  config_init(&cfg);
  config_set_auto_convert(&cfg, CONFIG_TRUE);

  TT_ASSERT_TRUE(config_read_string(
    &cfg,
    "small = 42.9; big = 1e300; neg = -4e18; inf = 1e999;"
    " max32 = 2147483647.0; over32 = 2147483648.0;"
    " min32 = -2147483648.0; under32 = -2147483649.0;"
    " over64 = 9223372036854775808.0; min64 = -9223372036854775808.0;"));

  TT_EXPECT_TRUE(config_lookup_int(&cfg, "small", &ival));
  TT_EXPECT_INT_EQ(ival, 42);
  TT_EXPECT_TRUE(config_lookup_int(&cfg, "max32", &ival));
  TT_EXPECT_INT_EQ(ival, 2147483647);
  TT_EXPECT_TRUE(config_lookup_int(&cfg, "min32", &ival));
  TT_EXPECT_INT_EQ(ival, -2147483647 - 1);

  /* Out-of-range values must fail and leave the output untouched. */
  ival = -1;
  TT_EXPECT_FALSE(config_lookup_int(&cfg, "big", &ival));
  TT_EXPECT_FALSE(config_lookup_int(&cfg, "neg", &ival));
  TT_EXPECT_FALSE(config_lookup_int(&cfg, "inf", &ival));
  TT_EXPECT_FALSE(config_lookup_int(&cfg, "over32", &ival));
  TT_EXPECT_FALSE(config_lookup_int(&cfg, "under32", &ival));
  TT_EXPECT_INT_EQ(ival, -1);

  TT_EXPECT_TRUE(config_lookup_int64(&cfg, "neg", &llval));
  TT_EXPECT_INT64_EQ(llval, -4000000000000000000LL);
  TT_EXPECT_TRUE(config_lookup_int64(&cfg, "over32", &llval));
  TT_EXPECT_INT64_EQ(llval, 2147483648LL);
  TT_EXPECT_TRUE(config_lookup_int64(&cfg, "min64", &llval));
  TT_EXPECT_INT64_EQ(llval, -9223372036854775807LL - 1LL);

  llval = -1LL;
  TT_EXPECT_FALSE(config_lookup_int64(&cfg, "big", &llval));
  TT_EXPECT_FALSE(config_lookup_int64(&cfg, "inf", &llval));
  TT_EXPECT_FALSE(config_lookup_int64(&cfg, "over64", &llval));
  TT_EXPECT_INT64_EQ(llval, -1LL);

  /* Storing a float into an integer setting follows the same rules. */
  setting = config_setting_add(config_root_setting(&cfg), "int32",
                               CONFIG_TYPE_INT);
  TT_ASSERT_PTR_NE(setting, NULL);
  TT_ASSERT_TRUE(config_setting_set_int(setting, 7));
  TT_EXPECT_FALSE(config_setting_set_float(setting, 1e300));
  TT_EXPECT_FALSE(config_setting_set_float(setting, 2147483648.0));
  TT_EXPECT_INT_EQ(config_setting_get_int(setting), 7);
  TT_EXPECT_TRUE(config_setting_set_float(setting, -42.9));
  TT_EXPECT_INT_EQ(config_setting_get_int(setting), -42);

  setting = config_setting_add(config_root_setting(&cfg), "int64",
                               CONFIG_TYPE_INT64);
  TT_ASSERT_PTR_NE(setting, NULL);
  TT_ASSERT_TRUE(config_setting_set_int64(setting, 7LL));
  TT_EXPECT_FALSE(config_setting_set_float(setting, 1e300));
  TT_EXPECT_FALSE(config_setting_set_float(setting, 9223372036854775808.0));
  TT_EXPECT_INT64_EQ(config_setting_get_int64(setting), 7LL);
  TT_EXPECT_TRUE(config_setting_set_float(setting, 4294967296.5));
  TT_EXPECT_INT64_EQ(config_setting_get_int64(setting), 4294967296LL);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(SetterArgumentAliasing)
{
  config_t cfg;
  config_setting_t *setting, *array;
  const char *str;
  int ok;

  config_init(&cfg);
  ok = config_read_string(&cfg,
                          "path = \"  /var/lib/app\";\n"
                          "names = [ \"  alpha\" ];\n"
                          "server = { port = 80; };\n");
  TT_ASSERT_TRUE(ok);

  /* The new value points into the string it replaces. */
  setting = config_lookup(&cfg, "path");
  TT_ASSERT_PTR_NOTNULL(setting);
  str = config_setting_get_string(setting);
  TT_EXPECT_TRUE(config_setting_set_string(setting, str + 2));
  TT_EXPECT_STR_EQ("/var/lib/app", config_setting_get_string(setting));

  array = config_lookup(&cfg, "names");
  TT_ASSERT_PTR_NOTNULL(array);
  str = config_setting_get_string_elem(array, 0);
  TT_EXPECT_PTR_NOTNULL(config_setting_set_string_elem(array, 0, str + 2));
  TT_EXPECT_STR_EQ("alpha", config_setting_get_string_elem(array, 0));

  /* Override a setting by passing its own name. */
  config_set_option(&cfg, CONFIG_OPTION_ALLOW_OVERRIDES, CONFIG_TRUE);
  setting = config_lookup(&cfg, "server");
  TT_ASSERT_PTR_NOTNULL(setting);
  setting = config_setting_add(config_root_setting(&cfg),
                               config_setting_name(setting), CONFIG_TYPE_INT);
  TT_ASSERT_PTR_NOTNULL(setting);
  TT_EXPECT_STR_EQ("server", config_setting_name(setting));
  TT_EXPECT_PTR_EQ(config_lookup(&cfg, "server"), setting);
  TT_EXPECT_INT_EQ(config_setting_length(config_root_setting(&cfg)), 3);

  config_set_include_dir(&cfg, "/etc/app");
  config_set_include_dir(&cfg, config_get_include_dir(&cfg));
  TT_EXPECT_STR_EQ("/etc/app", config_get_include_dir(&cfg));

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(NonAsciiSettingName)
{
  config_t cfg;
  config_setting_t *root;

  config_init(&cfg);
  root = config_root_setting(&cfg);

  /* UTF-8 bytes are negative as plain char; they must not reach the ctype
     functions as negative values, and the names must still be rejected. */
  TT_EXPECT_PTR_NULL(config_setting_add(root, "caf\xc3\xa9", CONFIG_TYPE_INT));
  TT_EXPECT_PTR_NULL(config_setting_add(root, "\xc3\xa9t\xc3\xa9",
                                        CONFIG_TYPE_INT));
  TT_EXPECT_PTR_NOTNULL(config_setting_add(root, "cafe", CONFIG_TYPE_INT));

  /* A group member must have a name; NULL is only valid for array and
     list elements. An unnamed group member would be written out as a
     bare value, which cannot be parsed back. */
  TT_EXPECT_PTR_NULL(config_setting_add(root, NULL, CONFIG_TYPE_INT));
  TT_EXPECT_INT_EQ(config_setting_length(root), 1);

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(ThreadLocaleUnchanged)
{
  /* Floats are read and written with a '.' whatever the calling thread's
     locale is, and that locale is left alone. Use one with a ',' radix
     character where it's installed. */
  config_t cfg;
  double value = 0.0;
  char text[64] = "";
  FILE *stream;

#if defined(_WIN32) && !defined(__MINGW32__)
  char numeric[64];
  int mode = _configthreadlocale(_ENABLE_PER_THREAD_LOCALE);

  setlocale(LC_NUMERIC, "de-DE");
  snprintf(numeric, sizeof(numeric), "%s", setlocale(LC_NUMERIC, NULL));
#elif defined(LC_GLOBAL_LOCALE)
  locale_t loc = newlocale(LC_NUMERIC_MASK, "de_DE.UTF-8", (locale_t)0);

  if(!loc)
    loc = newlocale(LC_NUMERIC_MASK, "C", (locale_t)0);
  TT_ASSERT_PTR_NOTNULL(loc);
  uselocale(loc);
#endif

  config_init(&cfg);
  TT_EXPECT_TRUE(config_read_string(&cfg, "x = 1.5;"));
  TT_EXPECT_TRUE(config_lookup_float(&cfg, "x", &value));
  TT_EXPECT_DOUBLE_EQ(value, 1.5);

  stream = tmpfile();
  TT_EXPECT_PTR_NOTNULL(stream);
  if(stream)
  {
    config_write(&cfg, stream);
    rewind(stream);
    TT_EXPECT_PTR_NOTNULL(fgets(text, sizeof(text), stream));
    fclose(stream);
  }
  TT_EXPECT_STR_EQ(text, "x = 1.5;\n");
  config_destroy(&cfg);

#if defined(_WIN32) && !defined(__MINGW32__)
  TT_EXPECT_INT_EQ(_configthreadlocale(0), _ENABLE_PER_THREAD_LOCALE);
  TT_EXPECT_STR_EQ(setlocale(LC_NUMERIC, NULL), numeric);

  setlocale(LC_NUMERIC, "C");
  _configthreadlocale(mode);
#elif defined(LC_GLOBAL_LOCALE)
  TT_EXPECT_PTR_EQ(uselocale((locale_t)0), loc);

  uselocale(LC_GLOBAL_LOCALE);
  freelocale(loc);
#endif
}

/* ------------------------------------------------------------------------- */

TT_TEST(ArrayAddElementType)
{
  config_t cfg;
  config_setting_t *array;

  config_init(&cfg);
  array = config_setting_add(config_root_setting(&cfg), "array",
                             CONFIG_TYPE_ARRAY);
  TT_ASSERT_PTR_NOTNULL(array);

  /* The first element sets the type of the array. */
  TT_ASSERT_PTR_NOTNULL(config_setting_add(array, NULL, CONFIG_TYPE_INT));
  TT_EXPECT_PTR_NULL(config_setting_add(array, NULL, CONFIG_TYPE_INT64));
  TT_EXPECT_PTR_NULL(config_setting_add(array, NULL, CONFIG_TYPE_FLOAT));
  TT_EXPECT_PTR_NULL(config_setting_add(array, NULL, CONFIG_TYPE_STRING));
  TT_EXPECT_PTR_NULL(config_setting_add(array, NULL, CONFIG_TYPE_BOOL));
  TT_EXPECT_PTR_NOTNULL(config_setting_add(array, NULL, CONFIG_TYPE_INT));
  TT_EXPECT_INT_EQ(2, config_setting_length(array));

  /* Written output reads back. */
  remove("temp.cfg");
  TT_ASSERT_TRUE(config_write_file(&cfg, "temp.cfg"));
  config_destroy(&cfg);

  config_init(&cfg);
  TT_ASSERT_TRUE(config_read_file(&cfg, "temp.cfg"));
  remove("temp.cfg");
  array = config_lookup(&cfg, "array");
  TT_ASSERT_PTR_NOTNULL(array);
  TT_EXPECT_INT_EQ(2, config_setting_length(array));

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

static void write_file_bytes(const char *file, const char *bytes, size_t len)
{
  FILE *fp = fopen(file, "wb");

  TT_ASSERT_PTR_NOTNULL(fp);
  TT_ASSERT_TRUE(fwrite(bytes, 1, len, fp) == len);
  fclose(fp);
}

/* ------------------------------------------------------------------------- */

TT_TEST(SubstituteByteInInput)
{
  /* A 0x1A byte is an end-of-file marker for a text-mode stream on Windows.
     Input files are read as binary so that one appearing in a comment does
     not discard the settings that follow it. */
  static const char top[] = "a = 1;\n# \x1A\nb = 2;\n";
  static const char included[] = "c = 3;\n# \x1A\nd = 4;\n";
  config_t cfg;
  int val;

  remove("temp.cfg");
  write_file_bytes("temp.cfg", top, sizeof(top) - 1);

  config_init(&cfg);
  TT_ASSERT_TRUE(config_read_file(&cfg, "temp.cfg"));
  remove("temp.cfg");
  TT_ASSERT_TRUE(config_lookup_int(&cfg, "a", &val));
  TT_EXPECT_INT_EQ(1, val);
  TT_ASSERT_TRUE(config_lookup_int(&cfg, "b", &val));
  TT_EXPECT_INT_EQ(2, val);
  config_destroy(&cfg);

  /* Include files are opened the same way. */
  remove("temp_include.cfg");
  write_file_bytes("temp_include.cfg", included, sizeof(included) - 1);

  config_init(&cfg);
  config_set_include_dir(&cfg, ".");
  TT_ASSERT_TRUE(config_read_string(&cfg, "@include \"temp_include.cfg\"\n"));
  remove("temp_include.cfg");
  TT_ASSERT_TRUE(config_lookup_int(&cfg, "c", &val));
  TT_EXPECT_INT_EQ(3, val);
  TT_ASSERT_TRUE(config_lookup_int(&cfg, "d", &val));
  TT_EXPECT_INT_EQ(4, val);
  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

TT_TEST(StringTypes)
{
  typedef struct
  {
    const char *input;
    const char *expected_string_val;
    int expected_format;
  } string_case_t;

  static const string_case_t cases[] = {
    { "s = \"Hello, world.\" \" These are all \" \"escaped strings.\"",
      "Hello, world. These are all escaped strings.",
      CONFIG_FORMAT_DEFAULT
    },
    {
      "s = \"Hello, world.\" \" One of these \" 'is \\not\\ \"escaped\".'",
      "Hello, world. One of these is \\not\\ \"escaped\".",
      CONFIG_FORMAT_DEFAULT
    },
    {
      "s = 'Hello, world.' ' All of these ' 'are literal strings.'",
      "Hello, world. All of these are literal strings.",
      CONFIG_FORMAT_LITERAL
    }
  };

  const size_t ncases = sizeof(cases) / sizeof(cases[0]);
  for (size_t i = 0; i < ncases; ++i)
  {
    config_t cfg;
    config_setting_t *setting;
    const char *str;

    config_init(&cfg);

    TT_ASSERT_TRUE(config_read_string(&cfg, cases[i].input));

    setting = config_lookup(&cfg, "s");
    TT_ASSERT_PTR_NOTNULL(setting);

    str = config_setting_get_string(setting);
    TT_EXPECT_STR_EQ(str, cases[i].expected_string_val);
    TT_EXPECT_INT_EQ(config_setting_get_format(setting),
		     cases[i].expected_format);

    config_destroy(&cfg);
  }
}

TT_TEST(UnterminatedStrings)
{
  static const char *string_cases[] = { "s = 'This literal string is unterminated.",
					"s = 'This sequence' ' ends in an ' 'unterminated string.",
					"s = '\n'\n",
					"s = \"This escaped string is unterminated.\n",
					NULL };
  const char **string_case;

  for (string_case = string_cases; *string_case; ++string_case)
  {
    config_t cfg;

    config_init(&cfg);

    TT_EXPECT_FALSE(config_read_string(&cfg, *string_case));

    config_destroy(&cfg);
  }
}

TT_TEST(LiteralStringSyntaxError)
{
  /* A literal string that the parser discards on a syntax error must be
     freed (the leak shows up under LeakSanitizer). */
  static const char *string_cases[] = { "'name' = 1;",
					"s = 1 'trailing';",
					"s = ( 'a', 1 'b' );",
					"s = '';;'' 'x'",
					NULL };
  const char **string_case;

  for (string_case = string_cases; *string_case; ++string_case)
  {
    config_t cfg;

    config_init(&cfg);

    TT_EXPECT_FALSE(config_read_string(&cfg, *string_case));

    config_destroy(&cfg);
  }
}

TT_TEST(UnsetLiteralString)
{
  config_t cfg;
  config_setting_t *list, *setting;
  FILE *stream;
  char text[64];

  config_init(&cfg);

  list = config_setting_add(config_root_setting(&cfg), "l", CONFIG_TYPE_LIST);
  TT_ASSERT_PTR_NOTNULL(list);

  /* A string that has no value yet, marked to be written as a literal. */
  setting = config_setting_add(list, NULL, CONFIG_TYPE_STRING);
  TT_ASSERT_PTR_NOTNULL(setting);
  TT_ASSERT_TRUE(config_setting_set_format(setting, CONFIG_FORMAT_LITERAL));

  stream = tmpfile();
  TT_ASSERT_PTR_NOTNULL(stream);
  if(stream)
  {
    config_write(&cfg, stream);
    rewind(stream);
    TT_ASSERT_PTR_NOTNULL(fgets(text, sizeof(text), stream));
    /* An unset value has to fall back to the quoted form. */
    TT_ASSERT_STR_EQ(text, "l = ( \"\" );\n");
    fclose(stream);
  }

  config_destroy(&cfg);
}

TT_TEST(LiteralStringRoundTrip)
{
  config_t cfg, restored;
  config_setting_t *setting;
  FILE *stream;

  config_init(&cfg);
  config_init(&restored);

  /* A literal string has no escapes, so a value with control characters
   * has to be written in a form that reads back unchanged. */
  setting = config_setting_add(config_root_setting(&cfg), "s",
                               CONFIG_TYPE_STRING);
  TT_ASSERT_PTR_NOTNULL(setting);
  TT_ASSERT_TRUE(config_setting_set_string(setting, "a\nb\tc\ad"));
  TT_ASSERT_TRUE(config_setting_set_format(setting, CONFIG_FORMAT_LITERAL));

  stream = tmpfile();
  TT_ASSERT_PTR_NOTNULL(stream);
  if(stream)
  {
    config_write(&cfg, stream);
    rewind(stream);
    TT_ASSERT_TRUE(config_read(&restored, stream));
    setting = config_lookup(&restored, "s");
    TT_ASSERT_PTR_NOTNULL(setting);
    TT_EXPECT_STR_EQ(config_setting_get_string(setting), "a\nb\tc\ad");
    fclose(stream);
  }

  config_destroy(&restored);
  config_destroy(&cfg);
}

TT_TEST(StringFormatInListsAndArrays)
{
  static const char *text =
    "l = ( \"a\\nb\", 'c\\d', 'e' \"f\" );\n"
    "a = [ \"g\", 'h' ];\n";
  static const char *lines[] = { "l = ( \"a\\nb\", 'c\\d', \"ef\" );\n",
                                 "a = [ \"g\", 'h' ];\n" };
  config_t cfg;
  config_setting_t *list;
  FILE *stream;
  char line[64];

  config_init(&cfg);

  TT_ASSERT_TRUE(config_read_string(&cfg, text));

  list = config_lookup(&cfg, "l");
  TT_ASSERT_PTR_NOTNULL(list);
  TT_EXPECT_INT_EQ(config_setting_get_format(config_setting_get_elem(list, 0)),
                   CONFIG_FORMAT_DEFAULT);
  TT_EXPECT_INT_EQ(config_setting_get_format(config_setting_get_elem(list, 1)),
                   CONFIG_FORMAT_LITERAL);

  /* Each string has to be written in the kind of quotes it was read with. */
  stream = tmpfile();
  TT_ASSERT_PTR_NOTNULL(stream);
  if(stream)
  {
    config_write(&cfg, stream);
    rewind(stream);
    TT_ASSERT_PTR_NOTNULL(fgets(line, sizeof(line), stream));
    TT_EXPECT_STR_EQ(line, lines[0]);
    TT_ASSERT_PTR_NOTNULL(fgets(line, sizeof(line), stream));
    TT_EXPECT_STR_EQ(line, lines[1]);
    fclose(stream);
  }

  config_destroy(&cfg);
}

TT_TEST(TimeIntervalValidation)
{
  config_t cfg, restored;
  config_setting_t *setting;
  config_time_interval_t value;
  FILE *stream;

  config_init(&cfg);
  config_init(&restored);

  setting = config_setting_add(config_root_setting(&cfg), "timeout",
                               CONFIG_TYPE_TIME_INTERVAL);
  TT_ASSERT_PTR_NOTNULL(setting);

  /* Negative components are rejected and leave the value unchanged. */
  value.seconds = -1L;
  value.nanoseconds = 0;
  TT_EXPECT_FALSE(config_setting_set_time_interval(setting, value));
  value.seconds = 0L;
  value.nanoseconds = -1;
  TT_EXPECT_FALSE(config_setting_set_time_interval(setting, value));

  /* Excess nanoseconds are normalized into seconds. */
  value.seconds = 1L;
  value.nanoseconds = 2100000000;
  TT_ASSERT_TRUE(config_setting_set_time_interval(setting, value));
  value = config_setting_get_time_interval(setting);
  TT_EXPECT_INT64_EQ(value.seconds, 3L);
  TT_EXPECT_INT_EQ(value.nanoseconds, 100000000);

  /* Normalization that would overflow seconds is rejected. */
  value.seconds = LLONG_MAX;
  value.nanoseconds = 2000000000;
  TT_EXPECT_FALSE(config_setting_set_time_interval(setting, value));
  value = config_setting_get_time_interval(setting);
  TT_EXPECT_INT64_EQ(value.seconds, 3L);

  /* The stored value round-trips through the writer and parser. */
  stream = tmpfile();
  TT_ASSERT_PTR_NOTNULL(stream);
  if(stream)
  {
    config_write(&cfg, stream);
    rewind(stream);
    TT_ASSERT_TRUE(config_read(&restored, stream));
    setting = config_lookup(&restored, "timeout");
    TT_ASSERT_PTR_NOTNULL(setting);
    value = config_setting_get_time_interval(setting);
    TT_EXPECT_INT64_EQ(value.seconds, 3L);
    TT_EXPECT_INT_EQ(value.nanoseconds, 100000000);
    fclose(stream);
  }

  config_destroy(&restored);
  config_destroy(&cfg);
}

TT_TEST(TimeIntervalElementValidation)
{
  config_t cfg;
  config_setting_t *container, *element;
  config_time_interval_t invalid[] = { {-1, 0}, {0, -1},
                                     {LLONG_MAX, 1000000000L} };
  config_time_interval_t value = {1, 2100000000L};
  int type, i;

  config_init(&cfg);

  for(type = CONFIG_TYPE_ARRAY; type <= CONFIG_TYPE_LIST; ++type)
  {
    container = config_setting_add(config_root_setting(&cfg),
                                   type == CONFIG_TYPE_ARRAY ? "array" : "list",
                                   type);
    TT_ASSERT_PTR_NOTNULL(container);

    /* Failed appends must not create a new zero-duration element. */
    for(i = 0; i < 3; ++i)
    {
      TT_EXPECT_PTR_NULL(config_setting_set_time_interval_elem(
                           container, -1, invalid[i]));
      TT_EXPECT_INT_EQ(config_setting_length(container), 0);
    }

    element = config_setting_set_time_interval_elem(container, -1, value);
    TT_ASSERT_PTR_NOTNULL(element);
    TT_EXPECT_INT_EQ(config_setting_length(container), 1);
    TT_EXPECT_INT64_EQ(config_setting_get_time_interval(element).seconds, 3);
    TT_EXPECT_INT_EQ(config_setting_get_time_interval(element).nanoseconds,
                     100000000);

    for(i = 0; i < 3; ++i)
    {
      TT_EXPECT_PTR_NULL(config_setting_set_time_interval_elem(
                           container, -1, invalid[i]));
      TT_EXPECT_PTR_NULL(config_setting_set_time_interval_elem(
                           container, 0, invalid[i]));
      TT_EXPECT_INT_EQ(config_setting_length(container), 1);
      TT_EXPECT_INT64_EQ(config_setting_get_time_interval(element).seconds, 3);
      TT_EXPECT_INT_EQ(config_setting_get_time_interval(element).nanoseconds,
                       100000000);
    }
  }

  config_destroy(&cfg);
}

/* ------------------------------------------------------------------------- */

static void LiteralStringNulByte(void);

int main(int argc, char **argv)
{
  int failures;

  TT_SUITE_START(LibConfigTests);
  TT_SUITE_TEST(LibConfigTests, ParsingAndFormatting);
  TT_SUITE_TEST(LibConfigTests, ParseInvalidFiles);
  TT_SUITE_TEST(LibConfigTests, ParseInvalidStrings);
  TT_SUITE_TEST(LibConfigTests, BigInt1);
  TT_SUITE_TEST(LibConfigTests, BigInt2);
  TT_SUITE_TEST(LibConfigTests, BigInt3);
  TT_SUITE_TEST(LibConfigTests, BigInt4);
  TT_SUITE_TEST(LibConfigTests, BigInt5);
  TT_SUITE_TEST(LibConfigTests, BigInt6);
  TT_SUITE_TEST(LibConfigTests, BigInt7);
  TT_SUITE_TEST(LibConfigTests, RemoveSetting);
  TT_SUITE_TEST(LibConfigTests, ListGrowAndRemove);
  TT_SUITE_TEST(LibConfigTests, ListRegrowAfterRemovals);
  TT_SUITE_TEST(LibConfigTests, LongStrings);
  TT_SUITE_TEST(LibConfigTests, IncludeFiles);
  TT_SUITE_TEST(LibConfigTests, EscapedStrings);
  TT_SUITE_TEST(LibConfigTests, OverrideSetting);
  TT_SUITE_TEST(LibConfigTests, SettingLookups);
  TT_SUITE_TEST(LibConfigTests, IncludeReadError);
  TT_SUITE_TEST(LibConfigTests, IncludeUnterminated);
  TT_SUITE_TEST(LibConfigTests, IncludePathBackslash);
  TT_SUITE_TEST(LibConfigTests, UnterminatedTopLevel);
  TT_SUITE_TEST(LibConfigTests, ErrorStateOnReread);
  TT_SUITE_TEST(LibConfigTests, Utf8FileNames);
  TT_SUITE_TEST(LibConfigTests, ReadStream);
  TT_SUITE_TEST(LibConfigTests, NonDecimalInt64Suffix);
  TT_SUITE_TEST(LibConfigTests, IntegerBases);
  TT_SUITE_TEST(LibConfigTests, BinaryIntegerRoundTrip);
  TT_SUITE_TEST(LibConfigTests, AutoConvertIntegerToFloat);
  TT_SUITE_TEST(LibConfigTests, WriteLargeFloat);
  TT_SUITE_TEST(LibConfigTests, FloatPrecisionClamp);
  TT_SUITE_TEST(LibConfigTests, OverflowingFloatLiteral);
  TT_SUITE_TEST(LibConfigTests, AutoConvertFloatToInteger);
  TT_SUITE_TEST(LibConfigTests, SetterArgumentAliasing);
  TT_SUITE_TEST(LibConfigTests, NonAsciiSettingName);
  TT_SUITE_TEST(LibConfigTests, ThreadLocaleUnchanged);
  TT_SUITE_TEST(LibConfigTests, ArrayAddElementType);
  TT_SUITE_TEST(LibConfigTests, SubstituteByteInInput);
  TT_SUITE_TEST(LibConfigTests, StringTypes);
  TT_SUITE_TEST(LibConfigTests, UnterminatedStrings);
  TT_SUITE_TEST(LibConfigTests, LiteralStringSyntaxError);
  TT_SUITE_TEST(LibConfigTests, UnsetLiteralString);
  TT_SUITE_TEST(LibConfigTests, LiteralStringRoundTrip);
  TT_SUITE_TEST(LibConfigTests, StringFormatInListsAndArrays);
  TT_SUITE_TEST(LibConfigTests, TimeIntervalValidation);
  TT_SUITE_TEST(LibConfigTests, TimeIntervalElementValidation);
	TT_SUITE_TEST(LibConfigTests, LiteralStringNulByte);
	
  TT_SUITE_RUN(LibConfigTests);
  failures = TT_SUITE_NUM_FAILURES(LibConfigTests);
  TT_SUITE_END(LibConfigTests);

  if(failures)
    return EXIT_FAILURE;

  return EXIT_SUCCESS;
}


/* ------------------------------------------------------------------------- */

TT_TEST(LiteralStringNulByte)
{
  config_t cfg;
  const char *value = NULL;
  static const char nul_input[] = "a = 'ab\0cd';\n";

  /* A literal NUL byte inside a single-quoted literal string must be
   * rejected, not silently truncate the value to "ab". */
  write_file_bytes("temp.cfg", nul_input, sizeof(nul_input) - 1);
  config_init(&cfg);
  TT_ASSERT_FALSE(config_read_file(&cfg, "temp.cfg"));
  config_destroy(&cfg);

  /* Control: the same literal string without the NUL byte parses whole. */
  config_init(&cfg);
  TT_ASSERT_TRUE(config_read_string(&cfg, "a = 'abcd';"));
  TT_ASSERT_TRUE(config_lookup_string(&cfg, "a", &value));
  TT_ASSERT_PTR_NOTNULL(value);
  TT_EXPECT_STR_EQ(value, "abcd");  	
  config_destroy(&cfg);
}
