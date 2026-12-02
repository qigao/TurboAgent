#include "turbo_praktor_tool_pack.h"

#include <core/clock.h>
#include <core/tstr.h>
#include <praktor.h>
#include <stdlib.h>
#include <string.h>

#if PRAKTOR_ABI_MAJOR != 3
#error PraktorTools requires Praktor ABI 3
#endif

enum { TURBO_PRAKTOR_MAX_TOOL_NAME_BYTES = 128 };

struct turbo_praktor_tool_pack_s {
  turbo_tool_registry_t *registry;
  turbo_praktor_tool_pack_config_t limits;
};

typedef struct {
  tstr yaml;
  tstr task;
  size_t max_result_bytes;
} workflow_binding;

static void workflow_destroy(void *user) {
  workflow_binding *binding = user;
  tstr_free(binding->yaml);
  tstr_free(binding->task);
  free(binding);
}

static int turbo_praktor_tool_name_valid(const char *name) {
  size_t index;
  size_t length;
  if (!name || !(length = strlen(name)) ||
      length > TURBO_PRAKTOR_MAX_TOOL_NAME_BYTES) {
    return 0;
  }
  for (index = 0; index < length; ++index) {
    const unsigned char ch = (unsigned char)name[index];
    if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
          (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')) {
      return 0;
    }
  }
  return 1;
}

static turbo_tool_status_t turbo_praktor_context_status(
    const turbo_tool_execution_context_t *context) {
  int rc;
  if (!context) return TURBO_TOOL_OK;
  if (context->cancel_token) {
    rc = turbo_cancel_token_check(context->cancel_token);
    if (rc != 0) {
      return turbo_cancel_token_reason(context->cancel_token) == TURBO_CANCEL_DEADLINE
                 ? TURBO_TOOL_DEADLINE_EXCEEDED
                 : TURBO_TOOL_CANCELLED;
    }
  }
  if (context->deadline_mono_ms && monotonic_ms() >= context->deadline_mono_ms) {
    return TURBO_TOOL_DEADLINE_EXCEEDED;
  }
  return TURBO_TOOL_OK;
}

static int cancelled(void *context) {
  return turbo_praktor_context_status(context) != TURBO_TOOL_OK;
}

static turbo_tool_status_t tool_status(praktor_runtime_status rc) {
  switch (rc) {
    case PRAKTOR_RUNTIME_OK: return TURBO_TOOL_OK;
    case PRAKTOR_RUNTIME_CANCELLED: return TURBO_TOOL_CANCELLED;
    case PRAKTOR_RUNTIME_DEADLINE: return TURBO_TOOL_DEADLINE_EXCEEDED;
    case PRAKTOR_RUNTIME_INVALID: return TURBO_TOOL_INVALID_ARGUMENT;
    case PRAKTOR_RUNTIME_RESOURCE: return TURBO_TOOL_BACKPRESSURE;
    default: return TURBO_TOOL_ERROR;
  }
}

static turbo_tool_status_t workflow_execute(const json_value_t *arguments,
    const turbo_tool_execution_context_t *context, json_value_t **out, void *user) {
  workflow_binding *binding = user;
  if (!out) return TURBO_TOOL_INVALID_ARGUMENT;
  *out = NULL;
  if (!arguments || json_type(arguments) != JSON_OBJECT || json_object_size(arguments))
    return TURBO_TOOL_INVALID_ARGUMENT;
  turbo_tool_status_t status = turbo_praktor_context_status(context);
  if (status != TURBO_TOOL_OK) return status;
  praktor_execute_request request = {.yaml = binding->yaml, .yaml_size = tstr_len(binding->yaml),
      .limits = praktor_default_limits(), .is_cancelled = cancelled, .cancel_context = (void *)context};
  if (context && context->deadline_mono_ms) {
    uint64_t now = monotonic_ms();
    if (now >= context->deadline_mono_ms) return TURBO_TOOL_DEADLINE_EXCEEDED;
    uint64_t remaining = context->deadline_mono_ms - now;
    if (remaining < (uint64_t)request.limits.timeout_ms) request.limits.timeout_ms = (int)remaining;
  }
  praktor_runtime_result result = {0};
  praktor_runtime_status rc = binding->task
      ? praktor_execute_task(&request, binding->task, &result) : praktor_execute(&request, &result);
  status = tool_status(rc);
  if (rc == PRAKTOR_RUNTIME_CANCELLED && turbo_praktor_context_status(context) == TURBO_TOOL_DEADLINE_EXCEEDED)
    status = TURBO_TOOL_DEADLINE_EXCEEDED;
  if (status == TURBO_TOOL_OK) {
    if (result.json_size > binding->max_result_bytes) status = TURBO_TOOL_OUTPUT_LIMIT;
    else if (!result.json || !(*out = json_parse(result.json, result.json_size))) status = TURBO_TOOL_ERROR;
  }
  praktor_release_result(&result);
  return status;
}

