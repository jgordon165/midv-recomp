#!/usr/bin/env python3
"""Fetch and build xsdk for the Xbox 360 build: pinned, inside the project.

  python3 pc/xbox360/scripts/setup_xsdk.py [--toolchain DIR] [--no-toolchain] [--jobs N]

xsdk (github.com/xenosworks/xsdk, MIT) is cloned at the commit pinned below into pc/xbox360/extern/xsdk/, which is
git-ignored, and built there: libxsdk.a, the SDK the title links, and build/host/libxsc.so, xost's shader
compiler for the PC. The pin is the Daytona USA port's (jgordon165/daytona-arcade-recomp), so the two share a
toolchain.

Its cross toolchain (GCC 15, binutils and newlib for powerpc-xsdk-elf) is xsdk's own tools/toolchain/build.sh, run
once into --toolchain (default $XSDK_TOOLCHAIN, else ~/xsdk-gcc, where xsdk's CMake toolchain file looks). It
downloads GNU's sources and takes about an hour on four cores; once the compiler is there it is not built again.
--no-toolchain only checks for it.

Linux only (Debian or Ubuntu, or WSL): what the toolchain needs is in pc/xbox360/README.md. Shaders also
need glslang on PATH (Debian/Ubuntu: glslang-tools).
"""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]  # pc/xbox360
EXTERN = ROOT / "extern"

# Changing it changes CI's toolchain cache key (.github/workflows/xbox360.yml).
XSDK = ("https://github.com/xenosworks/xsdk.git", "9e6de98f6b5d737bce0fecd2864edae94bdd2637")
TARGET = "powerpc-xsdk-elf"
# Where else the toolchain's sources are, tried before GNU's own servers, which are down now and then (a build failed on
# ftp.gnu.org, 24 December 2026). Whatever a server sends must have the SHA-256 xsdk's build.sh names.
MIRRORS = {
    "https://ftp.gnu.org/gnu/": ["https://mirrors.kernel.org/gnu/", "https://ftpmirror.gnu.org/gnu/"],
    "https://sourceware.org/pub/": ["https://mirrors.kernel.org/sourceware/"],
}


def default_toolchain():
    return Path(os.environ.get("XSDK_TOOLCHAIN") or Path.home() / "xsdk-gcc")


def compiler(prefix):
    return Path(prefix) / "bin" / f"{TARGET}-gcc"


def say(message):
    print(f"\n== {message}", flush=True)


def run(command, check=True, **kwargs):
    print("+ " + " ".join(map(str, command)), flush=True)
    return subprocess.run(list(map(str, command)), check=check, **kwargs)


def fetch(url, commit, dest):
    """A shallow checkout of one commit, reused when it is already there."""
    if not (dest / ".git").is_dir():
        run(["git", "clone", "--no-checkout", url, dest])
    # Always checked out: after a --no-checkout clone HEAD may already be the commit with no files on disk.
    run(["git", "-C", dest, "fetch", "--depth", "1", "origin", commit], check=False)
    run(["git", "-C", dest, "checkout", "--force", "--detach", commit])


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def download_sources(build_sh, folder):
    """The archives build.sh lists, put where it looks for them, so that it downloads none itself."""
    sources = re.findall(r'"(\S+) (https://\S+) ([0-9a-f]{64})"', expand(build_sh.read_text()))
    if len(sources) != 3:
        raise RuntimeError(f"{build_sh}: expected three sources, found {len(sources)}")
    folder.mkdir(parents=True, exist_ok=True)
    for name, url, want in sources:
        target = folder / name
        if target.is_file() and sha256(target) == want:
            continue
        urls = [m + url[len(base):] for base, mirrors in MIRRORS.items() if url.startswith(base) for m in mirrors] + [url]
        for u in urls * 2:
            part = folder / (name + ".part")
            got = run(["curl", "-sSfL", "--connect-timeout", "20", "--speed-limit", "20000", "--speed-time", "60", "-o", part, u], check=False)
            if got.returncode == 0 and sha256(part) == want:
                part.replace(target)
                break
            print(f"setup_xsdk: {u}: " + ("the wrong file" if got.returncode == 0 else "no download") + ", trying the next", flush=True)
            part.unlink(missing_ok=True)
        else:
            raise RuntimeError(f"{name} could not be downloaded from any of: {', '.join(urls)}")


def expand(script):
    """build.sh's own variables ($GCC and the like) put into its text."""
    for name, value in re.findall(r"^([A-Z]+)=([\w.-]+)$", script, re.M):
        script = script.replace("$" + name, value)
    return script


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--toolchain", type=Path, default=default_toolchain(),
                    help="where the powerpc-xsdk-elf toolchain is, or goes (default $XSDK_TOOLCHAIN or ~/xsdk-gcc)")
    ap.add_argument("--no-toolchain", action="store_true", help="never build the toolchain; fail if it is missing")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    args = ap.parse_args(argv)
    if os.name == "nt":
        sys.exit("setup_xsdk: xsdk builds on Linux (or WSL): run this there")
    prefix = args.toolchain.expanduser().resolve()

    EXTERN.mkdir(exist_ok=True)
    say(f"Fetching xsdk {XSDK[1][:10]} (the Xbox 360 SDK)")
    xsdk = EXTERN / "xsdk"
    fetch(*XSDK, xsdk)

    if not compiler(prefix).is_file():
        if args.no_toolchain:
            sys.exit(f"setup_xsdk: no {compiler(prefix)}; run without --no-toolchain to build it")
        say(f"Building the {TARGET} toolchain into {prefix} (once; about an hour)")
        work = Path(os.environ.get("WORK") or Path.home() / "xsdk-gcc-work")
        download_sources(xsdk / "tools/toolchain/build.sh", work / "src")
        env = dict(os.environ, PREFIX=str(prefix), JOBS=str(args.jobs), WORK=str(work))
        run(["bash", xsdk / "tools/toolchain/build.sh"], env=env)
    if not compiler(prefix).is_file():
        sys.exit(f"setup_xsdk: the toolchain build left no {compiler(prefix)}")

    say("Building libxsdk.a and xost's shader compiler for the PC")
    run(["make", "-C", xsdk, f"-j{args.jobs}", f"TOOLCHAIN={prefix}/bin/{TARGET}-",
         "build/libxsdk.a", "build/host/libxsc.so"])

    if not shutil.which("glslang"):
        print("setup_xsdk: warning: no glslang on PATH; the shaders need it (Debian/Ubuntu: apt install glslang-tools)")
    print(f"\nxsdk is ready: {xsdk}\ntoolchain: {prefix}\nNext: python3 pc/xbox360/scripts/build_xbox360.py")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, subprocess.CalledProcessError, RuntimeError) as error:
        print(f"setup_xsdk: {error}", file=sys.stderr)
        sys.exit(1)
