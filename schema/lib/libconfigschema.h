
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

#ifndef __libconfig_schema_h
#define __libconfig_schema_h

#include <libconfig.h>

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#if defined(_WIN32) || defined(__WIN32__) || defined(WIN32) \
  || defined(_WIN64) || defined(__WIN64__) || defined(WIN64)
#if defined(LIBCONFIGSCHEMA_STATIC)
#define LIBCONFIGSCHEMA_API
#elif defined(LIBCONFIGSCHEMA_EXPORTS)
#define LIBCONFIGSCHEMA_API __declspec(dllexport)
#else /* ! LIBCONFIG_EXPORTS */
#define LIBCONFIGSCHEMA_API __declspec(dllimport)
#endif /* LIBCONFIGSCHEMA_STATIC */
#else /* ! WIN32/64 */
#define LIBCONFIGSCHEMA_API
#endif /* WIN32/64 */

typedef struct config_schema_int_constraints_t
{
  int min;
  int max;
  int *variants;
  int int64_ok;
  int float_ok;
} config_schema_int_constraints_t;

typedef struct config_schema_int64_constraints_t
{
  long long min;
  long long max;
  long long *variants;
  int int_ok;
  int float_ok;
} config_schema_int64_constraints_t;

typedef struct config_schema_float_constraints_t
{
  double min;
  double max;
  int int_ok;
  int int64_ok;
} config_schema_float_constraints_t;

typedef struct config_schema_time_interval_constraints_t
{
  config_time_interval_t min;
  config_time_interval_t max;
} config_schema_time_interval_constraints_t;

typedef struct config_schema_string_constraints_t
{
  int minlen;
  int maxlen;
  const char **variants;
  void *regex;
} config_schema_string_constraints_t;

typedef struct config_schema_array_constraints_t
{
  short element_type;
  int minlen;
  int maxlen;
  union {
    config_schema_int_constraints_t int_constraints;
    config_schema_int64_constraints_t int64_constraints;
    config_schema_float_constraints_t float_constraints;
    config_schema_time_interval_constraints_t time_interval_constraints;
    config_schema_string_constraints_t string_constraints;
  } element_constraints;
} config_schema_array_constraints_t;

typedef struct config_schema_list_constraints_t {
  int minlen;
  int maxlen;
  int num_element_types;
  short *element_types;
} config_schema_list_constraints_t;

typedef struct config_schema_group_constraints_t {
  int num_settings;
  struct config_schema_entry_t *settings;
} config_schema_group_constraints_t;
  
typedef struct config_schema_entry_t
{
  const char *name;
  unsigned short type;
  unsigned short required;
  union
  {
    config_schema_int_constraints_t int_constraints;
    config_schema_int64_constraints_t int64_constraints;
    config_schema_float_constraints_t float_constraints;
    config_schema_time_interval_constraints_t time_interval_constraints;
    config_schema_string_constraints_t string_constraints;
    config_schema_array_constraints_t array_constraints;
    config_schema_list_constraints_t list_constraints;
    config_schema_group_constraints_t group_constraints;
  } constraints;
} config_schema_entry_t;

typedef enum {
  // schema errors
  CONFIG_SCHEMA_ERROR_INVALID_TYPE = 1,
  CONFIG_SCHEMA_ERROR_INVALID_ELEMENT_TYPE = 2,
  CONFIG_SCHEMA_ERROR_INVALID_VALUE_RANGE = 3,
  CONFIG_SCHEMA_ERROR_INVALID_LENGTH_RANGE = 4,
  CONFIG_SCHEMA_ERROR_INVALID_VARIANTS = 5,
  CONFIG_SCHEMA_ERROR_INVALID_MEMBER_SETTINGS = 6,
  CONFIG_SCHEMA_ERROR_MISSING_TYPE = 7,
  CONFIG_SCHEMA_ERROR_INVALID_VALUE = 8,
  CONFIG_SCHEMA_ERROR_INVALID_REGEX = 9,
  // validation errors
  CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE = 101,
  CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_VALUE = 102,
  CONFIG_SCHEMA_VALIDATION_ERROR_VALUE_OUT_OF_RANGE = 103,
  CONFIG_SCHEMA_VALIDATION_ERROR_LENGTH_OUT_OF_RANGE = 104,
  CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_ELEMENT_TYPE = 105,
  CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE_NAME = 106,
  CONFIG_SCHEMA_VALIDATION_ERROR_MISSING_MEMBER = 107,
  CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_MEMBERS = 108,
  CONFIG_SCHEMA_VALIDATION_ERROR_PCRE = 109,
} config_schema_error_t;

typedef void (*config_schema_error_fn_t)(config_schema_error_t,
                                         const config_setting_t *);
  
typedef struct config_schema_t
{
  const config_t *config;
  int num_typedefs;
  config_schema_entry_t *typedefs;
  config_schema_entry_t *root;
  config_schema_error_fn_t error_handler;
} config_schema_t;

extern LIBCONFIGSCHEMA_API void config_schema_init(config_schema_t *schema);

extern LIBCONFIGSCHEMA_API int config_schema_read(config_schema_t *schema,
                                                  const config_t *config);

extern LIBCONFIGSCHEMA_API void config_schema_destroy(config_schema_t *schema);

extern LIBCONFIG_API void config_schema_set_error_handler(
    config_schema_t *schema, config_schema_error_fn_t func);

extern LIBCONFIGSCHEMA_API int config_schema_validate(
    const config_schema_t *schema, const config_t *config);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __libconfig_schema_h */
