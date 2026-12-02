#ifndef TURBO_TOOL_SCHEMA_H
#define TURBO_TOOL_SCHEMA_H

#include <stddef.h>

#include <turbo_agent_api.h>
#include <json_parser.h>

#include "turbo_runtime_json.h"
#include "turbo_tool_registry.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum turbo_tool_schema_validation_status_e {
  TURBO_TOOL_SCHEMA_VALID = 0,
  TURBO_TOOL_SCHEMA_VALUE_INVALID = 1,
  TURBO_TOOL_SCHEMA_INVALID_ARGUMENT = -1,
  TURBO_TOOL_SCHEMA_INVALID_SCHEMA = -2,
  TURBO_TOOL_SCHEMA_UNSUPPORTED = -3
} turbo_tool_schema_validation_status_t;

/**
 * Validate tool arguments against the definition's effective parameter schema.
 *
 * The validator intentionally implements the deterministic subset used by
 * TurboAgent tool contracts: type, properties, required, additionalProperties,
 * items, enum, const, numeric bounds, string length, and array/object size.
 * Unsupported semantic keywords fail closed with TURBO_TOOL_SCHEMA_UNSUPPORTED.
 * Annotation-only keywords are ignored.
 *
 * strict=true is applied consistently to both parameters_json and
 * parameters_schema by treating a missing additionalProperties as false.
 *
 * diagnostic is optional and receives a short caller-owned error message.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_schema_validation_status_t
turbo_tool_schema_validate_arguments_json_value(
    const turbo_tool_definition_t *definition,
    const json_value_t *arguments,
    char *diagnostic,
    size_t diagnostic_capacity);

/**
 * Explicitly validate a result against a registry-owned v5/v6 contract.
 *
 * This is an opt-in pure validation operation, NOT an execution hook. Registering
 * strict_result never changes direct RuntimeTools invocation semantics.
 * The registered result schema (not the caller) is authoritative; exact tool
 * names and unambiguous wire aliases resolve through RuntimeTools.
 *
 * An opaque/undeclared result contract, unknown tool or invalid arguments return
 * INVALID_ARGUMENT rather than claiming validation success. Unsupported schema
 * keywords fail closed. Strict result schemas treat absent additionalProperties
 * as false, identically to strict tool parameter contracts.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_schema_validation_status_t
turbo_tool_schema_validate_result_json_value(
    const turbo_tool_registry_t *registry,
    const char *tool_name,
    const json_value_t *result,
    char *diagnostic,
    size_t diagnostic_capacity);

/**
 * @brief Serialize registry tools into OpenAI Responses API shape.
 * Names use the same wire aliases as compatible Chat (for example fs.read ->
 * fs_read). The registry retains canonical names and resolves these aliases.
 * Colliding aliases fail export instead of exposing ambiguous tool calls.
 * @param registry Tool registry.
 * @return JSON array owned by caller, or NULL on failure.
 */
TURBO_RUNTIME_TOOLS_API json_value_t *
turbo_tool_schema_build_openai_tools(const turbo_tool_registry_t *registry);

/**
 * @brief Parse one tool parameter schema into a TurboParser JSON tree.
 * @param parameters_json JSON schema string for parameters.
 * @param strict Whether to enforce `additionalProperties=false` when absent.
 * @return TurboParser JSON tree owned by caller, or NULL on failure.
 */
TURBO_RUNTIME_TOOLS_API json_value_t *
turbo_tool_schema_parse_parameters_json_value(const char *parameters_json, int strict);

/**
 * @brief Export registry tool definitions into one TurboParser JSON-native schema array.
 * @param registry Tool registry.
 * @return TurboParser JSON array owned by caller, or NULL on failure.
 */
TURBO_RUNTIME_TOOLS_API json_value_t *
turbo_tool_schema_build_registry_json_value(const turbo_tool_registry_t *registry);

/**
 * @brief Build one OpenAI Chat tool object from raw definition fields.
 * @param name Tool name.
 * @param description Tool description.
 * @param parameters_json JSON schema string for function parameters.
 * @param strict Whether to emit strict mode and add `additionalProperties=false`.
 * @param compatible_mode When non-zero, omit OpenAI-only `function.strict`.
 * @return JSON object owned by caller, or NULL on failure.
 */
TURBO_RUNTIME_TOOLS_API json_value_t *turbo_tool_schema_build_openai_chat_tool_definition(
    const char *name, const char *description, const char *parameters_json, int strict,
    int compatible_mode);

/**
 * @brief Serialize registry tools into OpenAI Chat Completions API shape.
 * @param registry Tool registry.
 * @return JSON array owned by caller, or NULL on failure.
 */
TURBO_RUNTIME_TOOLS_API json_value_t *
turbo_tool_schema_build_openai_chat_tools(const turbo_tool_registry_t *registry);

/**
 * @brief Serialize registry tools into conservative OpenAI-compatible Chat shape.
 * @param registry Tool registry.
 * @return JSON array owned by caller, or NULL on failure.
 */
TURBO_RUNTIME_TOOLS_API json_value_t *
turbo_tool_schema_build_openai_compatible_chat_tools(const turbo_tool_registry_t *registry);

/**
 * @brief Serialize registry tools into Anthropic Messages API shape.
 * @param registry Tool registry.
 * @return JSON array owned by caller, or NULL on failure.
 */
TURBO_RUNTIME_TOOLS_API json_value_t *
turbo_tool_schema_build_anthropic_tools(const turbo_tool_registry_t *registry);

#ifdef __cplusplus
}
#endif

#endif
