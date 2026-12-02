/* Private source adapter for Praktor 0.5 and SaltsUtils 0.1.12. Both
 * consumers use the default byte-oriented limits and retain compiled patterns.
 * Match scratch is per call so a DataBind validation plan may be shared. */
#ifndef TURBOAGENT_SDK_REGEX_H
#define TURBOAGENT_SDK_REGEX_H

#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#include <stddef.h>

typedef pcre2_code *re_t;
typedef struct { size_t index, length; } re_match_result_t;
typedef enum {
  RE_STATUS_OK, RE_STATUS_NO_MATCH, RE_STATUS_INVALID_ARGUMENT, RE_STATUS_INVALID_PATTERN,
  RE_STATUS_PATTERN_LIMIT, RE_STATUS_TEXT_LIMIT, RE_STATUS_DEPTH_LIMIT, RE_STATUS_STEP_LIMIT,
  RE_STATUS_WORKSPACE_LIMIT, RE_STATUS_NO_MEMORY
} re_status_t;

enum { REGEX_PATTERN_BYTES = 255, REGEX_TEXT_BYTES = 1024 * 1024, REGEX_DEPTH = 256,
       REGEX_STEPS = 1000000, REGEX_HEAP_KIB = 1024 };

static inline re_status_t re_compile_n(const char *text, size_t size, const void *limits, re_t *out) {
  int error;
  PCRE2_SIZE offset;
  if (!out) return RE_STATUS_INVALID_ARGUMENT;
  *out = NULL;
  if ((!text && size) || limits) return RE_STATUS_INVALID_ARGUMENT;
  if (size > REGEX_PATTERN_BYTES) return RE_STATUS_PATTERN_LIMIT;
  pcre2_compile_context *ctx = pcre2_compile_context_create(NULL);
  if (!ctx) return RE_STATUS_NO_MEMORY;
  pcre2_set_parens_nest_limit(ctx, REGEX_DEPTH);
  *out = pcre2_compile((PCRE2_SPTR)(text ? text : ""), size,
      PCRE2_DOTALL | PCRE2_NEVER_UTF | PCRE2_NEVER_UCP, &error, &offset, ctx);
  pcre2_compile_context_free(ctx);
  if (*out) return RE_STATUS_OK;
  if (error == PCRE2_ERROR_HEAP_FAILED) return RE_STATUS_NO_MEMORY;
  return error == PCRE2_ERROR_PARENTHESES_NEST_TOO_DEEP ? RE_STATUS_DEPTH_LIMIT : RE_STATUS_INVALID_PATTERN;
}

static inline void re_destroy(re_t re) { pcre2_code_free(re); }

static inline re_status_t re_validate_n(const char *text, size_t size, const void *limits) {
  re_t re = NULL;
  re_status_t status = re_compile_n(text, size, limits, &re);
  re_destroy(re);
  return status;
}

static inline re_status_t re_matchn(re_t re, const char *text, size_t size,
    const void *limits, re_match_result_t *out) {
  if (!re || (!text && size) || !out || limits) return RE_STATUS_INVALID_ARGUMENT;
  *out = (re_match_result_t){(size_t)-1, 0};
  if (size > REGEX_TEXT_BYTES) return RE_STATUS_TEXT_LIMIT;
  pcre2_match_context *ctx = pcre2_match_context_create(NULL);
  pcre2_match_data *data = pcre2_match_data_create(1, NULL);
  re_status_t status = RE_STATUS_NO_MEMORY;
  if (ctx && data) {
    pcre2_set_match_limit(ctx, REGEX_STEPS);
    pcre2_set_depth_limit(ctx, REGEX_DEPTH);
    pcre2_set_heap_limit(ctx, REGEX_HEAP_KIB);
    int rc = pcre2_match(re, (PCRE2_SPTR)(text ? text : ""), size, 0, 0, data, ctx);
    if (rc >= 0) {
      PCRE2_SIZE *span = pcre2_get_ovector_pointer(data);
      *out = (re_match_result_t){span[0], span[1] - span[0]};
      status = RE_STATUS_OK;
    } else {
      switch (rc) {
        case PCRE2_ERROR_NOMATCH: status = RE_STATUS_NO_MATCH; break;
        case PCRE2_ERROR_MATCHLIMIT: status = RE_STATUS_STEP_LIMIT; break;
        case PCRE2_ERROR_DEPTHLIMIT: status = RE_STATUS_DEPTH_LIMIT; break;
        case PCRE2_ERROR_HEAPLIMIT: status = RE_STATUS_WORKSPACE_LIMIT; break;
        case PCRE2_ERROR_NOMEMORY: status = RE_STATUS_NO_MEMORY; break;
        default: status = RE_STATUS_INVALID_ARGUMENT; break;
      }
    }
  }
  pcre2_match_data_free(data);
  pcre2_match_context_free(ctx);
  return status;
}

static inline const char *re_status_string(re_status_t status) {
  static const char *const names[] = {"ok", "no match", "invalid argument", "invalid pattern",
      "pattern limit", "text limit", "depth limit", "step limit", "workspace limit", "no memory"};
  return (unsigned)status < sizeof(names) / sizeof(*names) ? names[status] : "regex error";
}
#endif
