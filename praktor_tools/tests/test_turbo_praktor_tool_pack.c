#include "tinytest.h"
#include "turbo_praktor_tool_pack.h"
#include <string.h>

spec("Praktor ABI 3 workflow adapter") {
  static turbo_praktor_tool_pack_t *pack;
  static turbo_praktor_tool_pack_config_t limits;
  static turbo_praktor_workflow_config_t workflow;
  static const char yaml[] =
      "name: fixture\ntasks:\n  - name: ready\n    set_variable: outcome\n    value: ready\n";
  static json_value_t *args, *result;
  before_each() {
    turbo_praktor_tool_pack_config_init(&limits);
    pack = turbo_praktor_tool_pack_create(&limits);
    check_not_null(pack);
    turbo_praktor_workflow_config_init(&workflow);
    workflow.tool_name = "reviewed";
    workflow.description = "Run the reviewed workflow";
    workflow.workflow_yaml = yaml;
    workflow.workflow_yaml_size = sizeof(yaml) - 1;
    args = json_create_object();
    result = NULL;
  }
  after_each() {
    json_free(args);
    json_free(result);
    turbo_praktor_tool_pack_destroy(pack);
  }
  it("executes the registered named task and reports its JSON result") {
    workflow.task = "ready";
    check_equal(turbo_praktor_tool_pack_add_workflow(pack, &workflow), TURBO_TOOL_OK);
    check_equal(turbo_praktor_tool_pack_add_workflow(pack, &workflow), TURBO_TOOL_DUPLICATE);
    check_equal(turbo_praktor_tool_pack_workflow_count(pack), 1u);
    check_equal(turbo_tool_registry_execute_json_value(turbo_praktor_tool_pack_registry(pack),
        "reviewed", args, &result), TURBO_TOOL_OK);
    check_equal(json_type(result), JSON_OBJECT);
  }
  it("rejects model input and malformed source without publishing a binding") {
    check_equal(turbo_praktor_tool_pack_add_workflow(pack, &workflow), TURBO_TOOL_OK);
    json_object_add(args, "task", json_create_string("other"));
    check_equal(turbo_tool_registry_execute_json_value(turbo_praktor_tool_pack_registry(pack),
        "reviewed", args, &result), TURBO_TOOL_INVALID_ARGUMENT);
    check_null(result);
    workflow.tool_name = "malformed";
    workflow.workflow_yaml = "a: [";
    workflow.workflow_yaml_size = 4;
    check_true(turbo_praktor_tool_pack_add_workflow(pack, &workflow) != TURBO_TOOL_OK);
    check_equal(turbo_praktor_tool_pack_workflow_count(pack), 1u);
  }
  it("reports a bounded result and retains conservative authorization") {
    turbo_praktor_tool_pack_destroy(pack);
    limits.max_result_bytes = 1;
    pack = turbo_praktor_tool_pack_create(&limits);
    check_equal(turbo_praktor_tool_pack_add_workflow(pack, &workflow), TURBO_TOOL_OK);
    const char *const *capabilities = NULL;
    size_t count = 0;
    check_equal(turbo_tool_registry_get_required_capabilities(turbo_praktor_tool_pack_registry(pack),
        "reviewed", &capabilities, &count), TURBO_TOOL_OK);
    check_equal(count, 5u);
    check_equal(turbo_tool_registry_execute_json_value(turbo_praktor_tool_pack_registry(pack),
        "reviewed", args, &result), TURBO_TOOL_OUTPUT_LIMIT);
    check_null(result);
  }
  it("observes a caller deadline before invoking the workflow") {
    check_equal(turbo_praktor_tool_pack_add_workflow(pack, &workflow), TURBO_TOOL_OK);
    turbo_tool_execution_context_t context = {.struct_size = sizeof(context),
        .abi_version = TURBO_TOOL_EXECUTION_CONTEXT_ABI_VERSION, .deadline_mono_ms = 1};
    check_equal(turbo_tool_registry_execute_json_value_with_context(turbo_praktor_tool_pack_registry(pack),
        "reviewed", args, &context, &result), TURBO_TOOL_DEADLINE_EXCEEDED);
    check_null(result);
  }
  it("refuses embedded NUL and a mismatched workflow ABI before registration") {
    workflow.workflow_yaml_size++;
    check_equal(turbo_praktor_tool_pack_add_workflow(pack, &workflow), TURBO_TOOL_INVALID_ARGUMENT);
    workflow.workflow_yaml_size--;
    workflow.abi_version--;
    check_equal(turbo_praktor_tool_pack_add_workflow(pack, &workflow), TURBO_TOOL_INVALID_ARGUMENT);
    check_equal(turbo_praktor_tool_pack_workflow_count(pack), 0u);
  }
}
