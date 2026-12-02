#ifndef TURBO_AGENT_API_H
#define TURBO_AGENT_API_H

#include <core/error_codes.h>

/* A module marks only its own definitions for export. Consumers can link
 * the same declarations against the platform import library. */
#ifdef __cplusplus
# define TURBO_EXTERN_C extern "C"
#else
# define TURBO_EXTERN_C extern
#endif
#ifdef _WIN32
# define TURBO_EXPORT TURBO_EXTERN_C __declspec(dllexport)
#else
# define TURBO_EXPORT TURBO_EXTERN_C __attribute__((visibility("default")))
#endif

#ifndef TURBO_AGENT_API
# define TURBO_AGENT_API TURBO_EXTERN_C
#endif
#ifndef TURBO_AGENT_COMPILER_API
# define TURBO_AGENT_COMPILER_API TURBO_EXTERN_C
#endif
#ifndef TURBO_CODEX_BRIDGE_API
# define TURBO_CODEX_BRIDGE_API TURBO_EXTERN_C
#endif
#ifndef TURBO_CODING_TOOLS_API
# define TURBO_CODING_TOOLS_API TURBO_EXTERN_C
#endif
#ifndef TURBO_HARNESS_API
# define TURBO_HARNESS_API TURBO_EXTERN_C
#endif
#ifndef TURBO_LLM_SANDBOX_API
# define TURBO_LLM_SANDBOX_API TURBO_EXTERN_C
#endif
#ifndef TURBO_MCP_TOOLS_API
# define TURBO_MCP_TOOLS_API TURBO_EXTERN_C
#endif
#ifndef TURBO_PRAKTOR_TOOLS_API
# define TURBO_PRAKTOR_TOOLS_API TURBO_EXTERN_C
#endif
#ifndef TURBO_PROVIDER_API
# define TURBO_PROVIDER_API TURBO_EXTERN_C
#endif
#ifndef TURBO_RUNTIME_API
# define TURBO_RUNTIME_API TURBO_EXTERN_C
#endif
#ifndef TURBO_RUNTIME_CORE_API
# define TURBO_RUNTIME_CORE_API TURBO_EXTERN_C
#endif
#ifndef TURBO_RUNTIME_DATA_API
# define TURBO_RUNTIME_DATA_API TURBO_EXTERN_C
#endif
#ifndef TURBO_RUNTIME_TOOLS_API
# define TURBO_RUNTIME_TOOLS_API TURBO_EXTERN_C
#endif

#ifndef CXX_C_API
# define CXX_C_API TURBO_EXTERN_C
#endif

#endif
