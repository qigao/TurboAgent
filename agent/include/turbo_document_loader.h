#ifndef TURBO_DOCUMENT_LOADER_H
#define TURBO_DOCUMENT_LOADER_H

#include <turbo_agent_api.h>

#include <json_parser.h>

#ifdef __cplusplus
extern "C" {
#endif

TURBO_AGENT_API int turbo_document_loader_load_text_file(
    const char *path, const char *kind, json_value_t **out_document_json);

#ifdef __cplusplus
}
#endif

#endif /* TURBO_DOCUMENT_LOADER_H */
