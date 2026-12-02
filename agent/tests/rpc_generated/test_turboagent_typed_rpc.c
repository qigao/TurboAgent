#include "tinytest.h"
#include "turbo_agent_http_test_support.h"
#include <http_client/rpc_service.h>
#include <chttp_app/application.h>
#include <cmeta/core_fixed_width.h>
#include "turboagent_typed_rpc.rpc.h"
#include "turboagent_rpc_provider_dso.h"
#include <cmeta/plugin.h>
#include <stdatomic.h>
#include <core/clock.h>
#include <threads/threads.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { TYPED_TIMEOUT_MS = 5000 };

/* Native binding is owned independently by this external TurboAgent consumer.
 * Only published CHttp.Native / Salts.Native / SaltsUtils.Native are linked. */
typedef struct {
  chttp_application app;
  chttp_application_config config;
  agent_http_test_server receiver;
} typed_rpc_server;

static void typed_rpc_configure(typed_rpc_server *server, const chttp_server_config *http,
                                const chttp_server_rpc_config *rpc) {
  server->config = chttp_application_config_default();
  server->config.http = *http;
  server->config.rpc = *rpc;
  agent_http_test_server *bean = &server->receiver;
  bean->provider = (salts_configurator_provider_binding){sizeof(bean->provider),
      SALTS_CONFIGURATOR_PROVIDER_BINDING_ABI_VERSION, cmeta_component_meta(TurboTestController),
      bean, NULL, agent_http_test_receiver, NULL, NULL};
  bean->component = (salts_configurator_deployment){&bean->provider, NULL, NULL};
  bean->controller = (chttp_controller){.component_id = "TurboTestController",
      .receiver = cmeta_reflected_data(agent_http_test_server)};
  server->config.components = &bean->component;
  server->config.component_count = 1;
  server->config.controllers = &bean->controller;
  server->config.controller_count = 1;
}

static int typed_rpc_init(typed_rpc_server *server, const chttp_rpc_method *methods, size_t count) {
  server->receiver.controller.rpc_methods = methods;
  server->receiver.controller.rpc_method_count = count;
  return chttp_application_init(&server->app, &server->config);
}

typedef struct AddRequest {
  uint32_t left;
  uint32_t right;
  uint32_t scale;
  uint8_t presence;
} AddRequest;

typedef struct AddResponse {
  uint32_t sum;
} AddResponse;

static const cmeta_type_identity ADD_REQUEST_ID =
    CMETA_TYPE_ID_ATOM_INIT("test.turboagent.rpc.AddRequest");
static const cmeta_type_identity ADD_RESPONSE_ID =
    CMETA_TYPE_ID_ATOM_INIT("test.turboagent.rpc.AddResponse");

static const cmeta_type_desc ADD_REQUEST_TYPE = {
    "AddRequest", sizeof(AddRequest), _Alignof(AddRequest),
    CMETA_T_OBJECT, NULL, NULL, &ADD_REQUEST_ID};
static const cmeta_type_desc ADD_RESPONSE_TYPE = {
    "AddResponse", sizeof(AddResponse), _Alignof(AddResponse),
    CMETA_T_OBJECT, NULL, NULL, &ADD_RESPONSE_ID};

static const cmeta_type_desc ADD_REQUEST_PTR_TYPE = {
    "const AddRequest *", sizeof(AddRequest *), _Alignof(AddRequest *),
    CMETA_T_POINTER, &ADD_REQUEST_TYPE, NULL, NULL};
static const cmeta_type_desc ADD_RESPONSE_PTR_TYPE = {
    "AddResponse *", sizeof(AddResponse *), _Alignof(AddResponse *),
    CMETA_T_POINTER, &ADD_RESPONSE_TYPE, NULL, NULL};

static const cmeta_field_desc ADD_REQUEST_LAYOUT_FIELDS[] = {
    {"left", "uint32_t", offsetof(AddRequest, left), sizeof(uint32_t),
     _Alignof(uint32_t), &cmeta_type_uint32, NULL},
    {"right", "uint32_t", offsetof(AddRequest, right), sizeof(uint32_t),
     _Alignof(uint32_t), &cmeta_type_uint32, NULL},
    {"scale", "uint32_t", offsetof(AddRequest, scale), sizeof(uint32_t),
     _Alignof(uint32_t), &cmeta_type_uint32, NULL}};
static const cmeta_struct_desc ADD_REQUEST_LAYOUT = {
    "AddRequest", sizeof(AddRequest), _Alignof(AddRequest),
    ADD_REQUEST_LAYOUT_FIELDS, 3u};
static const cmeta_data_field_desc ADD_REQUEST_FIELDS[] = {
    {"test.turboagent.rpc.AddRequest.left", "left", offsetof(AddRequest, left),
     &cmeta_data_uint32},
    {"test.turboagent.rpc.AddRequest.right", "right", offsetof(AddRequest, right),
     &cmeta_data_uint32},
    {"test.turboagent.rpc.AddRequest.scale", "scale", offsetof(AddRequest, scale),
     &cmeta_data_uint32}};
static const cmeta_data_struct_shape ADD_REQUEST_SHAPE = {
    &ADD_REQUEST_LAYOUT, ADD_REQUEST_FIELDS, 3u};
static const cmeta_data_desc ADD_REQUEST_DATA = {
    .struct_size = sizeof(cmeta_data_desc),
    .abi_version = CMETA_DATA_DESC_ABI_VERSION,
    .stable_id = "test.turboagent.rpc.AddRequest.data",
    .display_name = "AddRequest",
    .kind = CMETA_DATA_STRUCT,
    .storage_type = &ADD_REQUEST_TYPE,
    .shape = &ADD_REQUEST_SHAPE};

static const cmeta_field_desc ADD_RESPONSE_LAYOUT_FIELDS[] = {
    {"sum", "uint32_t", offsetof(AddResponse, sum), sizeof(uint32_t),
     _Alignof(uint32_t), &cmeta_type_uint32, NULL}};
static const cmeta_struct_desc ADD_RESPONSE_LAYOUT = {
    "AddResponse", sizeof(AddResponse), _Alignof(AddResponse),
    ADD_RESPONSE_LAYOUT_FIELDS, 1u};
static const cmeta_data_field_desc ADD_RESPONSE_FIELDS[] = {
    {"test.turboagent.rpc.AddResponse.sum", "sum", offsetof(AddResponse, sum),
     &cmeta_data_uint32}};
static const cmeta_data_struct_shape ADD_RESPONSE_SHAPE = {
    &ADD_RESPONSE_LAYOUT, ADD_RESPONSE_FIELDS, 1u};
static const cmeta_data_desc ADD_RESPONSE_DATA = {
    .struct_size = sizeof(cmeta_data_desc),
    .abi_version = CMETA_DATA_DESC_ABI_VERSION,
    .stable_id = "test.turboagent.rpc.AddResponse.data",
    .display_name = "AddResponse",
    .kind = CMETA_DATA_STRUCT,
    .storage_type = &ADD_RESPONSE_TYPE,
    .shape = &ADD_RESPONSE_SHAPE};

static const DataBindNativeStateBinding ADD_REQUEST_PRESENCE[] = {
    {sizeof(DataBindNativeStateBinding), "scale",
     offsetof(AddRequest, presence), 0u}};

static const DataBindNativeTypeBinding ADD_REQUEST_NATIVE = {
    .size = sizeof(DataBindNativeTypeBinding),
    .abi_version = DATA_BIND_NATIVE_BINDING_ABI_VERSION,
    .idl_type_name = "AddRequest",
    .data = &ADD_REQUEST_DATA,
    .presence = ADD_REQUEST_PRESENCE,
    .presence_count = 1u};

static const DataBindNativeTypeBinding ADD_RESPONSE_NATIVE = {
    .size = sizeof(DataBindNativeTypeBinding),
    .abi_version = DATA_BIND_NATIVE_BINDING_ABI_VERSION,
    .idl_type_name = "AddResponse",
    .data = &ADD_RESPONSE_DATA};

FunctionDeclAsAbiResult(
    value, int, &cmeta_type_int, CMETA_ABI_SCALAR,
    CMETA_RESULT_VALUE, turboagent_typed_add,
    (const AddRequest *, request,
     CMETA_PARAM_IN | CMETA_PARAM_BORROWED,
     &ADD_REQUEST_PTR_TYPE, CMETA_ABI_OBJECT_POINTER),
    (AddResponse *, response,
     CMETA_PARAM_OUT | CMETA_PARAM_BORROWED,
     &ADD_RESPONSE_PTR_TYPE, CMETA_ABI_OBJECT_POINTER));

int turboagent_typed_add(
    const AddRequest *request, AddResponse *response) {
  if (request == NULL || response == NULL) return -1;
  if (request->left == 99u) return 7;
  response->sum = request->left + request->right * request->scale;
  return 0;
}

static bool DATA_BIND_NATIVE_CALL turboagent_typed_invoke(
    void *context, void *return_storage, void *const *params,
    size_t param_count) {
  int result;
  (void)context;
  if (return_storage == NULL || params == NULL || param_count != 2u ||
      params[0] == NULL || params[1] == NULL)
    return false;
  result = turboagent_typed_add(
      (const AddRequest *)params[0], (AddResponse *)params[1]);
  *(int *)return_storage = result;
  return true;
}


/* An independently reflected CMeta callable is not a valid execution ABI
 * for the immutable generated Calc.Add MethodPlan. */
FunctionDeclAsAbiResult(
    value, int, &cmeta_type_int, CMETA_ABI_SCALAR,
    CMETA_RESULT_VALUE, turboagent_typed_other,
    (const AddRequest *, request, CMETA_PARAM_IN | CMETA_PARAM_BORROWED,
     &ADD_REQUEST_PTR_TYPE, CMETA_ABI_OBJECT_POINTER),
    (AddResponse *, response, CMETA_PARAM_OUT | CMETA_PARAM_BORROWED,
     &ADD_RESPONSE_PTR_TYPE, CMETA_ABI_OBJECT_POINTER));

