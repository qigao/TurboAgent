#include "turbo_agent_runtime_remote_chttp.h"

#include <json_parser.h>
#include <cmeta/data_reflect.h>

#include <stdlib.h>
#include <string.h>

static const char turbo_agent_runtime_remote_chttp_invalid_request[] =
    "{\"jsonrpc\":\"2.0\",\"result\":null,\"error\":{\"code\":-32600,"
    "\"message\":\"Invalid request\"},\"id\":null}";
static const char turbo_agent_runtime_remote_chttp_internal_error[] =
    "{\"jsonrpc\":\"2.0\",\"result\":null,\"error\":{\"code\":-32603,"
    "\"message\":\"Internal error\"},\"id\":null}";

static int turbo_agent_runtime_remote_chttp_reply(
    const chttp_invocation *response, unsigned int status, const char *body) {
  return chttp_invocation_respond(response, status, "application/json", body, strlen(body));
}

CHTTP_ACTION(turbo_agent_runtime_remote_chttp_handle);
int turbo_agent_runtime_remote_chttp_handle(void *self, const chttp_invocation *response) {
  turbo_agent_runtime_remote_chttp_endpoint_t *endpoint = self;
  turbo_agent_runtime_remote_t *remote = endpoint->dispatcher;
  const chttp_server_request_view *request = chttp_invocation_request(response);
  json_value_t *validated = NULL;
  char *request_text = NULL;
  char *response_text = NULL;
  int rc;

  if (!remote || !request || !response) {
    return SALTS_EINVAL;
  }
  if (request->method != endpoint->method) {
    return turbo_agent_runtime_remote_chttp_reply(
        response, 405u, turbo_agent_runtime_remote_chttp_invalid_request);
  }
  if (request->body_streamed || !request->body || request->body_size == 0u ||
      memchr(request->body, '\0', request->body_size) != NULL) {
    return turbo_agent_runtime_remote_chttp_reply(
        response, 400u, turbo_agent_runtime_remote_chttp_invalid_request);
  }

  validated = json_parse((const char *)request->body, request->body_size);
  if (!validated) {
    return turbo_agent_runtime_remote_chttp_reply(
        response, 400u, turbo_agent_runtime_remote_chttp_invalid_request);
  }
  json_free(validated);

  request_text = (char *)malloc(request->body_size + 1u);
  if (!request_text) {
    return turbo_agent_runtime_remote_chttp_reply(
        response, 500u, turbo_agent_runtime_remote_chttp_internal_error);
  }
  memcpy(request_text, request->body, request->body_size);
  request_text[request->body_size] = '\0';

  rc = turbo_agent_runtime_remote_dispatch_jsonrpc_text(
      remote, request_text, &response_text);
  free(request_text);
  if (rc != 0 || !response_text) {
    json_serialize_free(response_text);
    return turbo_agent_runtime_remote_chttp_reply(
        response, 500u, turbo_agent_runtime_remote_chttp_internal_error);
  }

  rc = chttp_invocation_respond(response, 200u, "application/json",
                          response_text, strlen(response_text));
  json_serialize_free(response_text);
  return rc;
}

cmeta_reflect_data(turbo_agent_runtime_remote_chttp_endpoint_t,
    "turboagent.remote.endpoint", cmeta_field(int, method));
cmeta_component_empty(TurboAgentRemoteRpc);

static cmeta_status remote_receiver(void *context, const cmeta_data_desc *config_type,
    const void *config, const salts_configurator_dependency *dependencies, size_t count,
    cmeta_object_ref *out) {
  (void)config_type;
  (void)config;
  (void)dependencies;
  if (count) return CMETA_INVALID_ARGUMENT;
  return cmeta_object_borrow(out, context,
      cmeta_reflected_data(turbo_agent_runtime_remote_chttp_endpoint_t), NULL);
}

int turbo_agent_runtime_remote_chttp_endpoint_init(
    turbo_agent_runtime_remote_chttp_endpoint_t *endpoint,
    turbo_agent_runtime_remote_t *remote, const char *path) {
  if (!endpoint || !remote || (path && *path && *path != '/')) return SALTS_EINVAL;
  const char *route = path && *path ? path : "/v1/runtime/jsonrpc";
  const chttp_action action = CHTTP_POST(route, turbo_agent_runtime_remote_chttp_handle);
  *endpoint = (turbo_agent_runtime_remote_chttp_endpoint_t){
      .dispatcher = remote, .method = CHTTP_METHOD_POST,
      .provider = {sizeof(endpoint->provider), SALTS_CONFIGURATOR_PROVIDER_BINDING_ABI_VERSION,
                   cmeta_component_meta(TurboAgentRemoteRpc), endpoint, NULL, remote_receiver, NULL, NULL},
      .component = {&endpoint->provider, NULL, NULL},
      .action = action,
      .controller = {.component_id = "TurboAgentRemoteRpc",
                     .receiver = cmeta_reflected_data(turbo_agent_runtime_remote_chttp_endpoint_t),
                     .actions = &endpoint->action, .action_count = 1u}};
  return SALTS_OK;
}
