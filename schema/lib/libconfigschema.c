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

#include "libconfigschema.h"

#include "ac_config.h"

#include "util.h"

#ifdef HAVE_PCRE2
#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#endif

/* ------------------------------------------------------------------------- */

struct validation_context {
  int num_errors;
};

static int __config_schema_validate_setting(const config_schema_t *schema,
                                             const config_schema_entry_t *entry,
                                             const config_setting_t *setting,
                                             struct validation_context *ctx);

static int __config_schema_read_entry(config_schema_t *schema,
                                      config_setting_t *node,
                                      config_schema_entry_t *entry);

static void __config_schema_destroy_entry(config_schema_entry_t *entry);

/* ------------------------------------------------------------------------- */

static int __config_schema_lookup_builtin_type(const char *type)
{
  if(!strcmp(type, "int"))
    return(CONFIG_TYPE_INT);
  else if(!strcmp(type, "int64"))
    return(CONFIG_TYPE_INT64);
  else if(!strcmp(type, "float"))
    return(CONFIG_TYPE_FLOAT);
  else if(!strcmp(type, "bool"))
    return(CONFIG_TYPE_BOOL);
  else if(!strcmp(type, "time_interval"))
    return(CONFIG_TYPE_TIME_INTERVAL);
  else if(!strcmp(type, "string"))
    return(CONFIG_TYPE_STRING);
  else if(!strcmp(type, "array"))
    return(CONFIG_TYPE_ARRAY);
  else if(!strcmp(type, "list"))
    return(CONFIG_TYPE_LIST);
  else if(!strcmp(type, "group"))
    return(CONFIG_TYPE_GROUP);
  else
    return(CONFIG_TYPE_NONE);
}

static void __config_schema_report_error(
    const config_schema_t *schema,
    const config_setting_t *setting,
    config_schema_error_t error)
{
  if(schema->error_handler)
    schema->error_handler(error, setting);
}

/* ------------------------------------------------------------------------- */

static void __config_schema_report_validation_error(
    const config_schema_t *schema,
    struct validation_context *ctx,
    const config_setting_t *setting,
    config_schema_error_t error)
{
  // A NULL validation context suppresses error handling.

  if(ctx)
  {
    ++(ctx->num_errors);
  
    if(schema->error_handler)
      schema->error_handler(error, setting);
  }
}

/* ------------------------------------------------------------------------- */

static int __config_schema_time_interval_lt(config_time_interval_t a,
					    config_time_interval_t b)
{
  return((a.seconds < b.seconds)
	 || ((a.seconds == b.seconds) && (a.nanoseconds < b.nanoseconds)));
}

/* ------------------------------------------------------------------------- */

static int __config_schema_qsort_compare_entries(const void *a, const void *b)
{
  const config_schema_entry_t *entry_a = (const config_schema_entry_t *)a;
  const config_schema_entry_t *entry_b = (const config_schema_entry_t *)b;

  return(strcmp(entry_a->name, entry_b->name));
}

static int __config_schema_bsearch_compare_name(const void *a, const void *b)
{
  const char *name = (const char *)a;
  const config_schema_entry_t *entry = (const config_schema_entry_t *)b;

  // debug("compare strings: '%s', '%s'\n", name, entry->name);

  return(strcmp(name, entry->name));
}

/* ------------------------------------------------------------------------- */

static short __config_schema_lookup_typedef(config_schema_t *schema,
                                            const char *name)
{
  config_schema_entry_t *entry;
  
  debug("__config_schema_lookup_typedef(%s)\n", name);
  debug("num_typedefs: %d\n", schema->num_typedefs);
  
  entry = (config_schema_entry_t *)bsearch(
      (const void *)name,
      (const void *)schema->typedefs,
      (size_t)schema->num_typedefs,
      sizeof(config_schema_entry_t),
      __config_schema_bsearch_compare_name);

  if(!entry)
  {
    debug("NOT FOUND\n");
    return(CONFIG_TYPE_NONE);
  }

  return((short)-((entry - schema->typedefs) + 1));
}

/* ------------------------------------------------------------------------- */

