#include "turbo_agent_config_internal.h"
#include "turbo_agent_core_internal.h"
#include "turbo_agent_lifecycle_internal.h"
#include "turbo_agent_policy.h"
#include "turbo_agent_tool_executor_internal.h"
#include "turbo_agent_transport_internal.h"
#include "turbo_agent_http_owner_internal.h"

#include <http_client/http.h>
#include "turbo_action_tool.h"
#include "turbo_tool_registry.h"

#include <stdlib.h>
#include <string.h>
#include <core/tstr.h>

TURBO_AGENT_API void turbo_agent_clear_last_stream_sse(turbo_agent_t *agent) {
  if (!agent) {
    return;
  }

  free(agent->call_state.last_stream_sse);
  agent->call_state.last_stream_sse = NULL;
  agent->call_state.last_stream_sse_len = 0;
}

static void turbo_agent_finalize_transport(turbo_agent_t *agent) {
  if (agent && !agent->transport_fn) {
    agent->transport_fn = turbo_agent_http_transport;
    agent->transport_user_data = agent;
  }
}

static void turbo_agent_take_owned_tool_registry(turbo_agent_t *agent,
                                                 turbo_tool_registry_t *tool_registry) {
  if (!agent) {
    return;
  }

  agent->tool_registry = tool_registry;
  agent->owns_tool_registry = tool_registry ? 1 : 0;
}

TURBO_AGENT_API int turbo_agent_attach_owned_resource(turbo_agent_t *agent, void *resource,
                                                turbo_agent_owned_resource_free_fn free_resource) {
  if (!agent || !resource || !free_resource) {
    return -1;
  }

  if (agent->owned_resource || agent->owned_resource_free) {
    return -1;
  }

  agent->owned_resource = resource;
  agent->owned_resource_free = free_resource;
  return 0;
}

static void turbo_agent_release_owned_resources(turbo_agent_t *agent) {
  size_t i;

  if (!agent) {
    return;
  }

  turbo_agent_http_owner_destroy(agent->http_owner);
  agent->http_owner = NULL;
  if (agent->owns_tool_registry && agent->tool_registry) {
    turbo_tool_registry_destroy(agent->tool_registry);
  }
  turbo_agent_tool_executor_destroy(agent->tool_executor);
  agent->tool_executor = NULL;
  tstr_free(agent->tool_policy_workspace_root);
  agent->tool_policy_workspace_root = NULL;
  if (agent->owned_resource_free) {
    agent->owned_resource_free(agent->owned_resource);
  }
  if (agent->transport_v2_user_data_free) {
    agent->transport_v2_user_data_free(agent->transport_v2_user_data);
  }
  for (i = 0; i < agent->middleware_count; ++i) {
    if (agent->middlewares[i].user_data_free) {
      agent->middlewares[i].user_data_free(agent->middlewares[i].user_data);
    }
  }
  for (i = 0; i < agent->guardrail_count; ++i) {
    if (agent->guardrails[i].user_data_free) {
      agent->guardrails[i].user_data_free(agent->guardrails[i].user_data);
    }
  }
  for (i = 0; i < agent->trace_sink_count; ++i) {
    if (agent->trace_sinks[i].user_data_free) {
      agent->trace_sinks[i].user_data_free(agent->trace_sinks[i].user_data);
    }
  }
  if (agent->has_store && agent->store.user_data_free) {
    agent->store.user_data_free(agent->store.user_data);
  }
  free(agent->middlewares);
  free(agent->guardrails);
  free(agent->trace_sinks);
  for (i = 0; i < agent->trace_json_value_sink_count; ++i) {
    if (agent->trace_json_value_sinks[i].user_data_free) {
      agent->trace_json_value_sinks[i].user_data_free(agent->trace_json_value_sinks[i].user_data);
    }
  }
  free(agent->trace_json_value_sinks);
}

static void turbo_agent_free_strings(turbo_agent_t *agent) {
  if (!agent) {
    return;
  }

  tstr_free(agent->api_key);
  tstr_free(agent->http_authorization);
  tstr_free(agent->model);
  tstr_free(agent->base_url);
  tstr_free(agent->endpoint_path);
  tstr_free(agent->instructions);
  tstr_free(agent->structured_output_name);
  tstr_free(agent->structured_output_schema_json);
  tstr_free(agent->call_state.last_provider_request_id);
  turbo_runtime_json_destroy(agent->projection.summary);
  agent->projection.summary = NULL;
  turbo_agent_clear_last_stream_sse(agent);
}

static turbo_agent_t *
turbo_agent_create_with_owned_tool_registry(const turbo_agent_config_t *config,
                                            turbo_tool_registry_t *tool_registry) {
  turbo_agent_config_t bridged_config;
  turbo_agent_t *agent;

  if (!config || !tool_registry) {
    return NULL;
  }

  bridged_config = *config;
  bridged_config.tool_registry = tool_registry;
  agent = turbo_agent_create(&bridged_config);
  if (!agent) {
    turbo_tool_registry_destroy(tool_registry);
    return NULL;
  }

  turbo_agent_take_owned_tool_registry(agent, tool_registry);
  return agent;
}

