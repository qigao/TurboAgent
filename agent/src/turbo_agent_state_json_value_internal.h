#ifndef TURBO_AGENT_STATE_JSON_VALUE_INTERNAL_H
#define TURBO_AGENT_STATE_JSON_VALUE_INTERNAL_H

#include <turbo_agent_api.h>

#include <stddef.h>

#include "turbo_agent_state_core_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

TURBO_AGENT_API const json_value_t *turbo_agent_state_planner_event_versions_impl(
    const json_value_t *state);
TURBO_AGENT_API size_t turbo_agent_state_planner_event_version_count_impl(
    const json_value_t *state);
TURBO_AGENT_API const json_value_t *turbo_agent_state_planner_event_version_at_impl(
    const json_value_t *state, size_t index);
TURBO_AGENT_API json_value_t *
turbo_agent_state_planner_event_version_json_value_impl(const json_value_t *state,
                                                  size_t index);
TURBO_AGENT_API json_value_t *
turbo_agent_state_latest_planner_event_version_json_value_impl(
    const json_value_t *state);
TURBO_AGENT_API const json_value_t *turbo_agent_state_executor_event_versions_impl(
    const json_value_t *state);
TURBO_AGENT_API size_t turbo_agent_state_executor_event_version_count_impl(
    const json_value_t *state);
TURBO_AGENT_API const json_value_t *turbo_agent_state_executor_event_version_at_impl(
    const json_value_t *state, size_t index);
TURBO_AGENT_API json_value_t *
turbo_agent_state_executor_event_version_json_value_impl(const json_value_t *state,
                                                   size_t index);
TURBO_AGENT_API json_value_t *
turbo_agent_state_latest_executor_event_version_json_value_impl(
    const json_value_t *state);
TURBO_AGENT_API const json_value_t *turbo_agent_state_completed_steps_impl(
    const json_value_t *state);
TURBO_AGENT_API json_value_t *
turbo_agent_state_completed_steps_json_value_impl(const json_value_t *state);
TURBO_AGENT_API size_t turbo_agent_state_completed_step_count_impl(const json_value_t *state);
TURBO_AGENT_API const json_value_t *turbo_agent_state_completed_step_at_impl(
    const json_value_t *state, size_t index);
TURBO_AGENT_API json_value_t *
turbo_agent_state_completed_step_json_value_impl(const json_value_t *state,
                                           size_t index);
TURBO_AGENT_API json_value_t *
turbo_agent_state_latest_completed_step_json_value_impl(
    const json_value_t *state);

#ifdef TURBO_AGENT_INTERNAL_STATE_IMPL_REMAP
#define turbo_agent_state_planner_event_versions turbo_agent_state_planner_event_versions_impl
#define turbo_agent_state_planner_event_version_count \
  turbo_agent_state_planner_event_version_count_impl
#define turbo_agent_state_planner_event_version_at \
  turbo_agent_state_planner_event_version_at_impl
#define turbo_agent_state_planner_event_version_json_value \
  turbo_agent_state_planner_event_version_json_value_impl
#define turbo_agent_state_latest_planner_event_version_json_value \
  turbo_agent_state_latest_planner_event_version_json_value_impl
#define turbo_agent_state_executor_event_versions turbo_agent_state_executor_event_versions_impl
#define turbo_agent_state_executor_event_version_count \
  turbo_agent_state_executor_event_version_count_impl
#define turbo_agent_state_executor_event_version_at \
  turbo_agent_state_executor_event_version_at_impl
#define turbo_agent_state_executor_event_version_json_value \
  turbo_agent_state_executor_event_version_json_value_impl
#define turbo_agent_state_latest_executor_event_version_json_value \
  turbo_agent_state_latest_executor_event_version_json_value_impl
#define turbo_agent_state_completed_steps turbo_agent_state_completed_steps_impl
#define turbo_agent_state_completed_steps_json_value turbo_agent_state_completed_steps_json_value_impl
#define turbo_agent_state_completed_step_count turbo_agent_state_completed_step_count_impl
#define turbo_agent_state_completed_step_at turbo_agent_state_completed_step_at_impl
#define turbo_agent_state_completed_step_json_value turbo_agent_state_completed_step_json_value_impl
#define turbo_agent_state_latest_completed_step_json_value \
  turbo_agent_state_latest_completed_step_json_value_impl
#endif

#ifdef __cplusplus
}
#endif

#endif
