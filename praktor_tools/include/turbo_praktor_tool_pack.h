#ifndef TURBO_PRAKTOR_TOOL_PACK_H
#define TURBO_PRAKTOR_TOOL_PACK_H

#include <turbo_agent_api.h>
#include "turbo_tool_registry.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TURBO_PRAKTOR_TOOL_PACK_ABI_VERSION 2u
#define TURBO_PRAKTOR_WORKFLOW_CONFIG_ABI_VERSION 4u

typedef struct turbo_praktor_tool_pack_s turbo_praktor_tool_pack_t;

typedef struct turbo_praktor_tool_pack_config_s {
  uint32_t struct_size;
  uint32_t abi_version;
  size_t max_workflows;
  size_t max_result_bytes;
  size_t max_yaml_bytes;
} turbo_praktor_tool_pack_config_t;

typedef struct turbo_praktor_workflow_config_s {
  uint32_t struct_size;
  uint32_t abi_version;
  const char *tool_name;
  const char *description;
  const char *workflow_yaml;
  size_t workflow_yaml_size;
  /** NULL executes the whole document. A nonempty name selects its dependency closure. */
  const char *task;
} turbo_praktor_workflow_config_t;

TURBO_PRAKTOR_TOOLS_API void turbo_praktor_tool_pack_config_init(turbo_praktor_tool_pack_config_t *config);
TURBO_PRAKTOR_TOOLS_API void turbo_praktor_workflow_config_init(turbo_praktor_workflow_config_t *config);
/** Create an empty pack with positive bounds. Returns NULL on invalid limits or allocation failure. */
TURBO_PRAKTOR_TOOLS_API turbo_praktor_tool_pack_t *turbo_praktor_tool_pack_create(const turbo_praktor_tool_pack_config_t *config);
TURBO_PRAKTOR_TOOLS_API void turbo_praktor_tool_pack_destroy(turbo_praktor_tool_pack_t *pack);

/** Register host-reviewed Praktor ABI 3 YAML under a fixed name. All strings
 * are copied on success. The tool accepts an empty JSON object. Included YAML,
 * services and environment variables are resolved by Praktor at execution in
 * the host working directory. The host must control these inputs. Registration
 * validates the document with praktor_check. Task selection is resolved during
 * execution. Duplicate, invalid and capacity errors leave the registry intact.
 * Finish registration before publishing the registry to concurrent callers. */
TURBO_PRAKTOR_TOOLS_API turbo_tool_status_t turbo_praktor_tool_pack_add_workflow(
    turbo_praktor_tool_pack_t *pack, const turbo_praktor_workflow_config_t *config);
/** Borrowed registry. Release all executions and projections before destroying the pack. */
TURBO_PRAKTOR_TOOLS_API turbo_tool_registry_t *turbo_praktor_tool_pack_registry(turbo_praktor_tool_pack_t *pack);
TURBO_PRAKTOR_TOOLS_API size_t turbo_praktor_tool_pack_workflow_count(const turbo_praktor_tool_pack_t *pack);

#ifdef __cplusplus
}
#endif
#endif
