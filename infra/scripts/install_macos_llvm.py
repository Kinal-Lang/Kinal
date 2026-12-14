"""Install the Intel Homebrew LLVM tools used for Kinal's macOS x64 builds."""
from __future__ import annotations

import hashlib
import http.client
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import tempfile
import time
import urllib.parse
import urllib.request


# The Intel bottles used to build Kinal 1.0 are no longer selected by the
# current llvm@21 formula. These hashes come from Homebrew/homebrew-core:
# Formula/l/llvm@21.rb at 7d5f6ce0674bcb423a21aa29cbf909c1341714a3
# Formula/l/lld@21.rb  at 08e2793fbe290abd316eedd3d9d7edd898a3b86c
BOTTLES = (
    ("llvm", "21.1.8", "e58f968196af2f0db01f546cae78792d0b0cf885641c380ec3efa10817f52d13"),
    ("lld", "21.1.8_1", "925d4df8fea1bf6e676095415ce8165ac5e539cd8bb1f3b143f3b480780c76b6"),
)


def fetch(directory: Path, name: str, version: str, digest: str) -> Path:
    repository = f"homebrew/core/{name}/21"
    query = urllib.parse.urlencode({"scope": f"repository:{repository}:pull", "service": "ghcr.io"})
    path = directory / f"{name}@21--{version}.sonoma.bottle.tar.gz"
    print(f"Fetching {path.name}", flush=True)
    for attempt in range(3):
        try:
            with urllib.request.urlopen("https://ghcr.io/token?" + query, timeout=60) as response:
                token = json.load(response)["token"]
            request = urllib.request.Request(f"https://ghcr.io/v2/{repository}/blobs/sha256:{digest}")
            request.add_unredirected_header("Authorization", "Bearer " + token)
            actual = hashlib.sha256()
            with urllib.request.urlopen(request, timeout=120) as response, path.open("wb") as dst:
                while chunk := response.read(1024 * 1024):
                    actual.update(chunk)
                    dst.write(chunk)
            if actual.hexdigest() != digest:
                raise SystemExit(f"Homebrew bottle checksum mismatch: {path.name}")
            return path
        except (OSError, http.client.HTTPException):
            if attempt == 2:
                raise
            time.sleep(2 ** attempt)
    raise AssertionError("unreachable")


def main() -> None:
    if platform.system() != "Darwin" or platform.machine() != "x86_64":
        raise SystemExit("Use this installer on an Intel Mac")
    if not shutil.which("brew"):
        raise SystemExit("Install Homebrew first")
    env = dict(os.environ, HOMEBREW_NO_AUTO_UPDATE="1", HOMEBREW_NO_INSTALL_CLEANUP="1")
    prefix = Path(subprocess.check_output(["brew", "--prefix"], text=True).strip())
    if not (prefix / "opt/zstd/lib/libzstd.1.dylib").is_file():
        subprocess.run(["brew", "install", "zstd"], check=True, env=env)
    with tempfile.TemporaryDirectory() as work:
        for name, version, digest in BOTTLES:
            tool = "clang" if name == "llvm" else "ld.lld"
            binary = prefix / f"opt/{name}@21/bin/{tool}"
            if not binary.is_file():
                bottle = fetch(Path(work), name, version, digest)
                # zstd is installed first, and lld uses this exact LLVM keg.
                # Resolving lld's dependencies again upgrades LLVM from source.
                subprocess.run(["brew", "install", "--ignore-dependencies", str(bottle)],
                               check=True, env=env)
            output = subprocess.check_output([binary, "--version"], text=True)
            if "21.1." not in output.splitlines()[0]:
                raise SystemExit(f"Expected LLVM 21 at {binary}, got {output}")
            print(output.splitlines()[0])


if __name__ == "__main__":
    main()
