#ifndef TURBO_AGENT_RUNTIME_REMOTE_CHTTP_H
#define TURBO_AGENT_RUNTIME_REMOTE_CHTTP_H

#include <turbo_agent_api.h>

#include <chttp_app/application.h>

#include "turbo_agent_runtime_remote.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Storage for one application controller. Keep its address, the dispatcher,
 * and the route string valid until the owning CHttp application closes. */
typedef struct turbo_agent_runtime_remote_chttp_endpoint {
  turbo_agent_runtime_remote_t *dispatcher;
  int method;
  salts_configurator_provider_binding provider;
  salts_configurator_deployment component;
  chttp_action action;
  chttp_controller controller;
} turbo_agent_runtime_remote_chttp_endpoint_t;

/** Prepare a controller and its component for a caller-owned application.
 * Append endpoint->component and endpoint->controller to the corresponding
 * configuration arrays before chttp_application_init. An empty or NULL path
 * selects /v1/runtime/jsonrpc. Returns SALTS_OK or SALTS_EINVAL. */
TURBO_AGENT_API int turbo_agent_runtime_remote_chttp_endpoint_init(
    turbo_agent_runtime_remote_chttp_endpoint_t *endpoint,
    turbo_agent_runtime_remote_t *remote, const char *path);

#ifdef __cplusplus
}
#endif

#endif