static void __config_schema_destroy_int_constraints(
    config_schema_int_constraints_t *constraints)
{
  __delete(constraints->variants);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_read_int_constraints(
    config_schema_t *schema,
    config_setting_t *node,
    config_schema_int_constraints_t *constraints)
{
  config_setting_t *setting, *elem;
  int nelem, minval = INT32_MIN, maxval = INT32_MAX, i;

  __zero(constraints);
  
  // value range
      
  config_setting_lookup_int(node, "min", &minval);
  config_setting_lookup_int(node, "max", &maxval);

  if(minval > maxval)
  {
    __config_schema_destroy_int_constraints(constraints);
    __config_schema_report_error(schema, node,
                                 CONFIG_SCHEMA_ERROR_INVALID_VALUE_RANGE);
    return(CONFIG_FALSE);
  }
      
  constraints->min = minval;
  constraints->max = maxval;

  // variants
  
  setting = config_setting_get_member(node, "variants");
  if(setting)
  {
    if(config_setting_type(setting) != CONFIG_TYPE_ARRAY)
    {
      __config_schema_report_error(schema, node,
                                   CONFIG_SCHEMA_ERROR_INVALID_VARIANTS);
      __config_schema_destroy_int_constraints(constraints);
      return(CONFIG_FALSE);
    }
    
    nelem = config_setting_length(setting);
    if(nelem == 0)
    {
      __config_schema_report_error(schema, node,
                                   CONFIG_SCHEMA_ERROR_INVALID_VARIANTS);
      __config_schema_destroy_int_constraints(constraints);
      return(CONFIG_FALSE);
    }

    constraints->variants = __newa(int, nelem);
    for(i = 0; i < nelem; ++i)
    {
      elem = config_setting_get_elem(setting, i);
      if(config_setting_type(elem) != CONFIG_TYPE_INT)
      {
      __config_schema_report_error(schema, node,
                                   CONFIG_SCHEMA_ERROR_INVALID_VARIANTS);
        __config_schema_destroy_int_constraints(constraints);
        return(CONFIG_FALSE);
      }

      constraints->variants[i] = config_setting_get_int(elem);
    }
  }
    
  // conversion flags
    
  config_setting_lookup_bool(node, "int64_ok",
			     &(constraints->int64_ok));
  config_setting_lookup_bool(node, "float_ok",
			     &(constraints->float_ok));

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static void __config_schema_destroy_int64_constraints(
    config_schema_int64_constraints_t *constraints)
{
  __delete(constraints->variants);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_read_int64_constraints(
    config_schema_t *schema,
    config_setting_t *node,
    config_schema_int64_constraints_t *constraints)
{
  config_setting_t *setting, *elem;
  int nelem, i;
  long long minval = INT64_MIN, maxval = INT64_MAX;
  
  // value range
      
  config_setting_lookup_int64(node, "min", &minval);
  config_setting_lookup_int64(node, "max", &maxval);

  if(minval > maxval)
    return(CONFIG_FALSE);
      
  constraints->min = minval;
  constraints->max = maxval;

  // variants

  setting = config_setting_get_member(node, "variants");
  if(setting)
  {
    if(config_setting_type(setting) != CONFIG_TYPE_ARRAY)
    {
      __config_schema_report_error(schema, node,
                                   CONFIG_SCHEMA_ERROR_INVALID_VARIANTS);
      return(CONFIG_FALSE);
    }

    nelem = config_setting_length(setting);
    if(nelem == 0)
    {
      __config_schema_report_error(schema, node,
                                   CONFIG_SCHEMA_ERROR_INVALID_VARIANTS);      
      return(CONFIG_FALSE);
    }

    constraints->variants = __newa(long long, nelem);
    for(i = 0; i < nelem; ++i)
    {
      elem = config_setting_get_elem(setting, i);
      if(config_setting_type(elem) != CONFIG_TYPE_INT64)
      {
        __config_schema_destroy_int64_constraints(constraints);
        __config_schema_report_error(schema, node,
                                     CONFIG_SCHEMA_ERROR_INVALID_VARIANTS);
        return(CONFIG_FALSE);
      }

      constraints->variants[i] = config_setting_get_int64(elem);
    }
  }

  // conversion flags

  config_setting_lookup_bool(node, "int_ok",
			     &(constraints->int_ok));
  config_setting_lookup_bool(node, "float_ok",
			     &(constraints->float_ok));
      
  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_read_float_constraints(
    config_schema_t *schema,
    config_setting_t *node,
    config_schema_float_constraints_t *constraints)
{
  double minval = DBL_MIN, maxval = DBL_MAX;

  // value range
  
  config_setting_lookup_float(node, "min", &minval);
  config_setting_lookup_float(node, "max", &maxval);

  if(minval > maxval)
  {
    __config_schema_report_error(schema, node,
                                 CONFIG_SCHEMA_ERROR_INVALID_VALUE_RANGE);
    return(CONFIG_FALSE);
  }
      
  constraints->min = minval;
  constraints->max = maxval;

  // conversion flags

  config_setting_lookup_bool(node, "int_ok",
			     &(constraints->int_ok));
  config_setting_lookup_bool(node, "int64_ok",
			     &(constraints->int64_ok));

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_read_time_interval_constraints(
    config_schema_t *schema,
    config_setting_t *node,
    config_schema_time_interval_constraints_t *constraints)
{
  config_time_interval_t minval = { 0, 0 }, maxval = { INT64_MAX, 999999999 };

  config_setting_lookup_time_interval(node, "min", &minval);
  config_setting_lookup_time_interval(node, "max", &maxval);

  if(__config_schema_time_interval_lt(maxval, minval))
  {
    __config_schema_report_error(schema, node,
                                 CONFIG_SCHEMA_ERROR_INVALID_VALUE_RANGE);
    return(CONFIG_FALSE);
  }
  
  constraints->min = minval;
  constraints->max = maxval;

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static void __config_schema_destroy_string_constraints(
    config_schema_string_constraints_t *constraints)
{
  __delete(constraints->variants);

#ifdef HAVE_PCRE2

  if(constraints->regex)
    pcre2_code_free((pcre2_code *)constraints->regex);

#endif // HAVE_PCRE2
}

/* ------------------------------------------------------------------------- */

static int __config_schema_read_string_constraints(
    config_schema_t *schema,
    config_setting_t *node,
    config_schema_string_constraints_t *constraints)
{
  int minlen = 0, maxlen = INT32_MAX, nelem, i;
  config_setting_t *setting, *elem;
#ifdef HAVE_PCRE2
  const char *regex_pattern;
#endif // HAVE_PCRE2
  
  // length range
     
      
  config_setting_lookup_int(node, "minlen", &minlen);
  config_setting_lookup_int(node, "maxlen", &maxlen);

  if((minlen < 0) || (maxlen < 0) || (minlen > maxlen))
  {
    __config_schema_report_error(schema, node,
                                 CONFIG_SCHEMA_ERROR_INVALID_LENGTH_RANGE);
    return(CONFIG_FALSE);
  }

  constraints->minlen = minlen;
  constraints->maxlen = maxlen;

  // variants

  setting = config_setting_get_member(node, "variants");
  if(setting)
  {
    if(config_setting_type(setting) != CONFIG_TYPE_ARRAY)
    {
      __config_schema_report_error(schema, node,
                                   CONFIG_SCHEMA_ERROR_INVALID_VARIANTS);
      return(CONFIG_FALSE);
    }

    nelem = config_setting_length(setting);
    if(nelem == 0)
    {
      __config_schema_report_error(schema, node,
                                   CONFIG_SCHEMA_ERROR_INVALID_VARIANTS);
      return(CONFIG_FALSE);
    }

    constraints->variants = __newa(const char *, nelem + 1);
    for(i = 0; i < nelem; ++i)
    {
      elem = config_setting_get_elem(setting, i);
      if(config_setting_type(elem) != CONFIG_TYPE_STRING)
      {
        __config_schema_report_error(schema, node,
                                     CONFIG_SCHEMA_ERROR_INVALID_VARIANTS);
        __config_schema_destroy_string_constraints(constraints);
        return(CONFIG_FALSE);
      }

      constraints->variants[i] = config_setting_get_string(elem);
    }
  }
      
  // regex

#ifdef HAVE_PCRE2
  
  if(config_setting_lookup_string(node, "regex", &regex_pattern))
  {
    int regex_error;
    PCRE2_SIZE regex_error_offset;
    pcre2_code *regex;

    regex = pcre2_compile(
        (PCRE2_SPTR)regex_pattern, /* the pattern */
        PCRE2_ZERO_TERMINATED,     /* indicates pattern is zero-terminated */
        0,                         /* default options (e.g., PCRE2_CASELESS) */
        &regex_error,              /* for error number */
        &regex_error_offset,       /* for error offset */
        NULL                       /* use default compile context */
    );

    if(!regex)
    {
      __config_schema_report_error(schema, node,
                                   CONFIG_SCHEMA_ERROR_INVALID_REGEX);
      __config_schema_destroy_string_constraints(constraints);
      return(CONFIG_FALSE);
    }

    constraints->regex = (void *)regex;
  }

#endif // HAVE_PCRE2

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_read_array_constraints(
    config_schema_t *schema,
    config_setting_t *node,
    config_schema_array_constraints_t *constraints)
{      
  int minlen = 0, maxlen = INT32_MAX, type;
  const char *elem_type;

  // length range
  
  config_setting_lookup_int(node, "minlen", &minlen);
  config_setting_lookup_int(node, "maxlen", &maxlen);

  if((minlen < 0) || (maxlen < 0) || (minlen > maxlen))
  {
    __config_schema_report_error(schema, node,
                                 CONFIG_SCHEMA_ERROR_INVALID_LENGTH_RANGE);
    return(CONFIG_FALSE);
  }

  constraints->minlen = minlen;
  constraints->maxlen = maxlen;

  // element type

  if(!config_setting_lookup_string(node, "elemtype", &elem_type))
  {
    __config_schema_report_error(schema, node,
                                 CONFIG_SCHEMA_ERROR_INVALID_ELEMENT_TYPE);
    return(CONFIG_FALSE);
  }

  type = __config_schema_lookup_builtin_type(elem_type);
  if(type == CONFIG_TYPE_NONE)
    type = __config_schema_lookup_typedef(schema, elem_type);

  if(type == CONFIG_TYPE_NONE)
  {
    __config_schema_report_error(schema, node,
                                 CONFIG_SCHEMA_ERROR_INVALID_ELEMENT_TYPE);
    return(CONFIG_FALSE);
  }
  
  constraints->element_type = type;

  switch(constraints->element_type)
  {
    case CONFIG_TYPE_INT:
      if(!__config_schema_read_int_constraints(
             schema, node,
             &(constraints->element_constraints.int_constraints)))
        return(CONFIG_FALSE);
      
      break;
	  
    case CONFIG_TYPE_INT64:
      if(!__config_schema_read_int64_constraints(
             schema, node,
             &(constraints->element_constraints.int64_constraints)))
        return(CONFIG_FALSE);

      break;
      
    case CONFIG_TYPE_FLOAT:
      if(!__config_schema_read_float_constraints(
             schema, node,
             &(constraints->element_constraints.float_constraints)))
        return(CONFIG_FALSE);
      
      break;

    case CONFIG_TYPE_TIME_INTERVAL:
      if(!__config_schema_read_time_interval_constraints(
             schema, node,
             &(constraints->element_constraints.time_interval_constraints)))
        return(CONFIG_FALSE);
      
      break;
      
    case CONFIG_TYPE_STRING:
      if(!__config_schema_read_string_constraints(
             schema, node,
             &(constraints->element_constraints.string_constraints)))
        return(CONFIG_FALSE);
      
      break;

    case CONFIG_TYPE_BOOL:
      break;
  }

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static void __config_schema_destroy_array_constraints(
    config_schema_array_constraints_t *constraints)
{
  switch(constraints->element_type)
  {
    case CONFIG_TYPE_INT:
      __config_schema_destroy_int_constraints(
          &(constraints->element_constraints.int_constraints));
      break;

    case CONFIG_TYPE_INT64:
      __config_schema_destroy_int64_constraints(
          &(constraints->element_constraints.int64_constraints));
      break;

    case CONFIG_TYPE_FLOAT:
    case CONFIG_TYPE_TIME_INTERVAL:
    case CONFIG_TYPE_BOOL:
      break;

    case CONFIG_TYPE_STRING:
      __config_schema_destroy_string_constraints(
          &(constraints->element_constraints.string_constraints));
      break;
  }
}

/* ------------------------------------------------------------------------- */


static void __config_schema_destroy_list_constraints(
    config_schema_list_constraints_t *constraints)
{
  __delete(constraints->element_types);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_read_list_constraints(
    config_schema_t *schema,
    config_setting_t *node,
    config_schema_list_constraints_t *constraints)
{      
  int minlen = 0, maxlen = INT32_MAX, nelem, i;
  config_setting_t *setting, *elem;
  const char *name;
  short elem_type;

  // length range
  
  config_setting_lookup_int(node, "minlen", &minlen);
  config_setting_lookup_int(node, "maxlen", &maxlen);

  if((minlen < 0) || (maxlen < 0) || (minlen > maxlen))
  {
    __config_schema_report_error(schema, node,
                                 CONFIG_SCHEMA_ERROR_INVALID_LENGTH_RANGE);
    return(CONFIG_FALSE);
  }

  constraints->minlen = minlen;
  constraints->maxlen = maxlen;

  // element types

  setting = config_setting_get_member(node, "elemtypes");
  if(setting)
  {
    if(config_setting_type(setting) != CONFIG_TYPE_ARRAY)
    {
      __config_schema_report_error(schema, node,
                                   CONFIG_SCHEMA_ERROR_INVALID_ELEMENT_TYPE);
      return(CONFIG_FALSE);
    }

    nelem = config_setting_length(setting);
    constraints->num_element_types = nelem;

    if(nelem > 0)
    {
      constraints->element_types = __newa(short, nelem);
      for(i = 0; i < nelem; ++i)
      {
        elem = config_setting_get_elem(setting, i);
        
        if(config_setting_type(elem) != CONFIG_TYPE_STRING)
        {
          __config_schema_destroy_list_constraints(constraints);
          __config_schema_report_error(schema, node,
                                       CONFIG_SCHEMA_ERROR_INVALID_ELEMENT_TYPE);
          return(CONFIG_FALSE);
        }
        
        name = config_setting_name(elem);
        
        elem_type = __config_schema_lookup_builtin_type(name);
        if(elem_type == CONFIG_TYPE_NONE)
          elem_type = __config_schema_lookup_typedef(schema, name);
        
        if(elem_type == CONFIG_TYPE_NONE)
        {
          __config_schema_destroy_list_constraints(constraints);
          __config_schema_report_error(schema, node,
                                       CONFIG_SCHEMA_ERROR_INVALID_ELEMENT_TYPE);
          return(CONFIG_FALSE);
        }
        
        constraints->element_types[i] = elem_type;
      }
    }
  }

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static void __config_schema_destroy_group_constraints(
    config_schema_group_constraints_t *constraints)
{
  int i;

  for(i = 0; i < constraints->num_settings; ++i)
    __config_schema_destroy_entry(&(constraints->settings[i]));
    
  __delete(constraints->settings);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_read_group_constraints(
    config_schema_t *schema,
    config_setting_t *node,
    config_schema_group_constraints_t *constraints)
{
  config_setting_t *setting, *elem;
  int nelem, i;

  // members
  
  setting = config_setting_get_member(node, "settings");
  if(!setting)
  {
    __config_schema_report_error(schema, node,
                                 CONFIG_SCHEMA_ERROR_INVALID_MEMBER_SETTINGS);
    return(CONFIG_FALSE);
  }

  if(config_setting_type(setting) != CONFIG_TYPE_GROUP)
  {
    __config_schema_report_error(schema, node,
                                 CONFIG_SCHEMA_ERROR_INVALID_MEMBER_SETTINGS);
    return(CONFIG_FALSE);
  }

  nelem = config_setting_length(setting);
  if(nelem == 0)
  {
    __config_schema_report_error(schema, node,
                                 CONFIG_SCHEMA_ERROR_INVALID_MEMBER_SETTINGS);
    return(CONFIG_FALSE);
  }

  constraints->num_settings = nelem;
  constraints->settings = __newa(config_schema_entry_t, nelem);
  for(i = 0; i < nelem; ++i)
  {
    elem = config_setting_get_elem(setting, i);
    if(!__config_schema_read_entry(schema, elem, &(constraints->settings[i])))
    {
     __config_schema_destroy_group_constraints(constraints);
     return(CONFIG_FALSE);
    }
  }
  
  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_read_entry(config_schema_t *schema,
                                      config_setting_t *node,
                                      config_schema_entry_t *entry)
{
  config_setting_t *setting;
  const char *type, *name;
  int type_id;

  // name

  name = config_setting_name(node);
  entry->name = name;
  
  // type
  
  setting = config_setting_get_member(node, "type");
  if(!setting || (config_setting_type(setting) != CONFIG_TYPE_STRING))
  {
    __config_schema_report_error(schema, node,
                                 CONFIG_SCHEMA_ERROR_MISSING_TYPE);
    return(CONFIG_FALSE);
  }

  type = config_setting_get_string(setting);
  type_id = __config_schema_lookup_builtin_type(type);

  if(type_id == CONFIG_TYPE_NONE)
    type_id = __config_schema_lookup_typedef(schema, type);

  if(type_id == CONFIG_TYPE_NONE)
  {
    __config_schema_report_error(schema, node,
                                 CONFIG_SCHEMA_ERROR_INVALID_TYPE);
    return(CONFIG_FALSE);
  }
  
  // required

  entry->type = type_id;
  
  setting = config_setting_get_member(node, "required");
  if(setting)
  {
    if(config_setting_type(setting) != CONFIG_TYPE_BOOL)
    {
      __config_schema_report_error(schema, node,
                                   CONFIG_SCHEMA_ERROR_INVALID_VALUE);
      return(CONFIG_FALSE);
    }

    entry->required = config_setting_get_bool(setting);
  }
  else
    entry->required = CONFIG_FALSE;

  // constraints
  
  switch(entry->type)
  {
    case CONFIG_TYPE_INT:
      if(!__config_schema_read_int_constraints(
             schema, node,
             &(entry->constraints.int_constraints)))
        return(CONFIG_FALSE);
      
      break;

    case CONFIG_TYPE_INT64:
      if(!__config_schema_read_int64_constraints(
             schema, node,
             &(entry->constraints.int64_constraints)))
        return(CONFIG_FALSE);
      
      break;

    case CONFIG_TYPE_FLOAT:
      if(!__config_schema_read_int64_constraints(
             schema, node,
             &(entry->constraints.int64_constraints)))
        return(CONFIG_FALSE);
      
      break;

    case CONFIG_TYPE_BOOL:
      // booleans have no constraints
      break;

    case CONFIG_TYPE_TIME_INTERVAL:
      if(!__config_schema_read_time_interval_constraints(
             schema, node,
             &(entry->constraints.time_interval_constraints)))
        return(CONFIG_FALSE);

      break;

    case CONFIG_TYPE_STRING:
      if(!__config_schema_read_string_constraints(
             schema, node,
             &(entry->constraints.string_constraints)))
        return(CONFIG_FALSE);
      
      break;

    case CONFIG_TYPE_ARRAY:
      if(!__config_schema_read_array_constraints(
             schema, node,
             &(entry->constraints.array_constraints)))
        return(CONFIG_FALSE);
      
      break;

    case CONFIG_TYPE_LIST:
      if(!__config_schema_read_list_constraints(
             schema, node,
             &(entry->constraints.list_constraints)))
        return(CONFIG_FALSE);
      
      break;
      
    case CONFIG_TYPE_GROUP:
    {
      if(!__config_schema_read_group_constraints(
             schema, node,
             &(entry->constraints.group_constraints)))
        return(CONFIG_FALSE);
      
      break;
    }
  }

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static void __config_schema_destroy_entry(config_schema_entry_t *entry)
{
  switch(entry->type)
  {
    case CONFIG_TYPE_INT:
      __config_schema_destroy_int_constraints(
          &(entry->constraints.int_constraints));
      break;

    case CONFIG_TYPE_INT64:
      __config_schema_destroy_int64_constraints(
          &(entry->constraints.int64_constraints));
      break;

    case CONFIG_TYPE_FLOAT:
    case CONFIG_TYPE_BOOL:
    case CONFIG_TYPE_TIME_INTERVAL:
      // these types have no heap-allocated constraints
      break;

    case CONFIG_TYPE_STRING:
      __config_schema_destroy_string_constraints(
          &(entry->constraints.string_constraints));
      break;

    case CONFIG_TYPE_ARRAY:
      __config_schema_destroy_array_constraints(
          &(entry->constraints.array_constraints));
      break;

    case CONFIG_TYPE_LIST:
      __config_schema_destroy_list_constraints(
          &(entry->constraints.list_constraints));
      break;

    case CONFIG_TYPE_GROUP:
      __config_schema_destroy_group_constraints(
          &(entry->constraints.group_constraints));
      break;
  }
}

/* ------------------------------------------------------------------------- */

static int __config_schema_read_schema(config_schema_t *schema)
{
  config_setting_t *setting, *elem;
  config_schema_entry_t *entry;
  int nelem, i;

  debug("in __config_schema_read_schema()");

  // Read typedefs

  setting = config_lookup(schema->config, "typedefs");
  if(setting)
  {
    if(config_setting_type(setting) != CONFIG_TYPE_GROUP)
    {
      debug("'typedefs' is not a group");
      return(CONFIG_FALSE);
    }
  }

  nelem = config_setting_length(setting);
  if(nelem > 0)
  {
    schema->num_typedefs = nelem;
    schema->typedefs = __newa(config_schema_entry_t, nelem);
    for(i = 0; i < nelem; ++i)
    {
      debug("reading typedef #%i\n", i);

      entry = &(schema->typedefs[i]);
      
      elem = config_setting_get_elem(setting, i);
      if(config_setting_type(elem) != CONFIG_TYPE_GROUP)
        return(CONFIG_FALSE);

      entry->name = config_setting_name(elem);

      debug("name: %s\n", entry->name);

      // Check for name of built-in type.
      if(__config_schema_lookup_builtin_type(entry->name))
        return(CONFIG_FALSE);

      if(!__config_schema_read_entry(NULL, elem, entry))
      {
        
        return(CONFIG_FALSE);
      }

      debug("typedef name: %s\n", entry->name);
      debug("done reading typedef #%i\n", i);
    }

    // sort the typedefs by name
    qsort(schema->typedefs,
          nelem,
          sizeof(config_schema_entry_t),
          __config_schema_qsort_compare_entries);
  }

  // Read schema

  schema->root = __new(config_schema_entry_t);
  schema->root->name = NULL;
  schema->root->type = CONFIG_TYPE_GROUP;

  if(!__config_schema_read_group_constraints(
         schema,
         config_root_setting(schema->config),
         &(schema->root->constraints.group_constraints)))
  {
    return(CONFIG_FALSE);
  }

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static config_schema_entry_t *__config_schema_get_typedef_entry(
    const config_schema_t *schema,
    short typedef_id)
{
  int index = -(int)(typedef_id + 1);
  
  if((index < 0) || (index >= schema->num_typedefs))
    return(NULL);

  return(&(schema->typedefs[index]));
}

/* ------------------------------------------------------------------------- */

static int __config_schema_validate_int_setting(
    const config_schema_t *schema,
    const config_setting_t *setting,
    const config_schema_int_constraints_t *constraints,
    struct validation_context *ctx)
{
  const int type = config_setting_type(setting);
  int value;

  debug("__config_schema_validate_int_setting() - type=%d\n", type);
  
  if((type == CONFIG_TYPE_INT)
     || ((type == CONFIG_TYPE_INT64) && constraints->int64_ok)
     || ((type == CONFIG_TYPE_FLOAT) && constraints->float_ok))
  {
    if(!config_setting_get_int_safe(setting, &value))
    {
      __config_schema_report_validation_error(
          schema, ctx, setting,
          CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE);
      return(CONFIG_FALSE);
    }
  }
  else
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE);
    return(CONFIG_FALSE);
  }

  if((value < constraints->min) || (value > constraints->max))
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_VALUE_OUT_OF_RANGE);
    return(CONFIG_FALSE);
  }

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_validate_int64_setting(
    const config_schema_t *schema,
    const config_setting_t *setting,
    const config_schema_int64_constraints_t *constraints,
    struct validation_context *ctx)
{
  const int type = config_setting_type(setting);
  long long value;
  
  if((type == CONFIG_TYPE_INT64)
     || ((type == CONFIG_TYPE_INT) && constraints->int_ok)
     || ((type == CONFIG_TYPE_FLOAT) && constraints->float_ok))
  {
    if(!config_setting_get_int64_safe(setting, &value))
    {
      __config_schema_report_validation_error(
          schema, ctx, setting,
          CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE);
      return(CONFIG_FALSE);
    }
  }

  if((value < constraints->min) || (value > constraints->max))
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_VALUE_OUT_OF_RANGE);
    return(CONFIG_FALSE);
  }

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_validate_float_setting(
    const config_schema_t *schema,
    const config_setting_t *setting,
    const config_schema_float_constraints_t *constraints,
    struct validation_context *ctx)
{
  const int type = config_setting_type(setting);
  double value;
  
  if((type == CONFIG_TYPE_FLOAT)
     || ((type == CONFIG_TYPE_INT) && constraints->int_ok)
     || ((type == CONFIG_TYPE_INT64) && constraints->int64_ok))
  {
    if(!config_setting_get_float_safe(setting, &value))
    {
      __config_schema_report_validation_error(
          schema, ctx, setting,
          CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE);
      return(CONFIG_FALSE);
    }
  }

  if((value < constraints->min) || (value > constraints->max))
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_VALUE_OUT_OF_RANGE);
    return(CONFIG_FALSE);
  }

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_validate_time_interval_setting(
    const config_schema_t *schema,
    const config_setting_t *setting,
    const config_schema_time_interval_constraints_t *constraints,
    struct validation_context *ctx)
{
  config_time_interval_t value;

  if(!config_setting_get_time_interval_safe(setting, &value))
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE);
    return(CONFIG_FALSE);
  }

  if(__config_schema_time_interval_lt(value, constraints->min)
     || __config_schema_time_interval_lt(constraints->max, value))
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_VALUE_OUT_OF_RANGE);
    return(CONFIG_FALSE);
  }

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_validate_bool_setting(
    const config_schema_t *schema,
    const config_setting_t *setting,
    struct validation_context *ctx)
{
  const int type = config_setting_type(setting);

  if(type != CONFIG_TYPE_TIME_INTERVAL)
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE);
    return(CONFIG_FALSE);
  }

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_validate_string_setting(
    const config_schema_t *schema,
    const config_setting_t *setting,
    const config_schema_string_constraints_t *constraints,
    struct validation_context *ctx)
{
  const char *value;
  const char **p;
  int len, found = CONFIG_FALSE;

  if(!config_setting_get_string_safe(setting, &value))
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE);
    return(CONFIG_FALSE);
  }

  len = strlen(value);

  if((len < constraints->minlen) || (len > constraints->maxlen))
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_LENGTH_OUT_OF_RANGE);
    return(CONFIG_FALSE);
  }

  debug("validating string setting %s\n", config_setting_name(setting));
  
  if(constraints->variants)
  {
    for(p = constraints->variants; *p; ++p)
    {
      if(!strcmp(*p, value))
      {
        found = CONFIG_TRUE;
        break;
      }
    }

    if(!found)
    {
      __config_schema_report_validation_error(
          schema, ctx, setting,
          CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_VALUE);
      return(CONFIG_FALSE);
    }
  }

#ifdef HAVE_PCRE2
  
  else if(constraints->regex)
  {
    int rc;
    pcre2_match_data *match_data = pcre2_match_data_create(1, NULL);
    
    if(!match_data)
    {
      __config_schema_report_validation_error(
          schema, ctx, setting,
          CONFIG_SCHEMA_VALIDATION_ERROR_PCRE);
      return(CONFIG_FALSE);
    }
      
    rc = pcre2_match((pcre2_code *)constraints->regex,
                     (PCRE2_SPTR)value, /* the subject string */
                     len,               /* length of the subject */
                     0,                 /* start at offset 0 in the subject */
                     0,                 /* default options */
                     match_data,        /* block for storing the result */
                     NULL               /* use default match context */
                    );
    pcre2_match_data_free(match_data);

    if(rc < 0)
    {
      __config_schema_report_validation_error(
          schema, ctx, setting,
          CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_VALUE);
      return(CONFIG_FALSE);
    }
  }

#endif // HAVE_PCRE2

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_validate_array_setting(
    const config_schema_t *schema,
    const config_setting_t *setting,
    const config_schema_array_constraints_t *constraints,
    struct validation_context *ctx)
{
  const int type = config_setting_type(setting);
  config_setting_t *elem;
  int nelem, i, elements_ok = CONFIG_TRUE;

  debug("validating array setting \"%s\"\n", config_setting_name(setting));
  
  if(type != CONFIG_TYPE_ARRAY)
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE);
    return(CONFIG_FALSE);
  }

  nelem = config_setting_length(setting);

  if((nelem < constraints->minlen) | (nelem > constraints->maxlen))
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_LENGTH_OUT_OF_RANGE);
    return(CONFIG_FALSE);
  }

  if(nelem > 0)
  {
    for(i = 0; i < nelem; ++i)
    {
      int element_ok;

      elem = config_setting_get_elem(setting, i);

      switch(constraints->element_type)
      {
        case CONFIG_TYPE_INT:
          element_ok = __config_schema_validate_int_setting(
              schema,
              elem,
              &(constraints->element_constraints.int_constraints),
              ctx);
          break;

        case CONFIG_TYPE_INT64:
          element_ok = __config_schema_validate_int64_setting(
              schema,
              elem,
              &(constraints->element_constraints.int64_constraints),
              ctx);
          break;
    
        case CONFIG_TYPE_FLOAT:
          element_ok = __config_schema_validate_float_setting(
              schema,
              elem,
              &(constraints->element_constraints.float_constraints),
              ctx);
          break;

        case CONFIG_TYPE_TIME_INTERVAL:
          element_ok = __config_schema_validate_time_interval_setting(
              schema,
              elem,
              &(constraints->element_constraints.time_interval_constraints),
              ctx);
          break;

        case CONFIG_TYPE_STRING:
          element_ok = __config_schema_validate_time_interval_setting(
              schema,
              elem,
              &(constraints->element_constraints.time_interval_constraints),
              ctx);
          break;

        case CONFIG_TYPE_BOOL:
          element_ok = __config_schema_validate_bool_setting(
              schema,
              elem,
              ctx);
          break;

        default:
        {
          config_schema_entry_t *typedef_entry =
            __config_schema_get_typedef_entry(schema,
                                              constraints->element_type);
          if(typedef_entry)
            element_ok = __config_schema_validate_setting(schema, typedef_entry,
                                                          elem, ctx);
          else
          {
            element_ok = false;
            __config_schema_report_validation_error(
                schema, ctx, setting,
                CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE_NAME);
          }
        }
      }

      if(!element_ok)
        elements_ok = CONFIG_FALSE;
    }
  }

  return(elements_ok);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_validate_list_setting(
    const config_schema_t *schema,
    const config_setting_t *setting,
    const config_schema_list_constraints_t *constraints,
    struct validation_context *ctx)
{
  const int type = config_setting_type(setting);
  config_setting_t *elem;
  int nelem, i, j, elemtype, elements_ok = CONFIG_TRUE;

