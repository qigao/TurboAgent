"""Build C11/C++17 consumers against a relocated SDK and run native executables."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prefix", type=Path)
    profile = parser.add_mutually_exclusive_group()
    profile.add_argument("--speech", choices=("speech_input", "speech_output"))
    profile.add_argument("--android", action="store_true", help="cross-link consumers for Android arm64")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="TurboAgent SDK ") as tmp:
        workspace = Path(tmp).resolve()
        sdk = workspace / "relocated"
        shutil.copytree(args.prefix, sdk, symlinks=True)
        project = workspace / "consumer"
        project.mkdir()
        # The standalone project needs the producer's selected compiler, while
        # all library and header paths must come from the relocated package.
        local_env = ROOT / ".env"
        if local_env.is_file():
            paths = [line for line in local_env.read_text(encoding="utf-8-sig").splitlines()
                     if line.partition("=")[0].strip() in {"LLVM_MINGW_ROOT", "ANDROID_NDK_HOME"}]
            (project / ".env").write_text("\n".join(paths) + "\n", encoding="utf-8")
        tools = json.loads((ROOT / "slates/platforms.json").read_text())
        # The imported SDK already provides the C++ shared runtime it was built with.
        for compiler in tools["toolchains"].values():
            compiler.pop("runtimeBins", None)
        for platform in tools["platforms"].values():
            for compiler in platform["toolchains"]:
                compiler.pop("vcpkgTriplet", None)
                compiler.pop("vcpkgRoot", None)
        if args.speech:
            module = "turbo_agent_" + args.speech
            src = ROOT / args.speech / "tests"
            shutil.copytree(src, project, dirs_exist_ok=True)
            tests = json.loads((project / "module.json").read_text())
            for test in tests["targets"].values():
                test.get("when", {}).pop("config", None)
            (project / "module.json").write_text(json.dumps(tests))
            config = {**tools, "env": ["LLVM_MINGW_ROOT", "ANDROID_NDK_HOME"], "defaultPreset": "consumer",
                      "presets": {"consumer": {"config": "release", "tests": True, "cStd": "c11", "cxxStd": "c++17"}},
                      "libraries": [(sdk / "share/slate" / module / "pkg.json").as_posix()], "modules": ["."]}
            (project / "slate.json").write_text(json.dumps(config))
            subprocess.run(["slate", "test"], cwd=project, check=True)
            return
        native = ("turbo_agent", "turbo_agent_harness", "agent_compiler", "turbo_runtime",
                  "turbo_provider", "runtime_tools", "runtime_data", "runtime_core")
        has_praktor = (sdk / "share/slate/praktor_tools/pkg.json").is_file()
        if has_praktor:
            native += ("praktor_tools",)
        manifests = [sdk / "share/slate" / module / "pkg.json" for module in native]
        for path in manifests:
            pkg = json.loads(path.read_text())
            for item in [*pkg["public"]["includeDirs"], *pkg["public"]["libs"], *pkg["runtimeBins"]]:
                if "/" in item:
                    artifact = (path.parent / item).resolve()
                    if not artifact.is_relative_to(sdk) or not artifact.exists():
                        raise ValueError(f"{pkg['name']}: {item} resolved to {artifact} in SDK {sdk}, exists={artifact.exists()}")
        config = {**tools, "env": ["LLVM_MINGW_ROOT", "ANDROID_NDK_HOME"], "defaultPreset": "consumer",
                  "presets": {"consumer": {"tests": True, "config": "release", "cStd": "c11", "cxxStd": "c++17"}},
                  "libraries": [m.as_posix() for m in manifests], "modules": ["."]}
        if args.android:
            config["presets"]["consumer"]["targetPlatform"] = "android-arm64"
        (project / "slate.json").write_text(json.dumps(config))
        files = ["harness/tests/test_turbo_agent_public_api.c", "harness/tests/test_turbo_agent_harness.c",
                 "agent/tests/test_turbo_agent_runtime_remote_api.c", "tests/installed_sdk/consumer.cpp",
                 "tests/installed_sdk/provider.c", "harness/tests/test_turbo_agent_job.c",
                 "harness/tests/test_turbo_agent_harness_compiled.c", "harness/tests/test_turbo_agent_job_file_verifier.c",
                 "harness/tests/test_turbo_agent_job_execution.c"]
        if has_praktor:
            files.append("praktor_tools/tests/test_turbo_praktor_tool_pack.c")
        shutil.copy2(ROOT / "agent/tests/turbo_agent_test_support.h", project)
        shutil.copytree(ROOT / "agent/tests/fixtures", project / "fixtures")
        targets = {}
        test_libs = [sdk / "salts-base/lib/libtinytest.a", sdk / "salts-base/lib/libjson_parser.a",
                     sdk / "cmeta/lib/libcmeta_cmeta.a"]
        base = sdk / "salts-base/lib"
        core_name = "libsalts.so"
        if not args.android:
            if os.name == "nt":
                core_name = "libsalts.dll.a"
            elif sys.platform == "darwin":
                core_name = "libsalts.dylib"
        test_libs.append(base / core_name)
        for file in files:
            src = ROOT / file
            shutil.copy2(src, project / src.name)
            targets[src.stem] = {"kind": "executable", "sources": {"files": [src.name]}, "test": {"timeout": 60},
                "private": {"deps": list(native), "libs": [p.as_posix() for p in test_libs]}}
        # Provider exposes JSON event/data, independent of the durable runtime.
        targets["provider"]["private"] = {"deps": ["turbo_provider"], "libs": [test_libs[1].as_posix(), test_libs[-1].as_posix()]}
        (project / "module.json").write_text(json.dumps({"targets": targets}))
        command = "build" if args.android else "test"
        subprocess.run(["slate", command, "--preset", "consumer"], cwd=project, check=True)


if __name__ == "__main__":
    main()
