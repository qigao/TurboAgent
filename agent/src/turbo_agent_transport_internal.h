#ifndef TURBO_AGENT_TRANSPORT_INTERNAL_H
#define TURBO_AGENT_TRANSPORT_INTERNAL_H

#include <turbo_agent_api.h>

#include <stddef.h>

#include "turbo_agent_core_internal.h"

#include <http_client/http.h>

#ifdef __cplusplus
extern "C" {
#endif

TURBO_AGENT_API int turbo_agent_http_transport(const char *request_json, char **out_response_json,
                                         void *user_data);
/* Single-attempt default HTTP adapter. The caller owns response.body on return,
 * including failure detail. Numeric metadata comes from CHttp, not parsing text. */
TURBO_AGENT_API int turbo_agent_http_transport_metadata(const char *request_json,
    turbo_agent_transport_response_t *response, void *user_data);
TURBO_AGENT_API int turbo_agent_build_http_headers_openai(const turbo_agent_t *agent,
                                                     chttp_header *headers,
                                                     size_t capacity,
                                                     size_t *out_count);
TURBO_AGENT_API int turbo_agent_build_http_headers_anthropic(const turbo_agent_t *agent,
                                                       chttp_header *headers,
                                                       size_t capacity,
                                                       size_t *out_count);

#ifdef __cplusplus
}
#endif

#endif