  if(type != CONFIG_TYPE_LIST)
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE);
    return(CONFIG_FALSE);
  }

  nelem = config_setting_length(setting);

  if((nelem < constraints->minlen) || (nelem > constraints->maxlen))
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_LENGTH_OUT_OF_RANGE);
    return(CONFIG_FALSE);
  }

  if(nelem > 0)
  {
    for(i = 0; i < nelem; ++i)
    {
      int matched = CONFIG_FALSE;

      elem = config_setting_get_elem(setting, i);
      elemtype = config_setting_type(elem);

      // We need to find a matching element type. If it's a built-in type,
      // we're done; if it's a  typedef entry, validate using that by calling
      // __config_schema_validate_setting()
      
      for(j = 0; j < constraints->num_element_types; ++j)
      {
        short candidate_elem_type = constraints->element_types[j];

        if(candidate_elem_type == elemtype)
        {
          matched = CONFIG_TRUE;
          break;
        }
        else if(candidate_elem_type < 0)
        {
          // it's a typedef.
          config_schema_entry_t *typedef_entry =
            __config_schema_get_typedef_entry(schema,
                                              candidate_elem_type);
          if(typedef_entry)
          {
            if(__config_schema_validate_setting(schema, typedef_entry, elem,
                                                NULL))
            {
              matched = CONFIG_TRUE;
              break;
            }
          }
        }
      }

      if(!matched)
      {
        elements_ok = CONFIG_FALSE;
        __config_schema_report_validation_error(
            schema, ctx, elem,
            CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_ELEMENT_TYPE);
      }
    }
  }

  return(elements_ok);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_validate_group_setting(
    const config_schema_t *schema,
    const config_setting_t *setting,
    const config_schema_group_constraints_t *constraints,
    struct validation_context *ctx)
{
  int nmemb, i, elements_ok = CONFIG_TRUE, elements_found = 0;
  config_setting_t *memb;
  