void turbo_praktor_tool_pack_config_init(turbo_praktor_tool_pack_config_t *config) {
  if (config) *config = (turbo_praktor_tool_pack_config_t){
      sizeof(*config), TURBO_PRAKTOR_TOOL_PACK_ABI_VERSION, 64, 1024 * 1024, 1024 * 1024};
}

void turbo_praktor_workflow_config_init(turbo_praktor_workflow_config_t *config) {
  if (config) *config = (turbo_praktor_workflow_config_t){
      .struct_size = sizeof(*config), .abi_version = TURBO_PRAKTOR_WORKFLOW_CONFIG_ABI_VERSION};
}

turbo_praktor_tool_pack_t *turbo_praktor_tool_pack_create(const turbo_praktor_tool_pack_config_t *config) {
  if (!config || config->struct_size < sizeof(*config) || config->abi_version != TURBO_PRAKTOR_TOOL_PACK_ABI_VERSION ||
      !config->max_workflows || !config->max_yaml_bytes || !config->max_result_bytes) return NULL;
  turbo_praktor_tool_pack_t *pack = calloc(1, sizeof(*pack));
  if (!pack) return NULL;
  pack->registry = turbo_tool_registry_create();
  if (!pack->registry) { free(pack); return NULL; }
  pack->limits = *config;
  return pack;
}

void turbo_praktor_tool_pack_destroy(turbo_praktor_tool_pack_t *pack) {
  if (pack) {
    turbo_tool_registry_destroy(pack->registry);
    free(pack);
  }
}

turbo_tool_status_t turbo_praktor_tool_pack_add_workflow(turbo_praktor_tool_pack_t *pack,
    const turbo_praktor_workflow_config_t *config) {
  static const char *const capabilities[] = {"runtime_tools", "network", "shell", "patch", "outside_workspace"};
  if (!pack || !config || config->struct_size < sizeof(*config) || config->abi_version != TURBO_PRAKTOR_WORKFLOW_CONFIG_ABI_VERSION ||
      !turbo_praktor_tool_name_valid(config->tool_name) || !config->description || !*config->description ||
      !config->workflow_yaml || !config->workflow_yaml_size || config->workflow_yaml_size > pack->limits.max_yaml_bytes ||
      memchr(config->workflow_yaml, 0, config->workflow_yaml_size) || (config->task && !*config->task))
    return TURBO_TOOL_INVALID_ARGUMENT;
  if (turbo_tool_registry_count(pack->registry) >= pack->limits.max_workflows) return TURBO_TOOL_BACKPRESSURE;
  praktor_execute_request request = {.yaml = config->workflow_yaml, .yaml_size = config->workflow_yaml_size,
                                    .limits = praktor_default_limits()};
  praktor_runtime_result result = {0};
  turbo_tool_status_t status = tool_status(praktor_check(&request, &result));
  praktor_release_result(&result);
  if (status != TURBO_TOOL_OK) return status;
  workflow_binding *binding = calloc(1, sizeof(*binding));
  if (!binding) return TURBO_TOOL_OUT_OF_MEMORY;
  binding->yaml = tstr_dup_len(config->workflow_yaml, config->workflow_yaml_size);
  binding->task = config->task ? tstr_dup(config->task) : NULL;
  binding->max_result_bytes = pack->limits.max_result_bytes;
  if (!binding->yaml || (config->task && !binding->task)) {
    workflow_destroy(binding);
    return TURBO_TOOL_OUT_OF_MEMORY;
  }
  turbo_tool_definition_v4_t definition = {
      .struct_size = sizeof(definition), .abi_version = TURBO_TOOL_DEFINITION_V4_ABI_VERSION,
      .definition = {.name = config->tool_name, .description = config->description,
          .parameters_json = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
          .strict = 1, .user_data = binding, .user_data_free = workflow_destroy},
      .execution_policy = {TURBO_TOOL_EXECUTION_EXCLUSIVE, TURBO_TOOL_IDEMPOTENCY_NONE},
      .required_capabilities = capabilities, .required_capability_count = sizeof(capabilities) / sizeof(*capabilities),
      .json_value_context_handler = workflow_execute};
  status = turbo_tool_registry_add_v4(pack->registry, &definition);
  if (status != TURBO_TOOL_OK) workflow_destroy(binding);
  return status;
}

turbo_tool_registry_t *turbo_praktor_tool_pack_registry(turbo_praktor_tool_pack_t *pack) {
  return pack ? pack->registry : NULL;
}

size_t turbo_praktor_tool_pack_workflow_count(const turbo_praktor_tool_pack_t *pack) {
  return pack ? turbo_tool_registry_count(pack->registry) : 0;
}
