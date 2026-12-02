#ifndef TURBO_TOOL_REGISTRY_H
#define TURBO_TOOL_REGISTRY_H

#include <stddef.h>

#include <turbo_agent_api.h>
#include <json_parser.h>

#include "turbo_tool.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Create an empty tool registry.
 * @return Registry handle or NULL on allocation failure.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_registry_t *turbo_tool_registry_create(void);

/**
 * @brief Destroy a tool registry.
 * @param registry Registry handle, may be NULL.
 */
TURBO_RUNTIME_TOOLS_API void turbo_tool_registry_destroy(turbo_tool_registry_t *registry);

/**
 * @brief Add a function tool definition.
 * @param registry Registry handle.
 * @param definition Tool definition.
 * @return Status code.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_add(turbo_tool_registry_t *registry,
                                                      const turbo_tool_definition_t *definition);

/**
 * @brief Add a versioned tool definition with explicit execution policy.
 * @return INVALID_ARGUMENT for an unsupported ABI, size, mode, or idempotency.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_add_v2(
    turbo_tool_registry_t *registry, const turbo_tool_definition_v2_t *definition);

/**
 * @brief Add a versioned tool definition with execution and capability policy.
 * @return INVALID_ARGUMENT for invalid metadata or unsupported ABI.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_add_v3(
    turbo_tool_registry_t *registry, const turbo_tool_definition_v3_t *definition);

/**
 * @brief Add a context-aware tool definition without changing legacy callbacks.
 * @return INVALID_ARGUMENT for invalid metadata or unsupported ABI.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_add_v4(
    turbo_tool_registry_t *registry, const turbo_tool_definition_v4_t *definition);

/**
 * @brief Add a context-aware tool definition with one canonical result contract.
 *
 * result_schema_json is copied by the registry. NULL means opaque/unknown.
 * Runtime execution behavior is unchanged; result validation is opt-in at
 * compiler/executor boundaries.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_add_v5(
    turbo_tool_registry_t *registry, const turbo_tool_definition_v5_t *definition);

/**
 * Add a tool definition with canonical result and semantic effect metadata.
 * A zero effect set is normalized to TURBO_TOOL_EFFECT_UNKNOWN.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_add_v6(
    turbo_tool_registry_t *registry, const turbo_tool_definition_v6_t *definition);

/** @brief Remove one tool and release its registry-owned resources. */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_remove(turbo_tool_registry_t *registry,
                                                         const char *name);

/**
 * @brief Get the number of tools in the registry.
 * @param registry Registry handle.
 * @return Tool count.
 */
TURBO_RUNTIME_TOOLS_API size_t turbo_tool_registry_count(const turbo_tool_registry_t *registry);

/**
 * Resolve an exact or uniquely OpenAI-compatible external name to the canonical
 * registry identity.
 *
 * The returned name is borrowed from the registry and remains valid until that
 * tool is removed or the registry is destroyed. Ambiguous sanitized names fail
 * with TURBO_TOOL_NOT_FOUND.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_resolve_name(
    const turbo_tool_registry_t *registry, const char *name,
    const char **out_canonical_name);

/**
 * @brief Read a stored tool definition by index.
 * @param registry Registry handle.
 * @param index Zero-based tool index.
 * @param out_definition Output view populated with borrowed pointers.
 * @return Status code.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_get_definition(
    const turbo_tool_registry_t *registry, size_t index, turbo_tool_definition_t *out_definition);

/** @brief Read execution policy by tool name. Returned value is copied. */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t
turbo_tool_registry_get_execution_policy(const turbo_tool_registry_t *registry, const char *name,
                                         turbo_tool_execution_policy_t *out_policy);

