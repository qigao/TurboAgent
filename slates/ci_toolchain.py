"""Bootstrap the CI runner from the published Slate and vcpkg-cache releases."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import zipfile

root = Path.cwd()
lock = json.loads((root / "slates/toolchain-lock.json").read_text())
cache = root / "build/ci-infrastructure/vcpkg-cache"
stage = root / "build/toolchain"
stage.mkdir(parents=True, exist_ok=True)
triplet = sys.argv[1]
host = os.environ["RUNNER_OS"].lower() + "-" + os.environ["RUNNER_ARCH"].lower()
asset = lock["slate"]["assets"][host]
archive = stage / asset["name"]
subprocess.run(["gh", "release", "download", "v" + lock["slate"]["version"], "-R", "qigao/slates-build",
                "-p", asset["name"], "--dir", stage, "--skip-existing"], check=True)
with archive.open("rb") as stream:
    if hashlib.file_digest(stream, "sha256").hexdigest() != asset["sha256"]:
        raise SystemExit("Slate archive SHA-256 mismatch")
if archive.suffix == ".zip":
    with zipfile.ZipFile(archive) as dist:
        dist.extractall(stage)
else:
    with tarfile.open(archive) as dist:
        dist.extractall(stage, filter="data")
slate_bin = stage / ("slate-" + lock["slate"]["version"] + "-" + host) / "bin"
env = dict(os.environ, VCPKG_CACHE_VERSION=lock["cache"], VCPKG_TARGET_TRIPLET=triplet)
reader = [sys.executable, str(cache / "scripts/restore-native-dependency.py")]

def write(name, obj):
    path = stage / name
    path.write_text(json.dumps(obj), encoding="utf-8")
    return path

descriptor = write("cache.json", {"schema": 1, "source": {"kind": "github-release",
    "repository": "qigao/vcpkg-cache", "version_env": "VCPKG_CACHE_VERSION",
    "asset": "installed-" + triplet + ".tar.xz"}})
receipt = stage / "cache-lock.json"
subprocess.run(reader + ["resolve-release", descriptor, "--output-lock", receipt], env=env, check=True)

def restore(receipt, name, payload, *args):
    dest = stage / name
    subprocess.run(reader + ["locked", receipt, "--destination", dest, "--payload", payload, *args],
                   env=env, check=True)
    return Path(json.loads((dest / "receipt.json").read_text())["root"])

installed = restore(receipt, "vcpkg", "vcpkg_installed")
variables = {"VCPKG_INSTALLED_DIR": installed}
paths = [slate_bin]
if host == "windows-x64":
    contract = json.loads((cache / "compiler-contracts/release-obfuscation.json").read_text())
    compiler = contract["sources"]["llvm-mingw"]
    asset = next(a for a in compiler["assets"] if a["host"] == host)
    url = f"https://github.com/{compiler['repository']}/releases/download/{compiler['release_tag']}/{asset['name']}"
    receipt = write("compiler-lock.json", {"schema": 1, "source": {"kind": "url", "url": url}, "sha256": asset["sha256"]})
    mingw = restore(receipt, "llvm-mingw", Path(asset["name"]).stem, "--executable", "bin/x86_64-w64-mingw32-clang.exe")
    variables["LLVM_MINGW_ROOT"] = mingw
with Path(os.environ["GITHUB_ENV"]).open("a", encoding="utf-8") as out:
    for key, value in variables.items():
        print(f"{key}={value.as_posix()}", file=out)
with Path(os.environ["GITHUB_PATH"]).open("a", encoding="utf-8") as out:
    for path in paths:
        print(path.as_posix(), file=out)