  debug("__config_schema_validate_group_setting()\n");

  nmemb = config_setting_length(setting);

  debug("nmemb: %d\n", nmemb);

  for(i = 0; i < constraints->num_settings; ++i)
  {
    const config_schema_entry_t *entry = &(constraints->settings[i]);
    debug("looking for member '%s'\n", entry->name);
    memb = config_setting_get_member(setting, entry->name);
    if(!memb)
    {
      debug("NOT FOUND\n");
      elements_ok = CONFIG_FALSE;
      __config_schema_report_validation_error(
          schema, ctx, setting,
          CONFIG_SCHEMA_VALIDATION_ERROR_MISSING_MEMBER);
      continue;
    }

    ++elements_found;

    if(!__config_schema_validate_setting(schema, entry, memb, ctx))
      elements_ok = CONFIG_FALSE;
  }

  if(nmemb > elements_found)
  {
    __config_schema_report_validation_error(
        schema, ctx, setting,
        CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_MEMBERS);
    elements_ok = CONFIG_FALSE;
  }

  return(elements_ok);
}

/* ------------------------------------------------------------------------- */

static int __config_schema_validate_setting(const config_schema_t *schema,
                                            const config_schema_entry_t *entry,
                                            const config_setting_t *setting,
                                            struct validation_context *ctx)
{
  debug("config_schema_validate_setting '%s'\n", config_setting_name(setting));
  
