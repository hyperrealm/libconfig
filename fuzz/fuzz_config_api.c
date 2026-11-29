/*
 * fuzz_config_api.c -- fuzzer for the libconfig C API.
 *
 * Complements fuzz_config_read.c by driving more of the API on a parsed
 * tree: parser and writer options, typed setters and getters, *_elem
 * accessors, path lookups, element removal, output formats, hooks and
 * destructors, and a config_write() -> config_read(FILE *) round trip.
 *
 * Input layout:
 *   [0]    parser/writer options (CONFIG_OPTION_* bitmask)
 *   [1]    default output format (low 2 bits)
 *   [2]    float precision
 *   [3]    tab width
 *   [4..]  configuration text, up to the first NUL byte
 *   rest   a script of operations on the parsed tree
 *
 * Inputs that contain "@include" are skipped, so the fuzzer never opens
 * files.
 */
#include <libconfig.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_TEXT 4096
#define MAX_OPS 64
/* Written text larger than this is not read back (see write_and_reread). */
#define MAX_REREAD (4 * MAX_TEXT)

typedef struct {
  const uint8_t *p;
  size_t n;
} bytes_t;

static uint8_t take_u8(bytes_t *b) {
  if (b->n == 0) return 0;
  b->n--;
  return *b->p++;
}

static uint32_t take_u32(bytes_t *b) {
  uint32_t v = 0;
  for (int i = 0; i < 4; i++) v = (v << 8) | take_u8(b);
  return v;
}

static uint64_t take_u64(bytes_t *b) {
  return ((uint64_t)take_u32(b) << 32) | take_u32(b);
}

static double take_double(bytes_t *b) {
  uint64_t u = take_u64(b);
  double d;
  memcpy(&d, &u, sizeof(d));
  return d;
}

/* A short string drawn from the input; alphabet biased toward names/paths. */
static void take_str(bytes_t *b, char *out, size_t cap, int path_alphabet) {
  static const char names[] = "abcxyz_-*0123456789ABZ";
  static const char paths[] = "abc*_-.[]/:0123456789 ";
  const char *alpha = path_alphabet ? paths : names;
  size_t alen = strlen(alpha);
  size_t len = take_u8(b) % (cap - 1);
  for (size_t i = 0; i < len; i++) {
    uint8_t c = take_u8(b);
    out[i] = (c & 0x80) ? (char)c : alpha[c % alen];
    if (out[i] == '\0') out[i] = 'a';
  }
  out[len] = '\0';
}

static int hook_marker;
static void destructor(void *ptr) { (void)ptr; }

/*
 * Writes the tree to memory and reads it back through config_read(FILE *).
 * Returns 0 when the written text is too large to read back cheaply; the
 * caller then stops doing round trips for this input. Deeply nested groups
 * make the writer's indentation grow quadratically (megabytes of spaces from
 * a 4 KB input), and repeating that MAX_OPS times would only produce timeout
 * reports that say nothing about the library.
 */
