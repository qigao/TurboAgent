# PraktorTools design

## Execution boundary

TurboAgent owns tool identity, admission, cancellation and journaling. Praktor 0.5 owns YAML evaluation, task dependency ordering and process execution. ABI 3 accepts a YAML byte span and an optional task name. The pack registers one tool per host-reviewed document, with an empty JSON object as its argument schema. The host can authorize each tool independently.

Registration checks the document with `praktor_check`, copies its bytes and task name, then publishes the binding in the RuntimeTools registry. The registry owns the binding after successful insertion. Failed registration releases the temporary binding. Complete registration before sharing the registry, then finish all executions before destroying its pack.

## Authority and results

Included files, services and environment variables are resolved when Praktor executes. The host must control these dependencies. ABI 3 supplies no frozen effect manifest, so the tool declares all five capabilities required by the adapter and uses exclusive, non-idempotent execution. A generic tool accepting a model-selected path or task would let a single admission authorize unrelated workflows.

The adapter checks cancellation before dispatch and provides the cancellation callback and remaining deadline to Praktor. Pack limits bound the number of registered workflows, the copied YAML size and the JSON result accepted for delivery. Praktor retains ownership of its result until the adapter parses it or returns an error, then the adapter calls `praktor_release_result`. The caller owns a successful RuntimeTools JSON result.

## Migration

Initialize both config structures with the current header. Replace the old path or WorkflowPlan registration with reviewed YAML bytes and an optional fixed task. A host relying on ABI 2.6 digest binding, HostTool projections or observed execution must retain the earlier TurboAgent and Praktor release pair until it can provide the corresponding guarantees itself. The AgentCompiler legacy serializer continues to target that older workflow format.

Use the `praktor` Slate preset to build the tool pack. [Public contract](include/turbo_praktor_tool_pack.h) · [Registration and execution tests](tests/test_turbo_praktor_tool_pack.c)