  switch(entry->type)
  {
    case CONFIG_TYPE_INT:
      return(__config_schema_validate_int_setting(
                 schema,
                 setting,
                 &(entry->constraints.int_constraints),
                 ctx));
      
    case CONFIG_TYPE_INT64:
      return(__config_schema_validate_int64_setting(
                 schema,
                 setting,
                 &(entry->constraints.int64_constraints),
                 ctx));

    case CONFIG_TYPE_FLOAT:
      return(__config_schema_validate_float_setting(
                 schema,
                 setting,
                 &(entry->constraints.float_constraints),
                 ctx));

    case CONFIG_TYPE_TIME_INTERVAL:
      return(__config_schema_validate_time_interval_setting(
                 schema,
                 setting,
                 &(entry->constraints.time_interval_constraints),
                 ctx));

    case CONFIG_TYPE_STRING:
      return(__config_schema_validate_string_setting(
                 schema,
                 setting,
                 &(entry->constraints.string_constraints),
                 ctx));

    case CONFIG_TYPE_BOOL:
      return(__config_schema_validate_bool_setting(schema, setting, ctx));

    case CONFIG_TYPE_ARRAY:
      return(__config_schema_validate_array_setting(
                 schema,
                 setting,
                 &(entry->constraints.array_constraints),
                 ctx));
  
    case CONFIG_TYPE_LIST:
      return(__config_schema_validate_list_setting(
                 schema,
                 setting,
                 &(entry->constraints.list_constraints),
                 ctx));

    case CONFIG_TYPE_GROUP:
      return(__config_schema_validate_group_setting(
                 schema,
                 setting,
                 &(entry->constraints.group_constraints),
                 ctx));

    default:
    {
      config_schema_entry_t *typedef_entry =
        __config_schema_get_typedef_entry(schema, entry->type);
      if(!typedef_entry)
      {
        __config_schema_report_validation_error(
            schema, ctx, setting,
            CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE);
        return(CONFIG_FALSE);
      }

      return(__config_schema_validate_setting(schema, typedef_entry, setting,
                                              ctx));
    }
  }

  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

void config_schema_init(config_schema_t *schema)
{
  __zero(schema);
}

/* ------------------------------------------------------------------------- */

void config_schema_destroy(config_schema_t *schema)
{
  int i;

  if(schema->typedefs)
  {
    for(i = 0; i < schema->num_typedefs; ++i)
      __config_schema_destroy_entry(&(schema->typedefs[i]));

    __delete(schema->typedefs);
    schema->typedefs = NULL;
    schema->num_typedefs = 0;
  }

  if(schema->root)
  {
    __config_schema_destroy_entry(schema->root);
    schema->root = NULL;
  }

  schema->config = NULL;
}

/* ------------------------------------------------------------------------- */

int config_schema_read(config_schema_t *schema, const config_t *config)
{
  schema->config = config;
    
  if(!__config_schema_read_schema(schema))
  {
    config_schema_destroy(schema);
    return(CONFIG_FALSE);
  }
  
  return(CONFIG_TRUE);
}

/* ------------------------------------------------------------------------- */

int config_schema_validate(const config_schema_t *schema,
                           const config_t *config)
{
  struct validation_context context;
  __zero(&context);

  (void)__config_schema_validate_setting(schema,
                                         schema->root,
                                         config_root_setting(config),
                                         &context);

  return(context.num_errors);
}

/* ------------------------------------------------------------------------- */

void config_schema_set_error_handler(config_schema_t *schema,
                                     config_schema_error_fn_t func)
{
  schema->error_handler = func;
}

/* ------------------------------------------------------------------------- */
