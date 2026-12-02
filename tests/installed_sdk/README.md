# Installed SDK consumers

Run `python slates/verify_install.py build/sdk/local` from the repository root after installing the runtime and development components. The verifier relocates the SDK into a path containing spaces, checks every selected package path, builds the public API, Provider, Harness, remote RPC, Job and C++17 consumers, and executes them with Slate. An SDK that includes PraktorTools also runs the workflow registration and execution consumer. Pass `--android` to cross-link these consumers for Android arm64. [Build and installation](../../BUILD.md)