int turboagent_typed_other(const AddRequest *request, AddResponse *response) {
  return turboagent_typed_add(request, response);
}

static bool DATA_BIND_NATIVE_CALL turboagent_typed_other_invoke(
    void *context, void *return_storage, void *const *params,
    size_t param_count) {
  (void)context;
  if (return_storage == NULL || params == NULL || param_count != 2u ||
      params[0] == NULL || params[1] == NULL)
    return false;
  *(int *)return_storage = turboagent_typed_other(
      (const AddRequest *)params[0], (AddResponse *)params[1]);
  return true;
}

static chttp_client_config typed_client_config(void) {
  const chttp_server_config server = agent_http_test_server_config();
  chttp_client_config config = {0};
  config.network = server.network;
  config.network.connection_capacity = 2u;
  config.request_capacity = 2u;
  config.max_start_line_bytes = 256u;
  config.max_header_count = 16u;
  config.max_header_bytes = 4096u;
  config.max_request_body_bytes = 8192u;
  config.max_response_body_bytes = 8192u;
  config.max_informational_responses = 2u;
  return config;
}

/* The invalid-request probe must inspect the bounded HTTP response payload;
 * do not treat the parsed DOM as an owned value or assume NUL termination. */
static int turboagent_rpc_body_contains(
    const chttp_response *response, const char *needle) {
  size_t i, n;
  if (response == NULL || response->body == NULL || needle == NULL) return 0;
  n = strlen(needle);
  if (n > response->body_size) return 0;
  for (i = 0u; i <= response->body_size - n; ++i)
    if (memcmp((const unsigned char *)response->body + i, needle, n) == 0)
      return 1;
  return 0;
}

typedef struct turboagent_typed_async_probe {
  int terminals;
  int status;
  chttp_client_rpc_outcome_kind kind;
  int64_t remote_code;
} turboagent_typed_async_probe;

static void turboagent_typed_async_complete(
    void *user, chttp_request handle,
    const chttp_client_rpc_outcome *outcome, const crpc_error *error) {
  turboagent_typed_async_probe *probe =
      (turboagent_typed_async_probe *)user;
  (void)handle;
  if (probe == NULL) return;
  ++probe->terminals;
  probe->status = error == NULL ? SALTS_OK : error->status;
  probe->kind = outcome == NULL ? CHTTP_CLIENT_RPC_NONE : outcome->kind;
  probe->remote_code = outcome == NULL ? 0 : outcome->remote_code;
}

/* Worker borrows only immutable MethodPlan/Binding while the test's Server
 * retains its Plugin generation lease; native workspace is per call. */
typedef struct turboagent_typed_call_thread {
  char uri[64];
  const DataBindRpcMethodPlan *plan;
  const DataBindServiceNativeBinding *binding;
  AddRequest request;
  AddResponse response;
  int status;
  chttp_client_rpc_outcome_kind kind;
  atomic_int finished;
} turboagent_typed_call_thread;

static void turboagent_typed_call_worker(void *user) {
  turboagent_typed_call_thread *args = (turboagent_typed_call_thread *)user;
  chttp_client client = {0};
  chttp_client_config config = typed_client_config();
  chttp_client_rpc_call_options options = CHTTP_CLIENT_RPC_CALL_OPTIONS_INIT;
  chttp_client_rpc_outcome outcome = CHTTP_CLIENT_RPC_OUTCOME_INIT;
  DataBindNativeOptions native = DATA_BIND_NATIVE_OPTIONS_INIT;
  unsigned char workspace[4096];
  crpc_error error = {0};
  int status;
  if (args == NULL) return;
  status = chttp_client_init(&client, &config);
  if (status == SALTS_OK) {
    native.workspace = workspace;
    native.workspace_bytes = sizeof(workspace);
    native.max_depth = 16u;
    native.max_items = 64u;
    native.max_owned_bytes = 1024u;
    options.connection_uri = args->uri;
    options.authority = "localhost";
    options.target = "/rpc";
    options.request_id = UINT64_C(611);
    options.deadline_ms = TYPED_TIMEOUT_MS;
    options.method_plan = args->plan;
    options.native_binding = args->binding;
    options.native_options = &native;
    options.request = &args->request;
    options.request_bytes = sizeof(args->request);
    options.response = &args->response;
    options.response_bytes = sizeof(args->response);
    status = chttp_client_rpc_call(&client, &options, &outcome, &error);
    args->kind = outcome.kind;
    {
      int teardown = chttp_client_destroy(&client, TYPED_TIMEOUT_MS);
      if (status == SALTS_OK && teardown != SALTS_OK) status = teardown;
    }
  }
  args->status = status;
  atomic_store_explicit(&args->finished, 1, memory_order_release);
}

/* An external generated caller must demand the exact artifact entry. The
 * DataBind compiler also supports a convention-only NULL projection; that
 * feature must not silently substitute for an absent generated RPC contract. */
static DataBindStatus turboagent_generated_rpc_compile_exact(
    DataBind *contract, const DataBindRpcProjectionArtifact *artifact,
    const char *service, const char *operation,
    const DataBindServiceNativeBinding *binding,
    DataBindRpcMethodPlan **out, DataBindBindingPlanDiagnostic *diagnostic) {
  const DataBindRpcProjectionConfig *projection =
      data_bind_rpc_projection_artifact_find(artifact, service, operation);
  if (out != NULL) *out = NULL;
  if (projection == NULL) return DATA_BIND_ERR_SCHEMA;
  return data_bind_rpc_method_plan_compile_service(
      contract, service, operation, projection, binding, out, diagnostic);
}