TURBO_AGENT_API turbo_agent_t *turbo_agent_create(const turbo_agent_config_t *config) {
  turbo_agent_t *agent;
  const turbo_model_provider_t *provider;

  if (!config || !config->model) {
    return NULL;
  }

  if (!config->transport_fn && !config->http_client && !config->api_key) {
    return NULL;
  }

  agent = (turbo_agent_t *)calloc(1, sizeof(*agent));
  if (!agent) {
    return NULL;
  }

  atomic_init(&agent->tool_policy_generation, UINT64_C(1));
  agent->tool_policy = turbo_agent_policy_default();

  provider = turbo_agent_resolve_provider(config->provider, config->api_mode, &agent->api_mode);
  turbo_agent_retry_policy_init(&agent->retry_policy);
  if (turbo_agent_apply_core_config(agent, config, provider) != 0) {
    turbo_agent_destroy(agent);
    return NULL;
  }

  if (agent->tool_registry && turbo_agent_tool_executor_create(NULL, &agent->tool_executor) != 0) {
    turbo_agent_destroy(agent);
    return NULL;
  }

  if (turbo_agent_attach_http_client(agent, config, provider) != 0) {
    turbo_agent_destroy(agent);
    return NULL;
  }

  turbo_agent_finalize_transport(agent);
  return agent;
}

TURBO_AGENT_API int turbo_agent_set_tool_policy(turbo_agent_t *agent,
                                          const turbo_agent_policy_t *policy) {
  turbo_agent_policy_t replacement;
  char *workspace_root = NULL;
  if (!agent) return -1;
  replacement = policy ? *policy : turbo_agent_policy_default();
  if (replacement.workspace_root) {
    workspace_root = tstr_dup(replacement.workspace_root);
    if (!workspace_root) return -1;
  }
  tstr_free(agent->tool_policy_workspace_root);
  agent->tool_policy_workspace_root = workspace_root;
  replacement.workspace_root = workspace_root;
  agent->tool_policy = replacement;
  atomic_fetch_add_explicit(&agent->tool_policy_generation, UINT64_C(1),
                            memory_order_release);
  return 0;
}

TURBO_AGENT_API int turbo_agent_tool_authority_snapshot_get(
    const turbo_agent_t *agent, turbo_agent_tool_authority_snapshot_t *out_snapshot) {
  uint32_t mask = 0;
  if (!agent || !out_snapshot) return -1;
  if (agent->tool_policy.allow_custom_tools)
    mask |= TURBO_AGENT_TOOL_AUTHORITY_CAPABILITY_BIT(TURBO_AGENT_POLICY_CAPABILITY_CUSTOM_TOOLS);
  if (agent->tool_policy.allow_runtime_tools)
    mask |= TURBO_AGENT_TOOL_AUTHORITY_CAPABILITY_BIT(TURBO_AGENT_POLICY_CAPABILITY_RUNTIME_TOOLS);
  if (agent->tool_policy.allow_delegate)
    mask |= TURBO_AGENT_TOOL_AUTHORITY_CAPABILITY_BIT(TURBO_AGENT_POLICY_CAPABILITY_DELEGATE);
  if (agent->tool_policy.allow_network)
    mask |= TURBO_AGENT_TOOL_AUTHORITY_CAPABILITY_BIT(TURBO_AGENT_POLICY_CAPABILITY_NETWORK);
  if (agent->tool_policy.allow_shell)
    mask |= TURBO_AGENT_TOOL_AUTHORITY_CAPABILITY_BIT(TURBO_AGENT_POLICY_CAPABILITY_SHELL);
  if (agent->tool_policy.allow_patch)
    mask |= TURBO_AGENT_TOOL_AUTHORITY_CAPABILITY_BIT(TURBO_AGENT_POLICY_CAPABILITY_PATCH);
  if (agent->tool_policy.allow_outside_workspace)
    mask |= TURBO_AGENT_TOOL_AUTHORITY_CAPABILITY_BIT(TURBO_AGENT_POLICY_CAPABILITY_OUTSIDE_WORKSPACE);
  memset(out_snapshot, 0, sizeof(*out_snapshot));
  out_snapshot->struct_size = (uint32_t)sizeof(*out_snapshot);
  out_snapshot->abi_version = TURBO_AGENT_TOOL_AUTHORITY_SNAPSHOT_ABI_VERSION;
  out_snapshot->generation = atomic_load_explicit(&agent->tool_policy_generation,
                                                  memory_order_acquire);
  out_snapshot->capability_mask = mask;
  return 0;
}

TURBO_AGENT_API int turbo_agent_tool_authority_snapshot_is_current(
    const turbo_agent_t *agent, const turbo_agent_tool_authority_snapshot_t *snapshot) {
  if (!agent || !snapshot || snapshot->struct_size < sizeof(*snapshot) ||
      snapshot->abi_version != TURBO_AGENT_TOOL_AUTHORITY_SNAPSHOT_ABI_VERSION ||
      snapshot->generation == 0) return -1;
  return atomic_load_explicit(&agent->tool_policy_generation, memory_order_acquire) ==
         snapshot->generation ? 1 : 0;
}

TURBO_AGENT_API const turbo_tool_registry_t *turbo_agent_tool_registry(const turbo_agent_t *agent) {
  return agent ? agent->tool_registry : NULL;
}

TURBO_AGENT_API size_t turbo_agent_tool_count(const turbo_agent_t *agent) {
  return turbo_tool_registry_count(turbo_agent_tool_registry(agent));
}

TURBO_AGENT_API turbo_agent_t *
turbo_agent_create_with_action_tools(const turbo_agent_config_t *config,
                                     const turbo_action_tool_registry_t *action_tool_registry) {
  turbo_tool_registry_t *tool_registry;

  if (!config || !action_tool_registry) {
    return NULL;
  }

  tool_registry = turbo_action_tool_registry_build_tool_registry_bridge(action_tool_registry);
  if (!tool_registry) {
    return NULL;
  }

  return turbo_agent_create_with_owned_tool_registry(config, tool_registry);
}

TURBO_AGENT_API void turbo_agent_destroy(turbo_agent_t *agent) {
  if (!agent) {
    return;
  }

  turbo_agent_release_owned_resources(agent);
  turbo_agent_free_strings(agent);
  free(agent);
}
