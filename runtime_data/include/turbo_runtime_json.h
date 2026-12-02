#ifndef TURBO_RUNTIME_JSON_H
#define TURBO_RUNTIME_JSON_H

#include <stddef.h>

#include <turbo_agent_api.h>
#include <json_parser.h>

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum turbo_runtime_json_status_e {
  TURBO_RUNTIME_JSON_OK = 0,
  TURBO_RUNTIME_JSON_ERROR = -1,
  TURBO_RUNTIME_JSON_INVALID_ARGUMENT = -2,
  TURBO_RUNTIME_JSON_OUT_OF_MEMORY = -3,
  TURBO_RUNTIME_JSON_TYPE_MISMATCH = -4,
  TURBO_RUNTIME_JSON_NOT_FOUND = -5
} turbo_runtime_json_status_t;

/** Release one owned TurboParser JSON tree. */
TURBO_RUNTIME_DATA_API void turbo_runtime_json_destroy(json_value_t *value);

/** Set or replace an object member. Ownership transfers only on success. */
TURBO_RUNTIME_DATA_API turbo_runtime_json_status_t turbo_runtime_json_object_set(
    json_value_t *object, const char *key, json_value_t *field_value);

/**
 * Set or replace an object member with an owned copy of a borrowed value.
 * String and clone inputs remain owned by the caller on success and failure.
 * Return INVALID_ARGUMENT for NULL inputs, TYPE_MISMATCH for a non-object
 * receiver, or OUT_OF_MEMORY if construction/insertion fails. Failed calls
 * release temporary values. The int64 variant preserves exact integer tokens.
 * Example: turbo_runtime_json_object_set_string(object, "name", "worker").
 */
TURBO_RUNTIME_DATA_API turbo_runtime_json_status_t turbo_runtime_json_object_set_string(
    json_value_t *object, const char *key, const char *value);
TURBO_RUNTIME_DATA_API turbo_runtime_json_status_t turbo_runtime_json_object_set_int64(
    json_value_t *object, const char *key, int64_t value);
TURBO_RUNTIME_DATA_API turbo_runtime_json_status_t turbo_runtime_json_object_set_clone(
    json_value_t *object, const char *key, const json_value_t *value);

/** Append an array element. Ownership transfers only on success. */
TURBO_RUNTIME_DATA_API turbo_runtime_json_status_t turbo_runtime_json_array_append(
    json_value_t *array, json_value_t *element_value);

/** Return object/array element count, or zero for other JSON kinds. */
TURBO_RUNTIME_DATA_API size_t turbo_runtime_json_value_size(const json_value_t *value);

/** Read a boolean or return default_value for another JSON kind. */
TURBO_RUNTIME_DATA_API int turbo_runtime_json_value_as_bool(const json_value_t *value,
                                               int default_value);

/** Read an exactly representable integral JSON number, otherwise return default_value. */
TURBO_RUNTIME_DATA_API int64_t turbo_runtime_json_value_as_int64(const json_value_t *value,
                                                    int64_t default_value);

/** Read a JSON number or return default_value for another JSON kind. */
TURBO_RUNTIME_DATA_API double turbo_runtime_json_value_as_double(const json_value_t *value,
                                                    double default_value);

/** Return a borrowed JSON string, or NULL for another JSON kind. */
TURBO_RUNTIME_DATA_API const char *turbo_runtime_json_value_as_string(const json_value_t *value);

#ifdef __cplusplus
}
#endif

#endif
