#ifndef TURBO_AGENT_HTTP_TEST_SUPPORT_H
#define TURBO_AGENT_HTTP_TEST_SUPPORT_H

#include <chttp_app/application.h>
#include <cmeta/data_reflect.h>
#include <string.h>

enum { AGENT_HTTP_TEST_TIMEOUT_MS = 5000, AGENT_HTTP_TEST_BODY_BYTES = 64 * 1024 };

/* Shared loopback fixture limits; never reads credentials or opens a public port. */
static chttp_server_config agent_http_test_server_config(void) {
  chttp_server_config config = {0};
  config.host = "127.0.0.1";
  config.port = 0;
  config.backlog = 4;
#if defined(_WIN32)
  config.network.backend = NATIVE_IO_BACKEND_IOCP;
#elif defined(__linux__)
  config.network.backend = NATIVE_IO_BACKEND_EPOLL;
#else
  config.network.backend = NATIVE_IO_BACKEND_KQUEUE;
#endif
  config.network.connection_capacity = 4;
  config.network.command_capacity = 32;
  config.network.request_capacity = 32;
  config.network.completion_batch_capacity = 4;
  config.network.event_capacity = 32;
  config.network.max_send_bytes = AGENT_HTTP_TEST_BODY_BYTES;
  config.network.receive_buffer_bytes = AGENT_HTTP_TEST_BODY_BYTES;
  config.network.connect_timeout_ms = AGENT_HTTP_TEST_TIMEOUT_MS;
  config.network.read_timeout_ms = AGENT_HTTP_TEST_TIMEOUT_MS;
  config.network.write_timeout_ms = AGENT_HTTP_TEST_TIMEOUT_MS;
  config.route_capacity = 1;
  config.middleware_capacity = 1;
  config.max_route_middleware_count = 1;
  config.max_route_param_count = 1;
  config.max_route_param_bytes = 256;
  config.max_target_bytes = 256;
  config.max_header_count = 32;
  config.max_header_bytes = 8192;
  config.max_request_body_bytes = AGENT_HTTP_TEST_BODY_BYTES;
  config.max_response_header_count = 32;
  config.max_response_header_bytes = 8192;
  config.max_response_body_bytes = AGENT_HTTP_TEST_BODY_BYTES;
  config.buffer_capacity_bytes = 1024 * 1024;
  config.poll_slice_ms = 1;
  return config;
}

typedef int (*agent_http_test_handler)(void *, const chttp_server_request_view *, const chttp_invocation *);

typedef struct agent_http_test_server {
  chttp_application app;
  salts_configurator_provider_binding provider;
  salts_configurator_deployment component;
  chttp_action action;
  chttp_controller controller;
  agent_http_test_handler handler;
  void *context;
  int method;
} agent_http_test_server;

cmeta_reflect_data(agent_http_test_server, "turboagent.test.http", cmeta_field(int, method));
cmeta_component_empty(TurboTestController);
CHTTP_ACTION(agent_http_test_dispatch);
int agent_http_test_dispatch(void *self, const chttp_invocation *invocation) {
  agent_http_test_server *server = self;
  return server->handler(server->context, chttp_invocation_request(invocation), invocation);
}

static cmeta_status agent_http_test_receiver(void *ctx, const cmeta_data_desc *type,
    const void *config, const salts_configurator_dependency *deps, size_t count,
    cmeta_object_ref *out) {
  (void)type;
  (void)config;
  (void)deps;
  if (count) return CMETA_INVALID_ARGUMENT;
  return cmeta_object_borrow(out, ctx, cmeta_reflected_data(agent_http_test_server), NULL);
}

static int agent_http_test_server_init(agent_http_test_server *server, const chttp_server_config *http,
    const char *path, agent_http_test_handler handler, void *context) {
  chttp_application_config config = chttp_application_config_default();
  const chttp_action action = CHTTP_POST(path, agent_http_test_dispatch);
  *server = (agent_http_test_server){
      .provider = {sizeof(server->provider), SALTS_CONFIGURATOR_PROVIDER_BINDING_ABI_VERSION,
                   cmeta_component_meta(TurboTestController), server, NULL, agent_http_test_receiver, NULL, NULL},
      .component = {&server->provider, NULL, NULL},
      .action = action,
      .controller = {.component_id = "TurboTestController", .receiver = cmeta_reflected_data(agent_http_test_server),
                     .actions = &server->action, .action_count = 1},
      .handler = handler, .context = context, .method = CHTTP_METHOD_POST};
  config.http = *http;
  config.components = &server->component;
  config.component_count = 1;
  config.controllers = &server->controller;
  config.controller_count = 1;
  config.workers.reply_bytes = http->max_response_body_bytes + http->max_response_header_bytes;
  config.workers.retained_bytes = 4 * (config.workers.reply_bytes + http->max_request_body_bytes + http->max_header_bytes);
  return chttp_application_init(&server->app, &config);
}

#endif