static int write_and_reread(config_t *cfg, uint8_t opts) {
  char *buf = NULL;
  size_t len = 0;
  int small;
  FILE *f = open_memstream(&buf, &len);
  if (!f) return 0;
  config_write(cfg, f);
  fclose(f);
  small = (len <= MAX_REREAD);
  if (buf && len > 0 && small) {
    FILE *in = fmemopen(buf, len, "r");
    if (in) {
      config_t again;
      config_init(&again);
      config_set_options(&again, opts);
      if (config_read(&again, in) == CONFIG_TRUE) {
        config_lookup(&again, "a");
      } else {
        (void)config_error_text(&again);
        (void)config_error_line(&again);
        (void)config_error_type(&again);
      }
      config_destroy(&again);
      fclose(in);
    }
  }
  free(buf);
  return small;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 5 || size > MAX_TEXT * 2) return 0;

  bytes_t in = {data, size};
  uint8_t opts = take_u8(&in);
  uint8_t fmt = take_u8(&in) & 3;
  uint8_t prec = take_u8(&in);
  uint8_t tab = take_u8(&in);

  /* Configuration text: up to the first NUL. */
  const uint8_t *nul = memchr(in.p, 0, in.n);
  size_t tlen = nul ? (size_t)(nul - in.p) : in.n;
  if (tlen > MAX_TEXT) return 0;
  char *text = malloc(tlen + 1);
  if (!text) return 0;
  memcpy(text, in.p, tlen);
  text[tlen] = '\0';
  in.p += tlen;
  in.n -= tlen;
  if (in.n) { in.p++; in.n--; } /* skip the NUL */

  if (strstr(text, "@include") != NULL) { /* see header */
    free(text);
    return 0;
  }

  config_t cfg;
  config_init(&cfg);
  config_set_options(&cfg, opts & ~CONFIG_OPTION_FSYNC);
  config_set_default_format(&cfg, fmt);
  config_set_float_precision(&cfg, prec % 20);
  config_set_tab_width(&cfg, tab % 16);
  config_set_destructor(&cfg, destructor);
  config_set_hook(&cfg, &hook_marker);

  if (config_read_string(&cfg, text) != CONFIG_TRUE) {
    (void)config_error_text(&cfg);
    (void)config_error_line(&cfg);
    (void)config_error_file(&cfg);
    (void)config_error_type(&cfg);
    config_destroy(&cfg);
    free(text);
    return 0;
  }
  free(text);

  config_setting_t *root = config_root_setting(&cfg);
  config_setting_t *cur = root;
  char s[64];
  int ival;
  long long llval;
  double dval;
  const char *sval;
  int roundtrip = 1; /* cleared once a written tree was too large */

  for (int op = 0; op < MAX_OPS && in.n > 0; op++) {
    if (cur == NULL) cur = root;
    int len = config_setting_length(cur);
    uint8_t code = take_u8(&in);
    switch (code % 16) {
      case 0: /* descend */
        if (len > 0) {
          config_setting_t *c = config_setting_get_elem(cur, take_u8(&in) % len);
          if (c) cur = c;
        }
        break;
      case 1: /* ascend */
        if (config_setting_parent(cur)) cur = config_setting_parent(cur);
        else cur = root;
        break;
      case 2: /* scalar getters */
        (void)config_setting_get_int(cur);
        (void)config_setting_get_int64(cur);
        (void)config_setting_get_float(cur);
        (void)config_setting_get_bool(cur);
        (void)config_setting_get_string(cur);
        (void)config_setting_get_int_safe(cur, &ival);
        (void)config_setting_get_int64_safe(cur, &llval);
        (void)config_setting_get_float_safe(cur, &dval);
        (void)config_setting_get_bool_safe(cur, &ival);
        (void)config_setting_get_string_safe(cur, &sval);
        break;
      case 3: { /* element getters */
        int idx = (int)(take_u8(&in) % (len + 2)) - 1;
        (void)config_setting_get_int_elem(cur, idx);
        (void)config_setting_get_int64_elem(cur, idx);
        (void)config_setting_get_float_elem(cur, idx);
        (void)config_setting_get_bool_elem(cur, idx);
        (void)config_setting_get_string_elem(cur, idx);
        break;
      }
      case 4: /* scalar setters */
        switch (take_u8(&in) % 5) {
          case 0: config_setting_set_int(cur, (int)take_u32(&in)); break;
          case 1: config_setting_set_int64(cur, (long long)take_u64(&in)); break;
          case 2: config_setting_set_float(cur, take_double(&in)); break;
          case 3: config_setting_set_bool(cur, take_u8(&in) & 1); break;
          default:
            take_str(&in, s, sizeof(s), 0);
            config_setting_set_string(cur, s);
        }
        break;
      case 5: { /* element setters; -1 appends */
        int idx = (int)(take_u8(&in) % (len + 2)) - 1;
        switch (take_u8(&in) % 5) {
          case 0: config_setting_set_int_elem(cur, idx, (int)take_u32(&in)); break;
          case 1: config_setting_set_int64_elem(cur, idx, (long long)take_u64(&in)); break;
          case 2: config_setting_set_float_elem(cur, idx, take_double(&in)); break;
          case 3: config_setting_set_bool_elem(cur, idx, take_u8(&in) & 1); break;
          default:
            take_str(&in, s, sizeof(s), 0);
            config_setting_set_string_elem(cur, idx, s);
        }
        break;
      }
      case 6: { /* add a child of any type */
        int type = 1 + take_u8(&in) % 8;
        take_str(&in, s, sizeof(s), 0);
        config_setting_t *c = config_setting_add(
            cur, config_setting_is_group(cur) ? s : NULL, type);
        if (c && (take_u8(&in) & 1)) cur = c;
        break;
      }
      case 7: /* remove a child by name or path */
        if (take_u8(&in) & 1 && len > 0) {
          config_setting_t *c = config_setting_get_elem(cur, take_u8(&in) % len);
          if (c && config_setting_name(c)) {
            strncpy(s, config_setting_name(c), sizeof(s) - 1);
            s[sizeof(s) - 1] = '\0';
            config_setting_remove(cur, s);
          }
        } else {
          take_str(&in, s, sizeof(s), 1);
          config_setting_remove(cur, s);
        }
        break;
      case 8: /* remove an element by index */
        config_setting_remove_elem(cur, take_u8(&in) % (len + 1));
        break;
      case 9: /* output format */
        config_setting_set_format(cur, take_u8(&in) & 3);
        (void)config_setting_get_format(cur);
        break;
      case 10: /* path lookups from the root */
        take_str(&in, s, sizeof(s), 1);
        (void)config_lookup(&cfg, s);
        (void)config_lookup_int(&cfg, s, &ival);
        (void)config_lookup_int64(&cfg, s, &llval);
        (void)config_lookup_float(&cfg, s, &dval);
        (void)config_lookup_bool(&cfg, s, &ival);
        (void)config_lookup_string(&cfg, s, &sval);
        break;
      case 11: /* path lookups relative to the cursor */
        take_str(&in, s, sizeof(s), 1);
        (void)config_setting_lookup(cur, s);
        (void)config_setting_lookup_int(cur, s, &ival);
        (void)config_setting_lookup_int64(cur, s, &llval);
        (void)config_setting_lookup_float(cur, s, &dval);
        (void)config_setting_lookup_bool(cur, s, &ival);
        (void)config_setting_lookup_string(cur, s, &sval);
        break;
      case 12: /* introspection */
        (void)config_setting_index(cur);
        (void)config_setting_is_scalar(cur);
        (void)config_setting_is_aggregate(cur);
        (void)config_setting_is_number(cur);
        (void)config_setting_source_line(cur);
        (void)config_setting_source_file(cur);
        (void)config_setting_name(cur);
        (void)config_setting_type(cur);
        config_setting_set_hook(cur, (take_u8(&in) & 1) ? &hook_marker : NULL);
        break;
      case 13: { /* change options after parsing */
        int option = 1 << (take_u8(&in) % 8);
        int flag = take_u8(&in) & 1;
        config_set_option(&cfg, option, flag);
        (void)config_get_option(&cfg, CONFIG_OPTION_AUTOCONVERT);
        config_set_default_format(&cfg, take_u8(&in) & 3);
        config_set_float_precision(&cfg, take_u8(&in) % 20);
        config_set_tab_width(&cfg, take_u8(&in) % 16);
        break;
      }
      case 14: /* write out, read back through config_read(FILE *) */
        if (roundtrip)
          roundtrip = write_and_reread(&cfg, opts & ~CONFIG_OPTION_FSYNC);
        break;
      default: /* rarely: clear the whole tree */
        if ((take_u8(&in) & 7) == 0) {
          config_clear(&cfg);
          root = cur = config_root_setting(&cfg);
        }
        break;
    }
  }

  if (roundtrip) write_and_reread(&cfg, opts & ~CONFIG_OPTION_FSYNC);
  config_destroy(&cfg);
  return 0;
}
