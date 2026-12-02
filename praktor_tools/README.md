# PraktorTools

Build the `praktor` preset to expose a host-reviewed YAML workflow as a RuntimeTools entry. Initialize the pack and workflow configuration, set the tool name, description, YAML bytes and optional task, then register it with `turbo_praktor_tool_pack_add_workflow`. Registration copies the bytes and validates the document. The caller supplies an empty JSON object when executing the entry.

Praktor 0.5.0 uses ABI 3.0. Named tasks execute their dependency closure. External includes, services and environment variables are evaluated in the host environment. Only register documents and referenced files under host control. Entries require runtime_tools, network, shell, patch and outside_workspace and execute exclusively. The adapter forwards cancellation and deadlines and checks the result byte limit before exposing JSON. Destroy the pack after all callers finish with the borrowed registry.

ABI 2.6 WorkflowPlan, HostTool approval projections and execution observers were removed upstream. Consumers using those contracts must stay on the corresponding older release or migrate to reviewed ABI 3 workflows. [Public API](include/turbo_praktor_tool_pack.h) · [Executable example and tests](tests/test_turbo_praktor_tool_pack.c)