/**
 * @brief Read required host-policy capabilities by tool name.
 *
 * The returned array and strings are borrowed from the registry and remain
 * valid until that tool is removed or the registry is destroyed. A legacy
 * tool has zero explicit requirements; policy-aware Agent execution treats it
 * as requiring `custom_tools`.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_get_required_capabilities(
    const turbo_tool_registry_t *registry, const char *name, const char *const **out_capabilities,
    size_t *out_count);

/**
 * Read the canonical result contract for one tool.
 *
 * Returned pointers are borrowed from the registry. Tools registered before v5
 * or v5 tools with no result schema return TURBO_TOOL_OK with both schema
 * outputs NULL and strict_result=0, meaning opaque/unknown.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_get_result_contract(
    const turbo_tool_registry_t *registry, const char *name,
    const char **out_schema_json, const json_value_t **out_schema,
    int *out_strict_result);

/**
 * Read canonical semantic effect facts.
 *
 * Legacy v1-v5 registrations return TURBO_TOOL_EFFECT_UNKNOWN. Returned flags
 * are copied and remain independent from required capability metadata.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_get_effects(
    const turbo_tool_registry_t *registry, const char *name,
    turbo_tool_effect_flags_t *out_effect_flags);

/**
 * Publish one optional borrowed canonical CMeta native execution projection.
 *
 * The registry validates FunctionDesc/FunctionAbi/callable consistency and
 * copies the callable value (including inline capture bytes). Descriptor,
 * provider and code lifetime remains external and must outlive every registry
 * projection/composite/compiled plan that borrows this authority.
 *
 * A projection may be published at most once for one registered tool.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_publish_native_projection(
    turbo_tool_registry_t *registry, const char *name,
    const turbo_tool_native_projection_t *projection);

/**
 * Read one native execution projection.
 *
 * The returned struct is copied, but every descriptor/provider/code dependency
 * remains borrowed. TURBO_TOOL_NOT_FOUND means either the tool does not exist
 * or it has no native projection and therefore is not native-CFlow-lowerable.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_get_native_projection(
    const turbo_tool_registry_t *registry, const char *name,
    turbo_tool_native_projection_t *out_projection);

/**
 * @brief Add one required capability to an existing tool.
 *
 * This control-plane operation copies `capability`. Adding an existing value
 * is idempotent. The registry must be quiescent while metadata is changed.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_require_capability(
    turbo_tool_registry_t *registry, const char *name, const char *capability);

/**
 * Attach optional backend/execution facts to one registered tool.
 *
 * The registry clones an object value and owns the clone. Passing NULL clears
 * existing metadata. This metadata is descriptive only; it never grants
 * capabilities or changes dispatch semantics.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_set_execution_metadata(
    turbo_tool_registry_t *registry, const char *name,
    const json_value_t *metadata);

/**
 * Read borrowed backend/execution metadata. Existing tools with no metadata
 * return TURBO_TOOL_OK with *out_metadata == NULL.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_get_execution_metadata(
    const turbo_tool_registry_t *registry, const char *name,
    const json_value_t **out_metadata);

/**
 * @brief Build a non-owning projection containing only the named tools.
 *
 * Tool definitions and schemas are copied, while callback user data remains
 * borrowed from `source`. The source registry and every callback dependency
 * must outlive the returned projection, and projected source definitions must
 * not be removed while it is in use. Destroying the projection never calls the
 * source definitions' `user_data_free` callbacks.
 *
 * Names must be exact registry names and unique. An empty name list produces
 * an empty registry. On failure, `out_projection` is set to NULL.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_project(const turbo_tool_registry_t *source,
                                                          const char *const *names,
                                                          size_t name_count,
                                                          turbo_tool_registry_t **out_projection);

/**
 * Build one non-owning registry from every definition in ordered sources.
 *
 * Definitions and schemas are copied; callback user data remains borrowed.
 * Every source and callback dependency must outlive the returned registry and
 * must not be mutated or refreshed while it is in use. Duplicate tool names
 * fail atomically. An empty source list creates an empty registry.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t
turbo_tool_registry_compose(const turbo_tool_registry_t *const *sources, size_t source_count,
                            turbo_tool_registry_t **out_composite);

/**
 * @brief Execute a tool by name.
 *
 * This is direct registry execution. It does not invoke agent middleware,
 * guardrails, review gates, or policy hooks; policy-aware callers should route
 * execution through the agent workflow or invoke those checks explicitly.
 *
 * @param registry Registry handle.
 * @param name Tool name.
 * @param arguments_json Raw JSON string from the model.
 * @param out_output Output string allocated with malloc/free.
 * @return Status code.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_execute(const turbo_tool_registry_t *registry,
                                                          const char *name,
                                                          const char *arguments_json,
                                                          char **out_output);

/**
 * @brief Execute a tool with a borrowed generic execution context.
 *
 * Context-aware v4 callbacks are preferred. Legacy callbacks remain valid and
 * are used as a compatibility fallback.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_execute_with_context(
    const turbo_tool_registry_t *registry, const char *name, const char *arguments_json,
    const turbo_tool_execution_context_t *context, char **out_output);

/**
 * @brief Execute a tool by name through the TurboParser JSON boundary.
 *
 * This is direct registry execution. It does not invoke agent middleware,
 * guardrails, review gates, or policy hooks; policy-aware callers should route
 * execution through the agent workflow or invoke those checks explicitly.
 *
 * @param registry Registry handle.
 * @param name Tool name.
 * @param arguments Bound arguments tree. NULL means no arguments.
 * @param out_result Output value owned by caller.
 * @return Status code.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t
turbo_tool_registry_execute_json_value(const turbo_tool_registry_t *registry, const char *name,
                                       const json_value_t *arguments, json_value_t **out_result);

/**
 * @brief Execute a JSON-native tool with a borrowed generic execution context.
 */
TURBO_RUNTIME_TOOLS_API turbo_tool_status_t turbo_tool_registry_execute_json_value_with_context(
    const turbo_tool_registry_t *registry, const char *name, const json_value_t *arguments,
    const turbo_tool_execution_context_t *context, json_value_t **out_result);

/**
 * @brief Serialize registry tools into OpenAI Responses API shape.
 * @param registry Registry handle.
 * @return JSON array owned by caller, or NULL on failure.
 */
TURBO_RUNTIME_TOOLS_API json_value_t *
turbo_tool_registry_build_openai_tools(const turbo_tool_registry_t *registry);

/**
 * @brief Serialize registry tools into OpenAI Chat Completions API shape.
 * @param registry Registry handle.
 * @return JSON array owned by caller, or NULL on failure.
 */
TURBO_RUNTIME_TOOLS_API json_value_t *
turbo_tool_registry_build_openai_chat_tools(const turbo_tool_registry_t *registry);

/**
 * @brief Serialize registry tools into conservative OpenAI-compatible Chat shape.
 * @param registry Registry handle.
 * @return JSON array owned by caller, or NULL on failure.
 *
 * This omits OpenAI-only extensions such as `function.strict`.
 */
TURBO_RUNTIME_TOOLS_API json_value_t *
turbo_tool_registry_build_openai_compatible_chat_tools(const turbo_tool_registry_t *registry);

/**
 * @brief Serialize registry tools into Anthropic Messages API shape.
 * @param registry Registry handle.
 * @return JSON array owned by caller, or NULL on failure.
 */
TURBO_RUNTIME_TOOLS_API json_value_t *
turbo_tool_registry_build_anthropic_tools(const turbo_tool_registry_t *registry);

#ifdef __cplusplus
}
#endif

#endif
