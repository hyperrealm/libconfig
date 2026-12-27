#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libconfig.h>
#include <libconfigschema.h>

static void error_handler(config_schema_error_t error,
                          const config_setting_t *setting)
{
  const char *path = config_setting_make_path(setting);
  if(strlen(path) == 0)
    path = libconfig_strdup("(root)");

  printf("%s:%d - %s - ",
         config_setting_source_file(setting),
         config_setting_source_line(setting),
        path);

  libconfig_free((void *)path);

  switch(error)
  {
    // schema errors

    case CONFIG_SCHEMA_ERROR_INVALID_TYPE:
      printf("invalid 'type' setting");
      break;

    case CONFIG_SCHEMA_ERROR_INVALID_ELEMENT_TYPE:
      printf("invalid 'elemtype' or 'elemtypes' setting");
      break;

    case CONFIG_SCHEMA_ERROR_INVALID_VALUE_RANGE:
      printf("invalid value range ('min' and/or 'max')");
      break;

    case CONFIG_SCHEMA_ERROR_INVALID_LENGTH_RANGE:
      printf("invalid length range ('minlen' and/or 'maxlen')");
      break;

    case CONFIG_SCHEMA_ERROR_INVALID_VARIANTS:
      printf("invalid 'variants' setting");
      break;

    case CONFIG_SCHEMA_ERROR_INVALID_MEMBER_SETTINGS:
      printf("invalid 'settings' setting");
      break;

    case CONFIG_SCHEMA_ERROR_MISSING_TYPE:
      printf("missing 'type' setting");
      break;

    case CONFIG_SCHEMA_ERROR_INVALID_VALUE:
      printf("invalid value");
      break;

    // validation errors

    case CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE:
      printf("invalid type");
      break;

    case CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_VALUE:
      printf("invalid value");
      break;

    case CONFIG_SCHEMA_VALIDATION_ERROR_VALUE_OUT_OF_RANGE:
      printf("value out of range");
      break;

    case CONFIG_SCHEMA_VALIDATION_ERROR_LENGTH_OUT_OF_RANGE:
      printf("length out of range");
      break;

    case CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_ELEMENT_TYPE:
      printf("invalid element type");
      break;

    case CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_TYPE_NAME:
      printf("invalid type name");
      break;

    case CONFIG_SCHEMA_VALIDATION_ERROR_MISSING_MEMBER:
      printf("missing member");
      break;

    case CONFIG_SCHEMA_VALIDATION_ERROR_INVALID_MEMBERS:
      printf("invalid members");
      break;

    case CONFIG_SCHEMA_VALIDATION_ERROR_PCRE:
      printf("PCRE library error");
      break;

    default:
      printf("unknown error");
      break;
  }

  printf("\n");
}

int main(int argc, char **argv)
{
  config_schema_t schema;
  config_t config, schema_config;
  int result = EXIT_SUCCESS;
  int num_errors;

  if(argc != 3)
  {
    fprintf(stderr, "%s: Usage: %s <schema-file> <config-file>\n",
            *argv, *argv);
    exit(EXIT_FAILURE);
  }

  config_schema_init(&schema);
  config_schema_set_error_handler(&schema, error_handler);

  // load the schema

  config_init(&schema_config);
  if(!config_read_file(&schema_config, argv[1]))
  {
    fprintf(stderr, "%s: Error loading the schema from: %s\n", *argv, argv[1]);
    fprintf(stderr, "%s: %s:%d: %s",
            *argv,
            config_error_file(&schema_config),
            config_error_line(&schema_config),
            config_error_text(&schema_config));
    exit(EXIT_FAILURE);
  }

  // read the schema

  if(!config_schema_read(&schema, &schema_config))
  {
    fprintf(stderr, "%s: Error reading the schema from: %s\n", *argv, argv[1]);
    exit(EXIT_FAILURE);
  }

  // load the configuration

  config_init(&config);
  if(!config_read_file(&config, argv[2]))
  {
    fprintf(stderr, "%s: Error loading the configuration from: %s\n", *argv,
            argv[2]);
    fprintf(stderr, "%s: %s:%d: %s",
            *argv,
            config_error_file(&config),
            config_error_line(&config),
            config_error_text(&config));
    exit(EXIT_FAILURE);
  }

  // validate the configuration

  num_errors = config_schema_validate(&schema, &config);
  if(num_errors)
  {
    fprintf(stderr, "%s: Validation failed - %d error(s)\n", *argv,
            num_errors);
    result = EXIT_FAILURE;
  }
  else
    fprintf(stderr, "%s: Validation succeeded\n", *argv);

  config_destroy(&schema_config);
  config_destroy(&config);
  config_schema_destroy(&schema);

  exit(result);
}
