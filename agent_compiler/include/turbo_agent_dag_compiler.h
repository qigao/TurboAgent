#ifndef TURBO_AGENT_DAG_COMPILER_H
#define TURBO_AGENT_DAG_COMPILER_H

#include <turbo_agent_api.h>

#include "turbo_agent_compiler.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TURBO_AGENT_DAG_STEP_ABI_VERSION 1u
#define TURBO_AGENT_DAG_SOURCE_ABI_VERSION_V1 1u
#define TURBO_AGENT_DAG_SOURCE_ABI_VERSION 2u
#define TURBO_AGENT_DAG_CERTIFICATE_VERSION 3u

typedef enum turbo_agent_dag_template_kind_e {
  TURBO_AGENT_DAG_TEMPLATE_GENERIC = 0,
  TURBO_AGENT_DAG_TEMPLATE_CHANGE = 1,
  TURBO_AGENT_DAG_TEMPLATE_REPAIR = 2
} turbo_agent_dag_template_kind_t;

typedef enum turbo_agent_dag_step_flag_e {
  TURBO_AGENT_DAG_STEP_NONE = 0,
  TURBO_AGENT_DAG_STEP_APPROVAL_BEFORE = 1u << 0,
  TURBO_AGENT_DAG_STEP_CHECKPOINT_AFTER = 1u << 1
} turbo_agent_dag_step_flag_t;

/**
 * One already-bound source step for Phase-3 DAG admission.
 *
 * All pointers are borrowed for the compile call. tool_name may use a provider
 * compatible external alias; the compiled DAG freezes the canonical RuntimeTools
 * identity. depends_on contains source step IDs, not backend handles.
 */
typedef struct turbo_agent_dag_step_source_s {
  uint32_t struct_size;
  uint32_t abi_version;
  const char *step_id;
  const char *tool_name;
  const json_value_t *arguments;
  const char *const *depends_on;
  size_t dependency_count;
  uint32_t retry_limit;
  uint32_t flags;
} turbo_agent_dag_step_source_t;

/**
 * Finite multi-step source graph.
 *
 * replan_budget is a Harness-level bound recorded into plan identity. It never
 * authorizes model invocation from inside deterministic execution.
 */
typedef struct turbo_agent_dag_source_s {
  uint32_t struct_size;
  uint32_t abi_version;
  const turbo_agent_dag_step_source_t *steps;
  size_t step_count;
  uint32_t replan_budget;

  /**
   * Template identity frozen into plan hash/certificate.
   *
   * GENERIC preserves the Phase-3 admission surface. Change/Repair lowering
   * must set an explicit template kind before Praktor sees the plan.
   */
  turbo_agent_dag_template_kind_t template_kind;

  /**
   * Harness-owned plan generation.
   *
   * A replan creates a new compiled identity by incrementing this value before
   * compilation. Praktor never mutates or advances it.
   */
  uint32_t plan_generation;
} turbo_agent_dag_source_t;

#define TURBO_AGENT_DAG_SOURCE_V1_SIZE \
  offsetof(turbo_agent_dag_source_t, template_kind)

typedef struct turbo_agent_executable_dag_s turbo_agent_executable_dag_t;

TURBO_AGENT_COMPILER_API void
turbo_agent_dag_step_source_init(turbo_agent_dag_step_source_t *step);

TURBO_AGENT_COMPILER_API void
turbo_agent_dag_source_init(turbo_agent_dag_source_t *source);

/**
 * Compile one finite DAG into immutable execution authority.
 *
 * The source registry is borrowed by the returned plan-owned RuntimeTools
 * projection. It and all projected callback dependencies must outlive the DAG.
 * Compilation performs no tool callbacks.
 */
TURBO_AGENT_COMPILER_API turbo_agent_compile_status_t turbo_agent_compile_dag(
    const turbo_agent_compiler_config_t *config,
    const turbo_tool_registry_t *source_registry,
    const turbo_agent_dag_source_t *source,
    turbo_agent_executable_dag_t **out_plan,
    turbo_agent_compile_diagnostic_t *diagnostic);

TURBO_AGENT_COMPILER_API void
turbo_agent_executable_dag_destroy(turbo_agent_executable_dag_t *plan);

TURBO_AGENT_COMPILER_API uint64_t
turbo_agent_executable_dag_hash(const turbo_agent_executable_dag_t *plan);

TURBO_AGENT_COMPILER_API size_t
turbo_agent_executable_dag_step_count(const turbo_agent_executable_dag_t *plan);

/** Borrow the canonical RuntimeTools identity frozen for one admitted step. */
TURBO_AGENT_COMPILER_API const char *turbo_agent_executable_dag_step_tool_name(
    const turbo_agent_executable_dag_t *plan, size_t step_index);

TURBO_AGENT_COMPILER_API turbo_agent_dag_template_kind_t
turbo_agent_executable_dag_template_kind(
    const turbo_agent_executable_dag_t *plan);

TURBO_AGENT_COMPILER_API uint32_t
turbo_agent_executable_dag_plan_generation(
    const turbo_agent_executable_dag_t *plan);

/** Deterministic fail-closed aggregate semantic effect summary. */
TURBO_AGENT_COMPILER_API turbo_tool_effect_flags_t
turbo_agent_executable_dag_effects(
    const turbo_agent_executable_dag_t *plan);

/**
 * Pure query for future optimizer admission.
 *
 * Returns true only when every step is explicitly PURE, READ_ONLY and
 * PARALLEL_SAFE. UNKNOWN or any mutation/process/network effect is a barrier.
 */
TURBO_AGENT_COMPILER_API int
turbo_agent_executable_dag_pure_region_eligible(
    const turbo_agent_executable_dag_t *plan);

/**
 * Borrow the exact compiler-approved RuntimeTools projection.
 *
 * The projection remains owned by the DAG and is valid until plan destruction.
 * Callers must not mutate or destroy it.
 */
TURBO_AGENT_COMPILER_API const turbo_tool_registry_t *
turbo_agent_executable_dag_approved_tools(
    const turbo_agent_executable_dag_t *plan);

/** Return deterministic caller-owned certificate JSON for the frozen DAG. */
TURBO_AGENT_COMPILER_API json_value_t *
turbo_agent_executable_dag_certificate_json_value(
    const turbo_agent_executable_dag_t *plan);

/** Build an owned turbo_diagram.h view of this immutable plan's dependencies.
 * No tool calls or argument payloads are emitted. Labels show tool, approval/
 * checkpoint boundaries and retry limits; these describe intent, not completion.
 * Borrow plan until return; clear out_view on entry, release with json_free().
 * Returns SALTS_OK, EINVAL, ENOMEM, ENOSPC (diagram bounds), or EPROTO.
 * Example: turbo_agent_executable_dag_diagram(plan, &view);
 * then turbo_diagram_mermaid(view, &text), checking each return value.
 */
TURBO_AGENT_COMPILER_API int turbo_agent_executable_dag_diagram(
    const turbo_agent_executable_dag_t *plan, json_value_t **out_view);

#ifdef __cplusplus
}
#endif

#endif
