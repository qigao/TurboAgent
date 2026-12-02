#ifndef RUNTIME_REMOTE_HTTP_SERVER_H
#define RUNTIME_REMOTE_HTTP_SERVER_H

#include <turbo_agent_runtime_remote_chttp.h>

typedef struct {
  chttp_application app;
  turbo_agent_runtime_remote_chttp_endpoint_t endpoint;
} runtime_remote_http_server;

static int runtime_remote_http_server_init(runtime_remote_http_server *server,
    turbo_agent_runtime_remote_t *remote, const chttp_server_config *http, const char *path) {
  chttp_application_config config = chttp_application_config_default();
  int rc = turbo_agent_runtime_remote_chttp_endpoint_init(&server->endpoint, remote, path);
  if (rc != SALTS_OK) return rc;
  config.http = *http;
  config.workers.workers = 1;
  config.workers.reply_bytes = http->max_response_body_bytes + http->max_response_header_bytes;
  config.workers.retained_bytes = 4 * (config.workers.reply_bytes + http->max_request_body_bytes + http->max_header_bytes);
  config.components = &server->endpoint.component;
  config.component_count = 1;
  config.controllers = &server->endpoint.controller;
  config.controller_count = 1;
  return chttp_application_init(&server->app, &config);
}

#endif