spec("TurboAgent installed DataBind IDL typed RPC Owner") {
  it("rejects missing and malformed generated projections before RPC admission") {
    static const char source[] =
        "message AddRequest { @Min(1) uint32 left; uint32 right;"
        " optional uint32 scale default 1; }"
        "message AddResponse { @Max(100) uint32 sum; }"
        "service Calc { Add: AddRequest -> AddResponse; }";
    DataBind *contract = NULL;
    DataBindError parse_error = DATA_BIND_ERROR_INIT;
    DataBindBindingPlanDiagnostic diagnostic =
        DATA_BIND_BINDING_PLAN_DIAGNOSTIC_INIT;
    DataBindServiceNativeBinding native =
        DATA_BIND_SERVICE_NATIVE_BINDING_INIT(
            FunctionMeta(turboagent_typed_add),
            &ADD_REQUEST_NATIVE, &ADD_RESPONSE_NATIVE);
    const DataBindRpcProjectionConfig *generated =
        data_bind_rpc_projection_artifact_find(
            &databind_turboagent_typed_rpc_rpc_projection, "Calc", "Add");
    DataBindRpcProjectionConfig invalid;
    DataBindRpcFieldProjection unknown =
        (DataBindRpcFieldProjection)DATA_BIND_RPC_FIELD_PROJECTION_INIT;
    DataBindRpcFieldProjection duplicates[2];
    DataBindRpcErrorMapping zero_code = {
        sizeof(DataBindRpcErrorMapping), "NotThrown", 0};
    DataBindRpcErrorMapping duplicate_error_types[2] = {
        {sizeof(DataBindRpcErrorMapping), "NotThrown", -32004},
        {sizeof(DataBindRpcErrorMapping), "NotThrown", -32005}};
    DataBindRpcMethodPlan *plan = NULL;

    check_not_null(generated);
    check_equal(data_bind_create_from_text(
        source, sizeof(source) - 1u, &contract, &parse_error), DATA_BIND_OK);
    /* No implicit convention fallback for a missing generated operation. */
    check_equal(turboagent_generated_rpc_compile_exact(
        contract, &databind_turboagent_typed_rpc_rpc_projection,
        "Calc", "Missing", &native, &plan, &diagnostic),
        DATA_BIND_ERR_SCHEMA);
    check_null(plan);

    invalid = *generated;
    invalid.abi_version = DATA_BIND_METHOD_PLAN_ABI_VERSION + 1u;
    check_equal(data_bind_rpc_method_plan_compile_service(
        contract, "Calc", "Add", &invalid, &native, &plan, &diagnostic),
        DATA_BIND_ERR_INVALID_ARG);
    check_null(plan);

    invalid = *generated;
    invalid.fields = NULL;
    invalid.field_count = 1u;
    check_equal(data_bind_rpc_method_plan_compile_service(
        contract, "Calc", "Add", &invalid, &native, &plan, &diagnostic),
        DATA_BIND_ERR_INVALID_ARG);
    check_null(plan);

    unknown.direction = DATA_BIND_BINDING_INGRESS;
    unknown.schema_field = "not_in_the_generated_service";
    unknown.wire_name = "orphan";
    unknown.ordinal = 0u;
    invalid = *generated;
    invalid.fields = &unknown;
    invalid.field_count = 1u;
    check_equal(data_bind_rpc_method_plan_compile_service(
        contract, "Calc", "Add", &invalid, &native, &plan, &diagnostic),
        DATA_BIND_ERR_SCHEMA);
    check_null(plan);

    duplicates[0] = generated->fields[0];
    duplicates[1] = duplicates[0];
    invalid = *generated;
    invalid.fields = duplicates;
    invalid.field_count = 2u;
    check_equal(data_bind_rpc_method_plan_compile_service(
        contract, "Calc", "Add", &invalid, &native, &plan, &diagnostic),
        DATA_BIND_ERR_INVALID_ARG);
    check_null(plan);

    invalid = *generated;
    invalid.ingress_format = DATA_BIND_FORMAT_NONE;
    check_equal(data_bind_rpc_method_plan_compile_service(
        contract, "Calc", "Add", &invalid, &native, &plan, &diagnostic),
        DATA_BIND_ERR_INVALID_ARG);
    check_null(plan);

    invalid = *generated;
    invalid.egress_format = DATA_BIND_FORMAT_NONE;
    check_equal(data_bind_rpc_method_plan_compile_service(
        contract, "Calc", "Add", &invalid, &native, &plan, &diagnostic),
        DATA_BIND_ERR_INVALID_ARG);
    check_null(plan);

    invalid = *generated;
    invalid.wire_method = "";
    check_equal(data_bind_rpc_method_plan_compile_service(
        contract, "Calc", "Add", &invalid, &native, &plan, &diagnostic),
        DATA_BIND_ERR_INVALID_ARG);
    check_null(plan);

    /* Typed errors not declared by the Service must never be silently
     * converted into a success projection. These structural malformed
     * cases are rejected independently of any allocator and with a NULL
     * MethodPlan output. A structurally valid-but-unowned error's incorrect
     * OOM classification is tracked separately by SaltsUtils #642. */
    invalid = *generated;
    invalid.error_count = 1u;
    invalid.errors = NULL;
    check_equal(data_bind_rpc_method_plan_compile_service(
        contract, "Calc", "Add", &invalid, &native, &plan, &diagnostic),
        DATA_BIND_ERR_INVALID_ARG);
    check_null(plan);

    invalid = *generated;
    invalid.errors = &zero_code;
    invalid.error_count = 1u;
    check_equal(data_bind_rpc_method_plan_compile_service(
        contract, "Calc", "Add", &invalid, &native, &plan, &diagnostic),
        DATA_BIND_ERR_INVALID_ARG);
    check_null(plan);

    invalid = *generated;
    invalid.errors = duplicate_error_types;
    invalid.error_count = 2u;
    check_equal(data_bind_rpc_method_plan_compile_service(
        contract, "Calc", "Add", &invalid, &native, &plan, &diagnostic),
        DATA_BIND_ERR_INVALID_ARG);
    check_null(plan);

#if defined(TURBOAGENT_RPC_INTEGRATED_ERROR_CANDIDATE)
    /* This source-only candidate uses upstream DataBind PR #645, stacked on
     * #643. Published rc.10 intentionally keeps its original behavior:
     * never assert the new SCHEMA contract against immutable release SDKs. */
    {
      const DataBindRpcErrorMapping unowned = {
          sizeof(DataBindRpcErrorMapping), "NotThrown", -32014};
      invalid = *generated;
      invalid.errors = &unowned;
      invalid.error_count = 1u;
      check_equal(data_bind_rpc_method_plan_compile_service(
          contract, "Calc", "Add", &invalid, &native, &plan, &diagnostic),
          DATA_BIND_ERR_SCHEMA);
      check_null(plan);
      check_equal(diagnostic.status, DATA_BIND_ERR_SCHEMA);
      check_true(strstr(
          diagnostic.message, "RPC typed-error projection") != NULL);
    }
#endif

    /* The same original signed/generated projection remains usable; every
     * negative candidate must leave out_plan empty without mutating it. */
    check_equal(turboagent_generated_rpc_compile_exact(
        contract, &databind_turboagent_typed_rpc_rpc_projection,
        "Calc", "Add", &native, &plan, &diagnostic), DATA_BIND_OK);
    check_not_null(plan);
    check_equal(data_bind_rpc_method_plan_wire_method(plan), "calc.add");
    data_bind_rpc_method_plan_free(plan);
    data_bind_free(contract);
  }
  it("compiles generated MethodPlan, mounts into HTTP Server, executes typed Client") {
    static const char contract_source[] =
        "message AddRequest { @Min(1) uint32 left; uint32 right;"
        " optional uint32 scale default 1; }"
        "message AddResponse { @Max(100) uint32 sum; }"
        "service Calc { Add: AddRequest -> AddResponse; }";
    DataBind *contract = NULL;
    DataBindError bind_error = DATA_BIND_ERROR_INIT;
    DataBindBindingPlanDiagnostic diagnostic =
        DATA_BIND_BINDING_PLAN_DIAGNOSTIC_INIT;
    const DataBindRpcProjectionConfig *projection;
    DataBindRpcMethodPlan *plan = NULL;
    DataBindServiceNativeBinding binding =
        DATA_BIND_SERVICE_NATIVE_BINDING_INIT(
            FunctionMeta(turboagent_typed_add),
            &ADD_REQUEST_NATIVE, &ADD_RESPONSE_NATIVE);
    DataBindNativeExecution execution =
        (DataBindNativeExecution)DATA_BIND_NATIVE_EXECUTION_INIT;
    DataBindNativeExecution missing_invoke =
        (DataBindNativeExecution)DATA_BIND_NATIVE_EXECUTION_INIT;
    DataBindNativeExecution wrong_function =
        (DataBindNativeExecution)DATA_BIND_NATIVE_EXECUTION_INIT;
    typed_rpc_server server = {0};
    chttp_server_config server_config = agent_http_test_server_config();
    chttp_server_rpc_config rpc_config = CHTTP_SERVER_RPC_CONFIG_INIT;
    chttp_rpc_method mount = {0};
    chttp_client_config client_config = typed_client_config();
    chttp_client client = {0};
    chttp_async_client async_client = {0};
    turboagent_typed_async_probe typed_async_probe = {0};
    chttp_request async_handle = {0};
    uint64_t async_deadline = 0u;
    chttp_client_rpc_call_options options = CHTTP_CLIENT_RPC_CALL_OPTIONS_INIT;
    chttp_client_rpc_outcome outcome = CHTTP_CLIENT_RPC_OUTCOME_INIT;
    DataBindNativeOptions native = DATA_BIND_NATIVE_OPTIONS_INIT;
    unsigned char workspace[4096];
    AddRequest request = {3u, 4u, 2u, 1u};
    AddResponse response = {0};
    crpc_error error = {0};
    char uri[64];
    uint16_t port = 0u;

    projection = data_bind_rpc_projection_artifact_find(
        &databind_turboagent_typed_rpc_rpc_projection, "Calc", "Add");
    check_not_null(projection);
    check_equal(projection->wire_method, "calc.add");
    check_null(data_bind_rpc_projection_artifact_find(
        &databind_turboagent_typed_rpc_rpc_projection, "Calc", "Missing"));
    check_equal(data_bind_create_from_text(
        contract_source, sizeof(contract_source) - 1u, &contract,
        &bind_error), DATA_BIND_OK);
    check_equal(data_bind_rpc_method_plan_compile_service(
        contract, "Calc", "Add", projection, &binding, &plan, &diagnostic),
        DATA_BIND_OK);
    check_not_null(plan);
    check_equal(data_bind_rpc_method_plan_wire_method(plan), "calc.add");

    execution.function = FunctionMeta(turboagent_typed_add);
    execution.abi = FunctionAbi(turboagent_typed_add);
    execution.invoke = turboagent_typed_invoke;
    rpc_config.method_capacity = 2u;
    rpc_config.max_inflight_calls = 2u;
    rpc_config.native_max_items = 64u;
    rpc_config.native_max_owned_bytes = 1024u;
    mount.path = "/rpc";
    mount.codec = contract;
    mount.plan = plan;
    mount.binding = &binding;
    mount.execution = &execution;
    typed_rpc_configure(&server, &server_config, &rpc_config);
    /* Invalid native execution is rejected before method admission. */
    missing_invoke = execution;
    missing_invoke.invoke = NULL;
    mount.execution = &missing_invoke;
    check_equal(typed_rpc_init(&server, &mount, 1), SALTS_EINVAL);
    wrong_function.function = FunctionMeta(turboagent_typed_other);
    wrong_function.abi = FunctionAbi(turboagent_typed_other);
    wrong_function.invoke = turboagent_typed_other_invoke;
    mount.execution = &wrong_function;
    check_equal(typed_rpc_init(&server, &mount, 1), SALTS_EINVAL);
    mount.execution = &execution;
    /* DataBind permits a reflected native signature whose pointer lifetime
     * flags differ from the CHttp RPC Owner's strict borrowed-value contract.
     * Compile two actual MethodPlans, then prove CHttp rejects both BEFORE
     * publishing the wire method or claiming a Provider lease. */
    {
      cmeta_function_desc altered_function = *FunctionMeta(turboagent_typed_add);
      cmeta_function_abi_desc altered_abi = *FunctionAbi(turboagent_typed_add);
      cmeta_param_desc altered_params[2] = {
          FunctionMeta(turboagent_typed_add)->params[0],
          FunctionMeta(turboagent_typed_add)->params[1]};
      DataBindServiceNativeBinding altered_binding = binding;
      DataBindNativeExecution altered_execution = execution;
      DataBindRpcMethodPlan *altered_plan = NULL;
      chttp_rpc_method denied = mount;
      size_t n;

      altered_function.params = altered_params;
      altered_abi.function = &altered_function;
      altered_binding.function = &altered_function;
      altered_execution.function = &altered_function;
      altered_execution.abi = &altered_abi;
      denied.binding = &altered_binding;
      denied.execution = &altered_execution;
      for (n = 0u; n < 2u; ++n) {
        altered_params[0].flags = (cmeta_param_flags)(
            n == 0u ? CMETA_PARAM_IN
                    : (CMETA_PARAM_IN | CMETA_PARAM_BORROWED));
        altered_params[1].flags = (cmeta_param_flags)(
            n == 1u ? CMETA_PARAM_OUT
                    : (CMETA_PARAM_OUT | CMETA_PARAM_BORROWED));
        check_true(cmeta_function_desc_valid(&altered_function));
        check_true(cmeta_function_abi_desc_valid(&altered_abi));
        check_equal(data_bind_rpc_method_plan_compile_service(
            contract, "Calc", "Add", projection, &altered_binding,
            &altered_plan, &diagnostic), DATA_BIND_OK);
        check_not_null(altered_plan);
        denied.plan = altered_plan;
        check_equal(typed_rpc_init(&server, &denied, 1), SALTS_ENOTSUP);
        data_bind_rpc_method_plan_free(altered_plan);
        altered_plan = NULL;
      }
    }
    /* A valid reflected FunctionDesc can advertise a non-VALUE result
     * ownership class even when its scalar status carrier and request/response
     * parameters are ABI-valid. The canonical DataBind MethodPlan compiler
     * must not be mistaken for the CHttp Owner's stricter execution gate:
     * mount rejects this candidate without publishing a wire method. */
    {
      cmeta_function_desc borrowed_return =
          *FunctionMeta(turboagent_typed_add);
      cmeta_function_abi_desc borrowed_abi =
          *FunctionAbi(turboagent_typed_add);
      DataBindServiceNativeBinding borrowed_binding = binding;
      DataBindNativeExecution borrowed_execution = execution;
      DataBindRpcMethodPlan *borrowed_plan = NULL;
      chttp_rpc_method denied = mount;

      borrowed_return.result_flags = CMETA_RESULT_BORROWED;
      borrowed_abi.function = &borrowed_return;
      borrowed_binding.function = &borrowed_return;
      borrowed_execution.function = &borrowed_return;
      borrowed_execution.abi = &borrowed_abi;
      borrowed_execution.invoke = turboagent_typed_invoke;
      denied.binding = &borrowed_binding;
      denied.execution = &borrowed_execution;
      check_true(cmeta_function_desc_valid(&borrowed_return));
      check_true(cmeta_function_abi_desc_valid(&borrowed_abi));
      check_true(data_bind_native_execution_valid(&borrowed_execution));
      check_equal(data_bind_rpc_method_plan_compile_service(
          contract, "Calc", "Add", projection, &borrowed_binding,
          &borrowed_plan, &diagnostic), DATA_BIND_OK);
      check_not_null(borrowed_plan);
      denied.plan = borrowed_plan;
      check_equal(typed_rpc_init(&server, &denied, 1), SALTS_ENOTSUP);
      data_bind_rpc_method_plan_free(borrowed_plan);
    }
    const chttp_rpc_method duplicate[] = {mount, mount};
    check_equal(typed_rpc_init(&server, duplicate, 2), SALTS_EALREADY);
    check_equal(typed_rpc_init(&server, &mount, 1), SALTS_OK);
    check_equal(chttp_application_start(&server.app), SALTS_OK);
    check_equal(chttp_application_port(&server.app, &port), SALTS_OK);
    check_true(snprintf(uri, sizeof(uri), "tcp://127.0.0.1:%u",
                        (unsigned int)port) > 0);

    native.workspace = workspace;
    native.workspace_bytes = sizeof(workspace);
    native.max_depth = 16u;
    native.max_items = 64u;
    native.max_owned_bytes = 1024u;
    options.connection_uri = uri;
    options.authority = "localhost";
    options.target = "/rpc";
    options.deadline_ms = TYPED_TIMEOUT_MS;
    options.method_plan = plan;
    options.native_binding = &binding;
    options.native_options = &native;
    options.request = &request;
    options.request_bytes = sizeof(request);
    options.response = &response;
    options.response_bytes = sizeof(response);

    check_equal(chttp_client_init(&client, &client_config), SALTS_OK);
    options.request_id = UINT64_C(501);
    check_equal(chttp_client_rpc_call(&client, &options, &outcome, &error), SALTS_OK);
    check_equal(outcome.kind, CHTTP_CLIENT_RPC_SUCCESS);
    check_equal(response.sum, (uint32_t)11u);

    request = (AddRequest){2u, 5u, 3u, 1u};
    response = (AddResponse){0};
    outcome = (chttp_client_rpc_outcome)CHTTP_CLIENT_RPC_OUTCOME_INIT;
    options.request_id = UINT64_C(502);
    check_equal(chttp_client_rpc_call(&client, &options, &outcome, &error), SALTS_OK);
    check_equal(outcome.kind, CHTTP_CLIENT_RPC_SUCCESS);
    check_equal(response.sum, (uint32_t)17u);

    request = (AddRequest){99u, 1u, 1u, 1u};
    response = (AddResponse){0};
    outcome = (chttp_client_rpc_outcome)CHTTP_CLIENT_RPC_OUTCOME_INIT;
    options.request_id = UINT64_C(503);
    check_equal(chttp_client_rpc_call(&client, &options, &outcome, &error), SALTS_OK);
    check_equal(outcome.kind, CHTTP_CLIENT_RPC_REMOTE_ERROR);
    check_equal(outcome.remote_code, INT64_C(-32000));
    check_equal(chttp_client_destroy(&client, TYPED_TIMEOUT_MS), SALTS_OK);

    /* The same immutable generated MethodPlan must work on the existing
     * asynchronous HTTP Owner; caller borrows response storage until the
     * sole terminal callback, with no duplicate wire ID publication. */
    request = (AddRequest){3u, 4u, 2u, 1u};
    response = (AddResponse){0};
    options.request_id = UINT64_C(504);
    check_equal(chttp_async_client_init(&async_client, &client_config), SALTS_OK);
    check_equal(chttp_async_client_rpc_call(
        &async_client, &options, turboagent_typed_async_complete,
        &typed_async_probe, &async_handle), SALTS_OK);
    check_true(async_handle.slot != 0u && async_handle.generation != 0u);
    {
      AddResponse rejected = {.sum = UINT32_C(0xdecafbad)};
      chttp_client_rpc_call_options duplicate = options;
      chttp_request denied = {0};
      duplicate.response = &rejected;
      check_equal(chttp_async_client_rpc_call(
          &async_client, &duplicate, turboagent_typed_async_complete,
          &typed_async_probe, &denied), SALTS_EALREADY);
      check_equal(denied.slot, 0u);
      check_equal(rejected.sum, UINT32_C(0xdecafbad));
      check_equal(typed_async_probe.terminals, 0);
    }
    async_deadline = monotonic_ms() + TYPED_TIMEOUT_MS;
    while (typed_async_probe.terminals == 0 &&
           monotonic_ms() < async_deadline) {
      size_t completions = 0u;
      check_equal(chttp_async_client_poll(&async_client, 5u, &completions), SALTS_OK);
    }
    check_equal(typed_async_probe.terminals, 1);
    check_equal(typed_async_probe.status, SALTS_OK);
    check_equal(typed_async_probe.kind, CHTTP_CLIENT_RPC_SUCCESS);
    check_equal(response.sum, (uint32_t)11u);
    check_equal(chttp_async_request_cancel(&async_client, async_handle), SALTS_ENOENT);
    check_equal(chttp_async_client_stop(&async_client, TYPED_TIMEOUT_MS), SALTS_OK);
    check_equal(chttp_async_client_destroy(&async_client), SALTS_OK);
    check_equal(typed_async_probe.terminals, 1);

    check_equal(chttp_application_close(&server.app, TYPED_TIMEOUT_MS), SALTS_OK);
    check_null(server.app.impl);
    data_bind_rpc_method_plan_free(plan);
    data_bind_free(contract);
  }

  it("pins a real Plugin DSO Generation and rejects its stale ref after reload") {
    static const char schema[] =
        "message AddRequest { @Min(1) uint32 left; uint32 right;"
        " optional uint32 scale default 1; }"
        "message AddResponse { @Max(100) uint32 sum; }"
        "service Calc { Add: AddRequest -> AddResponse; }";
    DataBind *contract = NULL;
    DataBindError parse_error = DATA_BIND_ERROR_INIT;
    DataBindBindingPlanDiagnostic diagnostics =
        DATA_BIND_BINDING_PLAN_DIAGNOSTIC_INIT;
    DataBindRpcMethodPlan *plan = NULL;
    const DataBindRpcProjectionConfig *projection = NULL;
    DataBindServiceNativeBinding binding =
        DATA_BIND_SERVICE_NATIVE_BINDING_INIT(
            FunctionMeta(turboagent_typed_add),
            &ADD_REQUEST_NATIVE, &ADD_RESPONSE_NATIVE);
    DataBindNativeExecution execution =
        (DataBindNativeExecution)DATA_BIND_NATIVE_EXECUTION_INIT;
    cmeta_plugin_registry registry = {0};
    cmeta_plugin_ref ref = {0};
    cmeta_plugin_lease discovery = {0};
    cmeta_plugin_lifecycle_info lifecycle = {0};
    const cmeta_plugin_registry_config registry_config = {.capacity = 1u};
    const cmeta_plugin_manifest *manifest = NULL;
    const cmeta_plugin_export *entry = NULL;
    const turboagent_rpc_provider_dso_offer *offer = NULL;
    turboagent_rpc_provider_dso_probe probe = {0};
    bool quiescent = false;
    typed_rpc_server server = {0};
    chttp_server_config server_config = agent_http_test_server_config();
    chttp_server_rpc_config rpc_config = CHTTP_SERVER_RPC_CONFIG_INIT;
    chttp_rpc_method mount = {0};
    chttp_client client = {0};
    chttp_client_config client_config = typed_client_config();
    chttp_client_rpc_call_options call = CHTTP_CLIENT_RPC_CALL_OPTIONS_INIT;
    chttp_client_rpc_outcome outcome = CHTTP_CLIENT_RPC_OUTCOME_INIT;
    DataBindNativeOptions native = DATA_BIND_NATIVE_OPTIONS_INIT;
    unsigned char workspace[4096];
    AddRequest request = {3u, 4u, 2u, 1u};
    AddResponse response = {0};
    crpc_error call_error = {0};
    uint16_t port = 0u;
    char uri[64];
    turboagent_typed_call_thread pending = {0};
    sync_thread_t blocked = {0};
    uint64_t deadline = 0u;
    int entered = 0;
    static const char bad_partial[] =
        "{\"jsonrpc\":\"2.0\",\"method\":\"calc.add\",\"params\":[3,\"not-uint\",2],\"id\":600}";
    static const char bad_native_result[] =
        "{\"jsonrpc\":\"2.0\",\"method\":\"calc.add\",\"params\":[80,22,1],\"id\":602}";
    static const chttp_header json_headers[] = {
        {"Content-Type", "application/json"}, {"Accept", "application/json"}};
    chttp_response invalid_response = {0};
    chttp_error invalid_error = {0};
    chttp_options invalid_post = {0};

    projection = data_bind_rpc_projection_artifact_find(
        &databind_turboagent_typed_rpc_rpc_projection, "Calc", "Add");
    check_not_null(projection);
    check_equal(data_bind_create_from_text(
        schema, sizeof(schema)-1u, &contract, &parse_error), DATA_BIND_OK);
    check_equal(data_bind_rpc_method_plan_compile_service(
        contract, "Calc", "Add", projection, &binding, &plan, &diagnostics), DATA_BIND_OK);

    /* Address of the native business callback is *only* acquired by the
     * installed Salts Plugin registry from a genuinely loaded shared library. */
    check_equal(cmeta_plugin_registry_init(&registry, &registry_config), CMETA_PLUGIN_OK);
    check_equal(cmeta_plugin_registry_load(
        &registry, TURBOAGENT_RPC_PROVIDER_DSO_PATH, &ref), CMETA_PLUGIN_OK);
    check_equal(cmeta_plugin_registry_start(&registry, ref), CMETA_PLUGIN_OK);
    check_equal(cmeta_plugin_registry_acquire(
        &registry, ref, &discovery, &manifest), CMETA_PLUGIN_OK);
    check_equal(cmeta_plugin_manifest_find_export(
        manifest, TURBOAGENT_RPC_PROVIDER_DSO_EXPORT, &entry), CMETA_PLUGIN_OK);
    check_equal(cmeta_plugin_export_require_function(
        entry, TURBOAGENT_RPC_PROVIDER_DSO_CONTRACT,
        TURBOAGENT_RPC_PROVIDER_DSO_VERSION, 0u), CMETA_PLUGIN_OK);
    check_true(cmeta_function_abi_contract_compatible(
        FunctionAbi(turboagent_rpc_provider_dso_get_offer),
        entry->value.function.abi));
    check_true(entry->value.function.invoke(
        entry->value.function.context, &offer, NULL, 0u));
    check_not_null(offer);
    check_true(offer->invoke != NULL);
    atomic_init(&probe.enabled, 0);
    atomic_init(&probe.entered, 0);
    atomic_init(&probe.release, 0);
    atomic_init(&probe.invoked, 0);
    execution.function = FunctionMeta(turboagent_typed_add);
    execution.abi = FunctionAbi(turboagent_typed_add);
    execution.invoke = offer->invoke;
    execution.context = &probe;

    rpc_config.method_capacity = 2u;
    rpc_config.max_inflight_calls = 2u;
    rpc_config.native_max_items = 64u;
    rpc_config.native_max_owned_bytes = 1024u;
    mount.path = "/rpc";
    mount.codec = contract;
    mount.plan = plan;
    mount.binding = &binding;
    mount.execution = &execution;
    mount.plugin_registry = &registry;
    mount.plugin_ref = ref;
    typed_rpc_configure(&server, &server_config, &rpc_config);
    check_equal(typed_rpc_init(&server, &mount, 1), SALTS_OK);
    check_equal(cmeta_plugin_registry_release(
        &registry, &discovery), CMETA_PLUGIN_OK);
    check_equal(cmeta_plugin_registry_get_lifecycle(
        &registry, ref, &lifecycle), CMETA_PLUGIN_OK);
    check_equal(lifecycle.active_leases, (size_t)1u);
    check_equal(chttp_application_start(&server.app), SALTS_OK);
    check_equal(chttp_application_port(&server.app, &port), SALTS_OK);
    check_true(snprintf(uri, sizeof(uri), "tcp://127.0.0.1:%u",
                        (unsigned int)port) > 0);

    native.workspace = workspace;
    native.workspace_bytes = sizeof(workspace);
    native.max_depth = 16u;
    native.max_items = 64u;
    native.max_owned_bytes = 1024u;
    call.connection_uri = uri;
    call.authority = "localhost";
    call.target = "/rpc";
    call.deadline_ms = TYPED_TIMEOUT_MS;
    call.method_plan = plan;
    call.native_binding = &binding;
    call.native_options = &native;
    call.request = &request;
    call.request_bytes = sizeof(request);
    call.response = &response;
    call.response_bytes = sizeof(response);
    call.request_id = UINT64_C(601);
    check_equal(chttp_client_init(&client, &client_config), SALTS_OK);
    /* Partial native ingress: "left" decoded before invalid "right".
     * The Provider must NOT execute, and the bounded slot must be reusable. */
    invalid_post.connection_uri = uri;
    invalid_post.authority = "localhost";
    invalid_post.target = "/rpc";
    invalid_post.headers = json_headers;
    invalid_post.header_count = 2u;
    invalid_post.body = bad_partial;
    invalid_post.body_size = sizeof(bad_partial) - 1u;
    invalid_post.timeout_ms = TYPED_TIMEOUT_MS;
    check_equal(chttp_post(&client, &invalid_post, &invalid_response, &invalid_error),
                SALTS_OK);
    check_equal(invalid_response.status_code, 200u);
    check_true(turboagent_rpc_body_contains(&invalid_response, "\"code\":-32602"));
    check_equal(atomic_load_explicit(&probe.invoked, memory_order_acquire), 0);
    chttp_response_destroy(&invalid_response);
    /* Provider native output sum=102 violates @Max(100); no successful
     * response is published, and the next valid request reuses the slot. */
    invalid_post.body = bad_native_result;
    invalid_post.body_size = sizeof(bad_native_result) - 1u;
    check_equal(chttp_post(&client, &invalid_post, &invalid_response,
                           &invalid_error), SALTS_OK);
    check_equal(invalid_response.status_code, 200u);
    check_true(turboagent_rpc_body_contains(
        &invalid_response, "\"code\":-32603"));
    check_equal(atomic_load_explicit(&probe.invoked, memory_order_acquire), 1);
    chttp_response_destroy(&invalid_response);
    check_equal(response.sum, (uint32_t)0u);
    check_equal(chttp_client_rpc_call(&client, &call, &outcome, &call_error), SALTS_OK);
    check_equal(outcome.kind, CHTTP_CLIENT_RPC_SUCCESS);
    check_equal(response.sum, (uint32_t)11u);
    check_equal(atomic_load_explicit(
        &probe.invoked, memory_order_acquire), 2);
    check_equal(chttp_client_destroy(&client, TYPED_TIMEOUT_MS), SALTS_OK);

    /* A typed deadline expires on the SAME bounded CHttp async/HTTP request
     * slot after the real dynamically loaded Provider enters and remains at
     * its own native callback barrier. Timeout must win exactly once without
     * initializing the borrowed caller-visible native response. An incoming
     * late Provider result has no permission to publish a second terminal. */
    {
      chttp_async_client deadline_client = {0};
      chttp_client_config deadline_client_config = typed_client_config();
      chttp_client_rpc_call_options deadline_options =
          CHTTP_CLIENT_RPC_CALL_OPTIONS_INIT;
      DataBindNativeOptions deadline_native = DATA_BIND_NATIVE_OPTIONS_INIT;
      unsigned char deadline_workspace[4096];
      AddRequest deadline_request = {3u, 4u, 2u, 1u};
      AddResponse deadline_response = {.sum = UINT32_C(0xdecafbad)};
      turboagent_typed_async_probe deadline_probe = {0};
      chttp_request deadline_handle = {0};
      uint64_t entered_until;
      uint64_t terminal_until;
      int saw_entered;
      int poll_status = SALTS_OK;
      int invoked_before = atomic_load_explicit(
          &probe.invoked, memory_order_acquire);
      int premature_unload = CMETA_PLUGIN_OK;

      deadline_native.workspace = deadline_workspace;
      deadline_native.workspace_bytes = sizeof(deadline_workspace);
      deadline_native.max_depth = 16u;
      deadline_native.max_items = 64u;
      deadline_native.max_owned_bytes = 1024u;
      deadline_options.connection_uri = uri;
      deadline_options.authority = "localhost";
      deadline_options.target = "/rpc";
      deadline_options.request_id = UINT64_C(608);
      /* Below the test DSO's hard 3000 ms barrier ceiling; the timer is
       * observed using the real client poll loop, never a sleep/retry. */
      deadline_options.deadline_ms = 1500u;
      deadline_options.method_plan = plan;
      deadline_options.native_binding = &binding;
      deadline_options.native_options = &deadline_native;
      deadline_options.request = &deadline_request;
      deadline_options.request_bytes = sizeof(deadline_request);
      deadline_options.response = &deadline_response;
      deadline_options.response_bytes = sizeof(deadline_response);

      atomic_store_explicit(&probe.entered, 0, memory_order_release);
      atomic_store_explicit(&probe.release, 0, memory_order_release);
      atomic_store_explicit(&probe.enabled, 1, memory_order_release);
      check_equal(chttp_async_client_init(
          &deadline_client, &deadline_client_config), SALTS_OK);
      check_equal(chttp_async_client_rpc_call(
          &deadline_client, &deadline_options,
          turboagent_typed_async_complete, &deadline_probe,
          &deadline_handle), SALTS_OK);
      check_true(deadline_handle.slot != 0u &&
                 deadline_handle.generation != 0u);

      entered_until = monotonic_ms() + TYPED_TIMEOUT_MS;
      while (atomic_load_explicit(&probe.entered, memory_order_acquire) == 0 &&
             monotonic_ms() < entered_until && poll_status == SALTS_OK) {
        size_t completions = 0u;
        poll_status = chttp_async_client_poll(
            &deadline_client, 5u, &completions);
      }
      saw_entered = atomic_load_explicit(
          &probe.entered, memory_order_acquire);
      terminal_until = monotonic_ms() + TYPED_TIMEOUT_MS;
      while (deadline_probe.terminals == 0 &&
             monotonic_ms() < terminal_until &&
             poll_status == SALTS_OK) {
        size_t completions = 0u;
        poll_status = chttp_async_client_poll(
            &deadline_client, 5u, &completions);
      }
      if (saw_entered != 0 && deadline_probe.terminals != 0)
        premature_unload = cmeta_plugin_registry_unload(&registry, ref);
      /* Always release native DSO execution BEFORE any assertion, including
       * the failure paths. No callback may retain unbounded test ownership. */
      atomic_store_explicit(&probe.release, 1, memory_order_release);
      atomic_store_explicit(&probe.enabled, 0, memory_order_release);

      check_equal(poll_status, SALTS_OK);
      check_equal(saw_entered, 1);
      check_equal(atomic_load_explicit(
          &probe.invoked, memory_order_acquire), invoked_before + 1);
      check_equal(premature_unload, CMETA_PLUGIN_BUSY);
      check_equal(deadline_probe.terminals, 1);
      check_equal(deadline_probe.status, SALTS_ETIMEDOUT);
      check_equal(deadline_probe.kind, CHTTP_CLIENT_RPC_NONE);
      check_equal(deadline_response.sum, UINT32_C(0xdecafbad));
      check_equal(chttp_async_request_cancel(
          &deadline_client, deadline_handle), SALTS_ENOENT);
      {
        size_t completions = 0u;
        check_equal(chttp_async_client_poll(
            &deadline_client, 0u, &completions), SALTS_OK);
      }
      check_equal(deadline_probe.terminals, 1);
      check_equal(chttp_async_client_stop(
          &deadline_client, TYPED_TIMEOUT_MS), SALTS_OK);
      check_equal(chttp_async_client_destroy(&deadline_client), SALTS_OK);
      check_equal(deadline_probe.terminals, 1);
      check_equal(cmeta_plugin_registry_get_lifecycle(
          &registry, ref, &lifecycle), CMETA_PLUGIN_OK);
      check_equal(lifecycle.active_leases, (size_t)1u);
    }

    /* A *typed asynchronous* RPC enters the actual dynamically loaded
     * Provider before its generation-safe CNet request is cancelled. The
     * Provider is held at a deterministic barrier, not simulated in-host. */
    {
      chttp_async_client async_client = {0};
      chttp_client_config async_config = typed_client_config();
      chttp_client_rpc_call_options async_options =
          CHTTP_CLIENT_RPC_CALL_OPTIONS_INIT;
      DataBindNativeOptions async_native = DATA_BIND_NATIVE_OPTIONS_INIT;
      unsigned char async_workspace[4096];
      AddRequest async_request = {3u, 4u, 2u, 1u};
      AddResponse async_result = {.sum = UINT32_C(0xdecafbad)};
      turboagent_typed_async_probe async_probe = {0};
      chttp_request async_handle = {0};
      uint64_t entered_deadline;
      uint64_t terminal_deadline;
      int async_entered = 0;
      int poll_status = SALTS_OK;
      int cancel_admission = SALTS_EINVAL;
      int duplicate_cancel = SALTS_EINVAL;
      int unload_while_executing = 0;

      async_native.workspace = async_workspace;
      async_native.workspace_bytes = sizeof(async_workspace);
      async_native.max_depth = 16u;
      async_native.max_items = 64u;
      async_native.max_owned_bytes = 1024u;
      async_options.connection_uri = uri;
      async_options.authority = "localhost";
      async_options.target = "/rpc";
      async_options.request_id = UINT64_C(609);
      async_options.deadline_ms = TYPED_TIMEOUT_MS;
      async_options.method_plan = plan;
      async_options.native_binding = &binding;
      async_options.native_options = &async_native;
      async_options.request = &async_request;
      async_options.request_bytes = sizeof(async_request);
      async_options.response = &async_result;
      async_options.response_bytes = sizeof(async_result);

      atomic_store_explicit(&probe.entered, 0, memory_order_release);
      atomic_store_explicit(&probe.release, 0, memory_order_release);
      atomic_store_explicit(&probe.enabled, 1, memory_order_release);
      check_equal(chttp_async_client_init(&async_client, &async_config), SALTS_OK);
      check_equal(chttp_async_client_rpc_call(
          &async_client, &async_options, turboagent_typed_async_complete,
          &async_probe, &async_handle), SALTS_OK);
      check_true(async_handle.slot != 0u && async_handle.generation != 0u);

      entered_deadline = monotonic_ms() + 2000u;
      while (atomic_load_explicit(&probe.entered, memory_order_acquire) == 0 &&
             monotonic_ms() < entered_deadline) {
        size_t completions = 0u;
        poll_status = chttp_async_client_poll(&async_client, 5u, &completions);
        if (poll_status != SALTS_OK) break;
      }
      async_entered = atomic_load_explicit(
          &probe.entered, memory_order_acquire);

      /* Don't leave an executing DSO blocked if a precondition fails; record
       * each return value and publish release before checking assertions. */
      if (async_entered != 0 && poll_status == SALTS_OK) {
        unload_while_executing =
            cmeta_plugin_registry_unload(&registry, ref);
        cancel_admission =
            chttp_async_request_cancel(&async_client, async_handle);
        duplicate_cancel =
            chttp_async_request_cancel(&async_client, async_handle);
      }
      atomic_store_explicit(&probe.release, 1, memory_order_release);
      atomic_store_explicit(&probe.enabled, 0, memory_order_release);
      check_equal(poll_status, SALTS_OK);
      check_equal(async_entered, 1);
      check_equal(unload_while_executing, CMETA_PLUGIN_BUSY);
      check_equal(cancel_admission, SALTS_OK);
      check_equal(duplicate_cancel, SALTS_EALREADY);

      terminal_deadline = monotonic_ms() + TYPED_TIMEOUT_MS;
      while (async_probe.terminals == 0 &&
             monotonic_ms() < terminal_deadline) {
        size_t completions = 0u;
        poll_status = chttp_async_client_poll(&async_client, 5u, &completions);
        if (poll_status != SALTS_OK) break;
      }
      check_equal(poll_status, SALTS_OK);
      check_equal(async_probe.terminals, 1);
      check_equal(async_probe.status, SALTS_ECANCELED);
      check_equal(async_result.sum, UINT32_C(0xdecafbad));
      check_equal(chttp_async_request_cancel(
          &async_client, async_handle), SALTS_ENOENT);
      {
        size_t completions = 0u;
        check_equal(chttp_async_client_poll(
            &async_client, 0u, &completions), SALTS_OK);
      }
      check_equal(async_probe.terminals, 1);
      check_equal(chttp_async_client_stop(
          &async_client, TYPED_TIMEOUT_MS), SALTS_OK);
      check_equal(chttp_async_client_destroy(&async_client), SALTS_OK);
      check_equal(async_probe.terminals, 1);
      check_equal(cmeta_plugin_registry_get_lifecycle(
          &registry, ref, &lifecycle), CMETA_PLUGIN_OK);
      check_equal(lifecycle.active_leases, (size_t)1u);
      check_equal(cmeta_plugin_registry_unload(
          &registry, ref), CMETA_PLUGIN_BUSY);
    }

    /* Deterministic concurrent Provider entry vs Server stop/unload:
     * the native invoke function physically resides inside this DSO, and the
     * test cannot release the old generation before all borrowed calls end. */
    pending.plan = plan;
    pending.binding = &binding;
    pending.request = (AddRequest){2u, 5u, 3u, 1u};
    check_true(snprintf(pending.uri, sizeof(pending.uri), "%s", uri) > 0);
    atomic_init(&pending.finished, 0);
    atomic_store_explicit(&probe.entered, 0, memory_order_release);
    atomic_store_explicit(&probe.release, 0, memory_order_release);
    atomic_store_explicit(&probe.enabled, 1, memory_order_release);
    check_equal(sync_thread_create(
        &blocked, turboagent_typed_call_worker, &pending), SALTS_OK);
    deadline = monotonic_ms() + 2500u;
    while (atomic_load_explicit(&probe.entered, memory_order_acquire) == 0 &&
           monotonic_ms() < deadline)
      sync_thread_yield();
    entered = atomic_load_explicit(&probe.entered, memory_order_acquire);
    if (entered != 0) {
      check_equal(cmeta_plugin_registry_request_stop(
          &registry, ref), CMETA_PLUGIN_OK);
      check_equal(cmeta_plugin_registry_unload(
          &registry, ref), CMETA_PLUGIN_BUSY);
      check_equal(chttp_application_close(&server.app, 10u), SALTS_ETIMEDOUT);
      check_not_null(server.app.impl);
      check_equal(cmeta_plugin_registry_get_lifecycle(
          &registry, ref, &lifecycle), CMETA_PLUGIN_OK);
      check_equal(lifecycle.active_leases, (size_t)1u);
    }
    atomic_store_explicit(&probe.release, 1, memory_order_release);
    check_equal(sync_thread_join(&blocked), SALTS_OK);
    sync_thread_destroy(&blocked);
    check_equal(entered, 1);
    check_equal(atomic_load_explicit(&pending.finished, memory_order_acquire), 1);
    /* Application close may cancel response publication while the provider
     * callback is still pinned. Only a delivered response can contain a sum. */
    if (pending.status == SALTS_OK) {
      check_equal(pending.kind, CHTTP_CLIENT_RPC_SUCCESS);
      check_equal(pending.response.sum, (uint32_t)17u);
    } else {
      check_true(pending.status == SALTS_EPROTO || pending.status == SALTS_ECONNRESET ||
                 pending.status == SALTS_ECANCELED || pending.status == SALTS_EOF);
      check_equal(pending.kind, CHTTP_CLIENT_RPC_NONE);
      check_equal(pending.response.sum, (uint32_t)0u);
    }

    /* Stop is not permission to unload the Provider callback while the
     * Server still retains its Generation pin. */
    check_equal(cmeta_plugin_registry_unload(
        &registry, ref), CMETA_PLUGIN_BUSY);
    check_equal(chttp_application_close(&server.app, TYPED_TIMEOUT_MS), SALTS_OK);
    check_equal(cmeta_plugin_registry_unload(
        &registry, ref), CMETA_PLUGIN_BUSY);
    check_null(server.app.impl);
    check_equal(cmeta_plugin_registry_poll_quiescent(
        &registry, ref, &quiescent), CMETA_PLUGIN_OK);
    check_true(quiescent);
    check_equal(cmeta_plugin_registry_unload(
        &registry, ref), CMETA_PLUGIN_OK);
    /* End every borrow of the old DSO before loading its replacement. The
     * numeric old Ref is kept only as rejected input within this SAME Registry
     * lifetime; no old descriptor, offer or callable is reused after unload. */
    manifest = NULL;
    entry = NULL;
    offer = NULL;
    execution.invoke = NULL;
    {
      cmeta_plugin_ref replacement = {0};
      cmeta_plugin_lease refused = {0};
      typed_rpc_server replacement_server = {0};
      chttp_server_config replacement_config = agent_http_test_server_config();
      chttp_server_rpc_config replacement_rpc = rpc_config;
      chttp_client replacement_client = {0};
      chttp_client_config replacement_client_config = typed_client_config();

      /* Capacity one forces reuse of the physical slot with a new generation. */
      check_equal(cmeta_plugin_registry_count(&registry), (size_t)0u);
      check_equal(cmeta_plugin_registry_load(
          &registry, TURBOAGENT_RPC_PROVIDER_DSO_PATH, &replacement), CMETA_PLUGIN_OK);
      check_equal(replacement.slot, ref.slot);
      check_not_equal(replacement.generation, ref.generation);
      check_equal(cmeta_plugin_registry_start(
          &registry, replacement), CMETA_PLUGIN_OK);
      check_equal(cmeta_plugin_registry_acquire(
          &registry, ref, &refused, &manifest), CMETA_PLUGIN_STALE);
      check_null(manifest);
      check_equal(refused.plugin.slot, (uint32_t)0u);
      check_equal(refused.plugin.generation, (uint32_t)0u);
      check_equal(refused.slot, (uint32_t)0u);
      check_equal(refused.generation, (uint32_t)0u);
      check_equal(cmeta_plugin_registry_get_lifecycle(
          &registry, replacement, &lifecycle), CMETA_PLUGIN_OK);
      check_equal(lifecycle.active_leases, (size_t)0u);

      check_equal(cmeta_plugin_registry_acquire(
          &registry, replacement, &discovery, &manifest), CMETA_PLUGIN_OK);
      check_equal(cmeta_plugin_manifest_find_export(
          manifest, TURBOAGENT_RPC_PROVIDER_DSO_EXPORT, &entry), CMETA_PLUGIN_OK);
      check_equal(cmeta_plugin_export_require_function(
          entry, TURBOAGENT_RPC_PROVIDER_DSO_CONTRACT,
          TURBOAGENT_RPC_PROVIDER_DSO_VERSION, 0u), CMETA_PLUGIN_OK);
      check_true(cmeta_function_abi_contract_compatible(
          FunctionAbi(turboagent_rpc_provider_dso_get_offer), entry->value.function.abi));
      check_true(entry->value.function.invoke(
          entry->value.function.context, &offer, NULL, 0u));
      check_not_null(offer);
      check_true(offer->invoke != NULL);
      execution.invoke = offer->invoke;
      atomic_store_explicit(&probe.invoked, 0, memory_order_release);
      atomic_store_explicit(&probe.enabled, 0, memory_order_release);
      replacement_rpc.method_capacity = 1u;
      typed_rpc_configure(&replacement_server, &replacement_config, &replacement_rpc);

      /* The CHttp Owner maps failed Plugin acquisition to EBUSY. Use only
       * currently leased code and host-owned descriptors for this rejection;
       * failure must neither leak a lease nor consume the one method slot. */
      mount.plugin_ref = ref;
      check_equal(typed_rpc_init(&replacement_server, &mount, 1), SALTS_EBUSY);
      check_equal(atomic_load_explicit(&probe.invoked, memory_order_acquire), 0);
      check_equal(cmeta_plugin_registry_get_lifecycle(
          &registry, replacement, &lifecycle), CMETA_PLUGIN_OK);
      check_equal(lifecycle.active_leases, (size_t)1u);
      mount.plugin_ref = replacement;
      check_equal(typed_rpc_init(&replacement_server, &mount, 1), SALTS_OK);
      check_equal(cmeta_plugin_registry_release(
          &registry, &discovery), CMETA_PLUGIN_OK);
      check_equal(cmeta_plugin_registry_get_lifecycle(
          &registry, replacement, &lifecycle), CMETA_PLUGIN_OK);
      check_equal(lifecycle.active_leases, (size_t)1u);
      check_equal(chttp_application_start(&replacement_server.app), SALTS_OK);
      check_equal(chttp_application_port(&replacement_server.app, &port), SALTS_OK);
      check_true(snprintf(uri, sizeof(uri), "tcp://127.0.0.1:%u",
                          (unsigned int)port) > 0);
      response.sum = UINT32_C(0xdecafbad);
      call.request_id = UINT64_C(701);
      check_equal(chttp_client_init(
          &replacement_client, &replacement_client_config), SALTS_OK);
      check_equal(chttp_client_rpc_call(
          &replacement_client, &call, &outcome, &call_error), SALTS_OK);
      check_equal(outcome.kind, CHTTP_CLIENT_RPC_SUCCESS);
      check_equal(response.sum, (uint32_t)11u);
      check_equal(atomic_load_explicit(&probe.invoked, memory_order_acquire), 1);
      check_equal(chttp_client_destroy(&replacement_client, TYPED_TIMEOUT_MS), SALTS_OK);
      check_equal(cmeta_plugin_registry_request_stop(
          &registry, replacement), CMETA_PLUGIN_OK);
      check_equal(cmeta_plugin_registry_unload(
          &registry, replacement), CMETA_PLUGIN_BUSY);
      check_equal(chttp_application_close(&replacement_server.app, TYPED_TIMEOUT_MS), SALTS_OK);
      check_null(replacement_server.app.impl);
      check_equal(cmeta_plugin_registry_get_lifecycle(
          &registry, replacement, &lifecycle), CMETA_PLUGIN_OK);
      check_equal(lifecycle.active_leases, (size_t)0u);
      check_equal(cmeta_plugin_registry_poll_quiescent(
          &registry, replacement, &quiescent), CMETA_PLUGIN_OK);
      check_true(quiescent);
      check_equal(cmeta_plugin_registry_unload(
          &registry, replacement), CMETA_PLUGIN_OK);
      manifest = NULL;
      entry = NULL;
      offer = NULL;
      execution.invoke = NULL;
    }
    check_equal(cmeta_plugin_registry_destroy(&registry), CMETA_PLUGIN_OK);
    data_bind_rpc_method_plan_free(plan);
    data_bind_free(contract);
  }
  it("holds a real Provider Generation through typed cancel, Server stop and DSO unload") {
    static const char schema[] =
        "message AddRequest { @Min(1) uint32 left; uint32 right;"
        " optional uint32 scale default 1; }"
        "message AddResponse { @Max(100) uint32 sum; }"
        "service Calc { Add: AddRequest -> AddResponse; }";
    DataBind *contract = NULL;
    DataBindError parse_error = DATA_BIND_ERROR_INIT;
    DataBindBindingPlanDiagnostic diagnostic =
        DATA_BIND_BINDING_PLAN_DIAGNOSTIC_INIT;
    DataBindRpcMethodPlan *plan = NULL;
    const DataBindRpcProjectionConfig *projection;
    DataBindServiceNativeBinding binding =
        DATA_BIND_SERVICE_NATIVE_BINDING_INIT(
            FunctionMeta(turboagent_typed_add),
            &ADD_REQUEST_NATIVE, &ADD_RESPONSE_NATIVE);
    DataBindNativeExecution execution =
        (DataBindNativeExecution)DATA_BIND_NATIVE_EXECUTION_INIT;
    cmeta_plugin_registry registry = {0};
    cmeta_plugin_ref ref = {0};
    cmeta_plugin_lease discovery = {0};
    cmeta_plugin_lifecycle_info lifecycle = {0};
    const cmeta_plugin_registry_config registry_config = {.capacity = 1u};
    const cmeta_plugin_manifest *manifest = NULL;
    const cmeta_plugin_export *entry = NULL;
    const turboagent_rpc_provider_dso_offer *offer = NULL;
    turboagent_rpc_provider_dso_probe provider = {0};
    typed_rpc_server server = {0};
    chttp_server_config server_config = agent_http_test_server_config();
    chttp_server_rpc_config server_rpc = CHTTP_SERVER_RPC_CONFIG_INIT;
    chttp_rpc_method mount = {0};
    chttp_async_client client = {0};
    chttp_client_config client_config = typed_client_config();
    chttp_client_rpc_call_options call = CHTTP_CLIENT_RPC_CALL_OPTIONS_INIT;
    DataBindNativeOptions native = DATA_BIND_NATIVE_OPTIONS_INIT;
    unsigned char workspace[4096];
    AddRequest request = {3u, 4u, 2u, 1u};
    AddResponse response = {.sum = UINT32_C(0xdecafbad)};
    turboagent_typed_async_probe completed = {0};
    chttp_request handle = {0};
    uint16_t port = 0u;
    char uri[64];
    uint64_t deadline;
    int entered = 0;
    int poll_status = SALTS_OK;
    int cancel_status = SALTS_EINVAL;
    int duplicate_status = SALTS_EINVAL;
    cmeta_plugin_status stop_status = CMETA_PLUGIN_BUSY;
    cmeta_plugin_status unload_status = CMETA_PLUGIN_OK;
    cmeta_plugin_status lifecycle_status = CMETA_PLUGIN_BUSY;
    int short_stop = SALTS_OK;
    int close_retained = 0;
    size_t leases_during_stop = 0u;
    bool quiescent = false;

    projection = data_bind_rpc_projection_artifact_find(
        &databind_turboagent_typed_rpc_rpc_projection, "Calc", "Add");
    check_not_null(projection);
    check_equal(data_bind_create_from_text(
        schema, sizeof(schema)-1u, &contract, &parse_error), DATA_BIND_OK);
    check_equal(data_bind_rpc_method_plan_compile_service(
        contract, "Calc", "Add", projection, &binding, &plan, &diagnostic),
        DATA_BIND_OK);
    check_not_null(plan);

    /* An independent second plugin registry owns a new real dynamic DSO
     * generation. No callback address is linked into the host executable. */
    check_equal(cmeta_plugin_registry_init(&registry, &registry_config),
                CMETA_PLUGIN_OK);
    check_equal(cmeta_plugin_registry_load(
        &registry, TURBOAGENT_RPC_PROVIDER_DSO_PATH, &ref), CMETA_PLUGIN_OK);
    check_equal(cmeta_plugin_registry_start(&registry, ref), CMETA_PLUGIN_OK);
    check_equal(cmeta_plugin_registry_acquire(
        &registry, ref, &discovery, &manifest), CMETA_PLUGIN_OK);
    check_equal(cmeta_plugin_manifest_find_export(
        manifest, TURBOAGENT_RPC_PROVIDER_DSO_EXPORT, &entry), CMETA_PLUGIN_OK);
    check_equal(cmeta_plugin_export_require_function(
        entry, TURBOAGENT_RPC_PROVIDER_DSO_CONTRACT,
        TURBOAGENT_RPC_PROVIDER_DSO_VERSION, 0u), CMETA_PLUGIN_OK);
    check_true(cmeta_function_abi_contract_compatible(
        FunctionAbi(turboagent_rpc_provider_dso_get_offer),
        entry->value.function.abi));
    check_true(entry->value.function.invoke(
        entry->value.function.context, &offer, NULL, 0u));
    check_not_null(offer);
    check_true(offer->invoke != NULL);
    atomic_init(&provider.enabled, 1);
    atomic_init(&provider.entered, 0);
    atomic_init(&provider.release, 0);
    atomic_init(&provider.invoked, 0);
    execution.function = FunctionMeta(turboagent_typed_add);
    execution.abi = FunctionAbi(turboagent_typed_add);
    execution.invoke = offer->invoke;
    execution.context = &provider;

    server_rpc.method_capacity = 2u;
    server_rpc.max_inflight_calls = 2u;
    server_rpc.native_max_items = 64u;
    server_rpc.native_max_owned_bytes = 1024u;
    mount.path = "/rpc";
    mount.codec = contract;
    mount.plan = plan;
    mount.binding = &binding;
    mount.execution = &execution;
    mount.plugin_registry = &registry;
    mount.plugin_ref = ref;
    typed_rpc_configure(&server, &server_config, &server_rpc);
    check_equal(typed_rpc_init(&server, &mount, 1), SALTS_OK);
    check_equal(cmeta_plugin_registry_release(
        &registry, &discovery), CMETA_PLUGIN_OK);
    check_equal(cmeta_plugin_registry_get_lifecycle(
        &registry, ref, &lifecycle), CMETA_PLUGIN_OK);
    check_equal(lifecycle.active_leases, (size_t)1u);
    check_equal(chttp_application_start(&server.app), SALTS_OK);
    check_equal(chttp_application_port(&server.app, &port), SALTS_OK);
    check_true(snprintf(uri, sizeof(uri), "tcp://127.0.0.1:%u",
                        (unsigned int)port) > 0);

    native.workspace = workspace;
    native.workspace_bytes = sizeof(workspace);
    native.max_depth = 16u;
    native.max_items = 64u;
    native.max_owned_bytes = 1024u;
    call.connection_uri = uri;
    call.authority = "localhost";
    call.target = "/rpc";
    call.request_id = UINT64_C(701);
    call.deadline_ms = TYPED_TIMEOUT_MS;
    call.method_plan = plan;
    call.native_binding = &binding;
    call.native_options = &native;
    call.request = &request;
    call.request_bytes = sizeof(request);
    call.response = &response;
    call.response_bytes = sizeof(response);
    check_equal(chttp_async_client_init(&client, &client_config), SALTS_OK);
    check_equal(chttp_async_client_rpc_call(
        &client, &call, turboagent_typed_async_complete,
        &completed, &handle), SALTS_OK);
    check_true(handle.slot != 0u && handle.generation != 0u);

    /* The Provider's actual *dynamic library* code has entered and is
     * blocked before cancellation or Server stop is admitted. */
    deadline = monotonic_ms() + 2000u;
    while (atomic_load_explicit(&provider.entered, memory_order_acquire) == 0 &&
           monotonic_ms() < deadline) {
      size_t seen = 0u;
      poll_status = chttp_async_client_poll(&client, 5u, &seen);
      if (poll_status != SALTS_OK) break;
    }
    entered = atomic_load_explicit(&provider.entered, memory_order_acquire);
    if (entered != 0 && poll_status == SALTS_OK) {
      /* Cancellation is admitted on this active typed RPC; Server stop and
       * unload interleave with the same still-running Provider invocation. */
      cancel_status = chttp_async_request_cancel(&client, handle);
      duplicate_status = chttp_async_request_cancel(&client, handle);
      stop_status = cmeta_plugin_registry_request_stop(&registry, ref);
      unload_status = cmeta_plugin_registry_unload(&registry, ref);
      short_stop = chttp_application_close(&server.app, 10u);
      close_retained = server.app.impl != NULL;
      lifecycle_status = cmeta_plugin_registry_get_lifecycle(
          &registry, ref, &lifecycle);
      if (lifecycle_status == CMETA_PLUGIN_OK)
        leases_during_stop = lifecycle.active_leases;
    }
    /* Always unblock the DSO before evaluating test assertions, including
     * the negative-path preconditions: never strand a running callback. */
    atomic_store_explicit(&provider.release, 1, memory_order_release);
    check_equal(poll_status, SALTS_OK);
    check_equal(entered, 1);
    check_equal(cancel_status, SALTS_OK);
    check_equal(duplicate_status, SALTS_EALREADY);
    check_equal(stop_status, CMETA_PLUGIN_OK);
    check_equal(unload_status, CMETA_PLUGIN_BUSY);
    check_equal(short_stop, SALTS_ETIMEDOUT);
    check_true(close_retained);
    check_equal(lifecycle_status, CMETA_PLUGIN_OK);
    check_equal(leases_during_stop, (size_t)1u);

    deadline = monotonic_ms() + TYPED_TIMEOUT_MS;
    while (completed.terminals == 0 && monotonic_ms() < deadline) {
      size_t seen = 0u;
      poll_status = chttp_async_client_poll(&client, 5u, &seen);
      if (poll_status != SALTS_OK) break;
    }
    check_equal(poll_status, SALTS_OK);
    check_equal(completed.terminals, 1);
    check_equal(completed.status, SALTS_ECANCELED);
    check_equal(response.sum, UINT32_C(0xdecafbad));
    check_equal(chttp_async_request_cancel(&client, handle), SALTS_ENOENT);
    {
      size_t seen = 0u;
      check_equal(chttp_async_client_poll(&client, 0u, &seen), SALTS_OK);
    }
    check_equal(completed.terminals, 1);
    check_equal(chttp_async_client_stop(&client, TYPED_TIMEOUT_MS), SALTS_OK);
    check_equal(chttp_async_client_destroy(&client), SALTS_OK);

    /* A separate Owner must not admit the stopped generation, even while the
     * first Owner still pins its active DSO. Failed admission must not steal
     * or leak another lease, nor register an executable native method. */
    {
      typed_rpc_server rejected_server = {0};
      chttp_server_config rejected_config = agent_http_test_server_config();
      chttp_server_rpc_config rejected_rpc = CHTTP_SERVER_RPC_CONFIG_INIT;
      chttp_rpc_method rejected_mount = mount;
      cmeta_plugin_lifecycle_info after_refusal = {0};

      rejected_rpc.method_capacity = 1u;
      rejected_rpc.max_inflight_calls = 1u;
      rejected_rpc.native_max_items = 64u;
      rejected_rpc.native_max_owned_bytes = 1024u;
      typed_rpc_configure(&rejected_server, &rejected_config, &rejected_rpc);
      /* A missing generation half is an ABI error, not an unleased mount. */
      rejected_mount.plugin_ref = (cmeta_plugin_ref){0};
      check_equal(typed_rpc_init(&rejected_server, &rejected_mount, 1), SALTS_EINVAL);
      rejected_mount = mount;
      check_equal(typed_rpc_init(&rejected_server, &rejected_mount, 1), SALTS_EBUSY);
      check_equal(cmeta_plugin_registry_get_lifecycle(
          &registry, ref, &after_refusal), CMETA_PLUGIN_OK);
      check_equal(after_refusal.active_leases, (size_t)1u);
      check_null(rejected_server.app.impl);
    }

    /* The old Provider still belongs to Server until final drain/destroy.
     * Only the final quiescent unload may call native dlclose/FreeLibrary. */
    check_equal(chttp_application_close(&server.app, TYPED_TIMEOUT_MS), SALTS_OK);
    check_equal(cmeta_plugin_registry_unload(&registry, ref), CMETA_PLUGIN_BUSY);
    check_null(server.app.impl);
    check_equal(cmeta_plugin_registry_poll_quiescent(
        &registry, ref, &quiescent), CMETA_PLUGIN_OK);
    check_true(quiescent);
    check_equal(cmeta_plugin_registry_unload(&registry, ref), CMETA_PLUGIN_OK);
    check_equal(cmeta_plugin_registry_destroy(&registry), CMETA_PLUGIN_OK);
    check_equal(completed.terminals, 1);
    data_bind_rpc_method_plan_free(plan);
    data_bind_free(contract);
  }

}
