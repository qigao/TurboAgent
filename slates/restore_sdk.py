"""Restore the published native SDKs and resolve their shared runtime dependencies."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile


HERE = Path(__file__).resolve().parent
PROFILES = ("windows-llvm-mingw-x64", "linux-clang-x64", "macos-clang-arm64", "android-arm64")
# Upstream SDK exports are self-contained. Select the owning release once
# when several exports carry different versions of the same transitive DLL.
OWNERS = {
    "libsalts": "salts-base", "libc++": "salts-base", "libunwind": "salts-base",
    "cnet": "salts-cnet", "libcnet": "salts-cnet",
    "salts_crypto": "salts-cnet", "libsalts_crypto": "salts-cnet",
    "libjinja_cmeta": "salts-utils",
}


def restore(repo, spec, asset, destination):
    prefix = destination / repo
    receipt = prefix / ".release-sha256"
    if receipt.is_file() and receipt.read_text().strip() == asset["sha256"]:
        return
    if prefix.exists():
        raise SystemExit(f"Conflicting SDK at {prefix}. Select a new destination.")
    with tempfile.TemporaryDirectory(dir=destination) as tmp:
        archive = Path(tmp) / asset["file"]
        subprocess.run(["gh", "release", "download", spec["tag"], "-R", "qigao/" + repo,
                        "--pattern", archive.name, "--dir", tmp], check=True)
        with archive.open("rb") as stream:
            if hashlib.file_digest(stream, "sha256").hexdigest() != asset["sha256"]:
                raise SystemExit(f"Checksum mismatch for {archive.name}")
        stage = Path(tmp) / "sdk"
        subprocess.run(["slate", "fs", "unpack", str(archive), str(stage)], check=True)
        (stage / receipt.name).write_text(asset["sha256"] + "\n", encoding="ascii")
        stage.rename(prefix)


def restore_source(repo, spec, destination):
    prefix = destination / "source" / repo
    prefix.parent.mkdir(exist_ok=True)
    def revision(path):
        return subprocess.check_output(["git", "-C", str(path), "rev-parse", "HEAD"], text=True).strip()
    if prefix.exists():
        if revision(prefix) != spec["source"]:
            raise SystemExit(f"Unexpected source revision in {prefix}")
        return
    with tempfile.TemporaryDirectory(dir=prefix.parent) as tmp:
        stage = Path(tmp) / repo
        subprocess.run(["git", "clone", "--quiet", "--depth", "1", "--branch", spec["tag"],
                        f"https://github.com/qigao/{repo}.git", str(stage)], check=True)
        if revision(stage) != spec["source"]:
            raise SystemExit(f"Source tag mismatch for {repo}")
        stage.rename(prefix)


def consumer_packages(destination, specs):
    """Keep upstream usage and ABI checks, give duplicated runtime files one source."""
    for repo in specs:
        for path in (destination / repo / "share/slate").glob("*/pkg.json"):
            pkg = json.loads(path.read_text(encoding="utf-8"))
            out = destination / "share/slate" / pkg["name"] / "pkg.json"
            out.parent.mkdir(parents=True, exist_ok=True)

            def relative(file):
                return Path(os.path.relpath(file, out.parent)).as_posix()

            def canonical(item, key):
                if "/" not in item:
                    return item
                file = (path.parent / item).resolve()
                if key == "includeDirs" and file.name in specs:
                    file = destination / file.name / "include"
                elif key == "libs":
                    # Link the same release that supplies the headers and runtime.
                    for owner in ("salts-base", "cmeta", "salts-cnet"):
                        candidate = destination / owner / "lib" / file.name
                        if candidate.is_file():
                            file = candidate
                            break
                return relative(file)

            for key in ("includeDirs", "libDirs", "libs"):
                usage = pkg["public"]
                items = [canonical(item, key) for item in usage.get(key, [])]
                usage[key] = list(dict.fromkeys(items)) if key != "libs" else items
            if pkg.get("os") == "macos":
                # Slate deduplicates flags. Keep each framework and its operand together.
                flags = iter(usage.get("linkFlags", []))
                usage["linkFlags"] = [
                    "-Wl,-framework," + next(flags) if flag == "-framework" else flag
                    for flag in flags
                ]
            elif pkg.get("os") == "linux":
                # Resolve the explicit graph with LLD. GNU ld reopens transitive
                # libraries from the upstream bundles, including their older DataBind.
                usage.setdefault("linkFlags", []).append("-fuse-ld=lld")
            runtime = []
            for item in pkg.get("runtimeBins", []):
                file = (path.parent / item).resolve()
                # The Android target toolchain stages its matching NDK runtime.
                if pkg.get("os") == "android" and file.name == "libc++_shared.so":
                    continue
                # The graph relinks DataBind against this profile's SaltsBase and PCRE2.
                stem = file.name.split(".")[0]
                if stem == "libdata_bind":
                    continue
                owner = OWNERS.get(stem)
                if owner and owner in specs:
                    owned = destination / owner / file.parent.name / file.name
                    if owned.is_file():
                        file = owned
                runtime.append(relative(file))
            pkg["runtimeBins"] = runtime
            out.write_text(json.dumps(pkg, indent=2) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile", choices=PROFILES)
    parser.add_argument("--destination", type=Path)
    args = parser.parse_args()
    dest = (args.destination or HERE.parent / "build" / "sdks" / args.profile).resolve()
    dest.mkdir(parents=True, exist_ok=True)
    specs = json.loads((HERE / "sdk-lock.json").read_text())
    for repo, spec in specs.items():
        if "source" in spec:
            restore_source(repo, spec, dest)
        asset = spec["assets"].get(args.profile)
        if asset:
            restore(repo, spec, asset, dest)
    consumer_packages(dest, specs)
    print(f"TURBOAGENT_SDK_DIR={dest.as_posix()}")


if __name__ == "__main__":
    main()
