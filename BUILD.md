# Build TurboAgent with Slate

Use Slate 0.1.21, Ninja, Python 3.11 or later, Git and the GitHub CLI. Native test builds also use a host Clang with the wasm32 backend and wasm-ld on PATH to compile guest fixtures. Windows x64 uses LLVM-MinGW and the `qigao-x64-windows-llvm-mingw` vcpkg-cache triplet. The Linux x64, macOS arm64 and Android arm64 profiles use Clang. Android builds use NDK API 26 on Linux x64 or Windows x64 hosts. Select the matching native dependency tree before generating a graph.

## Restore dependencies

```sh
slate exec restore-sdk -- windows-llvm-mingw-x64
```

Other release profiles are `linux-clang-x64`, `macos-clang-arm64` and `android-arm64`. The restore command verifies archive SHA-256 digests and source revisions against [the SDK lock](slates/sdk-lock.json). `gh release download` uses the current GitHub CLI credentials. For Android, restore both the Android profile and the native profile for the build host.

Copy [.env.example](.env.example) to `.env` and replace the sample paths. Slate accepts these settings in the process environment as well.

| Variable | Value |
| --- | --- |
| `TURBOAGENT_SDK_DIR` | Absolute path to the restored target profile under `build/sdks` |
| `TURBOAGENT_HOST_SDK_DIR` | Restored native SDK for the host IDL generator |
| `VCPKG_INSTALLED_DIR` | Directory containing the target triplet in the installed vcpkg-cache 0.1.9 payload |
| `LLVM_MINGW_ROOT` | Windows LLVM-MinGW toolchain prefix |
| `ANDROID_NDK_HOME` | Android NDK prefix for cross builds |

## Build, test and install

```sh
slate build --preset tests --build-dir build/native
slate test --preset tests --build-dir build/native
slate install --preset release --build-dir build/release --components runtime,dev --prefix build/sdk/local
python slates/verify_install.py build/sdk/local
```

The verification script relocates the SDK, builds and runs four C11/C++17 consumers against its package metadata. SDKs that include PraktorTools run an additional consumer. For installed Android SDKs, pass `--android` to cross-link the same consumers. The SDK metadata supplies the matching C++ shared runtime. Use `--filter` to select a test by name. The `live` integration suite also needs the existing explicit provider opt-in. `slate exec --list` lists project host tools.

| Preset | Output |
| --- | --- |
| `release` | Core libraries, tool packs and CLI |
| `tests`, `debug` | Native tests, process recovery fixtures and examples |
| `examples` | Example programs |
| `praktor` | Praktor ABI 3 tool pack, core libraries and tests |
| `speech`, `capture` | Speech input/output contracts and optional native capture adapter |
| `android`, `android-sdk` | Android core libraries or SDK including PraktorTools |

Release tags publish one native SDK archive per platform. Extract the archive with `slate fs unpack` and select the directory named for your platform. Import the required `share/slate/<module>/pkg.json` files through the consumer project’s `libraries` list.

## SDK migration

The 2.0.0 Windows SDK uses LLVM-MinGW, including the import libraries, CRT and compiler runtime. Rebuild consumers using the same toolchain. For rollback, pair TurboAgent 1.2.0 with its MSVC SDK and dependency set.

The released DataBind and Praktor binaries reference regex entry points removed from the SaltsBase shared library in 0.1.14. Slate rebuilds these two libraries from the source commits corresponding to their release tags. Their legacy regex call sites use a private adapter for the 8-bit PCRE2 library in the vcpkg-cache payload. Patterns and subjects are byte strings. Each match has independent scratch space and limits for depth, steps and heap. PCRE2 defines the supported expression syntax. The Salts parser libraries retain their own internal parser implementation.

CHttp 0.2 applications register the runtime RPC endpoint and its component in the application configuration before init. Keep the dispatcher, endpoint and route string alive until application close. The public header and the loopback example show the controller and cleanup sequence. [RPC endpoint](agent/include/turbo_agent_runtime_remote_chttp.h) 路 [HTTP example](agent/examples/runtime_remote_http_server.h)

PraktorTools accepts trusted inline YAML and an optional fixed task name. ABI 3 resolves includes and services at execution time. The registry enforces conservative capability declarations for each workflow. The compiler retains its ABI 2.6 YAML serializer for existing external consumers. New PraktorTools registrations require ABI 3 workflows. [PraktorTools](praktor_tools/README.md)
