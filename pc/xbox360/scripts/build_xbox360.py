#!/usr/bin/env python3
"""Build default.xex for the Xbox 360, and lay out the folder for the console.

  python3 pc/xbox360/scripts/build_xbox360.py                       no ROMs: one .xex for the three games, interpreted (slow)
  python3 pc/xbox360/scripts/build_xbox360.py --roms DIR --game usa   recompiled from DIR/crusnusa.zip (or world, offroad)

Run setup_xsdk.py once first. --roms also needs g++-powerpc-linux-gnu and qemu-user-static: the recompiler runs as a
PowerPC program (tools/recomp_game.cpp).

A .xex built with --roms holds the game's code. Do not publish it or its package; the one without ROMs holds none.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile

HERE = Path(__file__).resolve().parents[1]  # pc/xbox360
REPO = HERE.parents[1]
sys.path.insert(0, str(HERE / "scripts"))
import setup_xsdk  # noqa: E402

GAMES = {
    "usa": ("4.5", "crusnusa.zip", "Cruis'n USA", "CruisnUSA", "0x4D560001"),
    "world": ("world-2.5", "crusnwld.zip", "Cruis'n World", "CruisnWorld", "0x4D560002"),
    "offroad": ("offroad-1.63", "offroadc.zip", "Off Road Challenge", "OffRoadChallenge", "0x4D560003"),
}
README = """{name} for the Xbox 360, version {version}

{kind}

Copy this folder to a USB drive or the hard disk, put your own MAME ROM set into roms/ ({zips}) and
start default.xex from your dashboard (Aurora, XeXMenu, ...). Needs a console that runs unsigned code.

  left stick            steer                 right / left trigger  gas / brake
  D-pad left / right    steer; on selection screens one entry a press
  RB / LB               shift up / down       X Y B  views          A  radio
  Start                 start                 Back   coin
  Back + Start          menu                  Back + Y  test switch   Back + X  service credit

Saves are in save/, the log is default.log. SPEED INFO in the menu shows how fast the game runs.
"""


def run(command, **kwargs):
    print("+ " + " ".join(map(str, command)), flush=True)
    subprocess.run(list(map(str, command)), check=True, **kwargs)


def recompile(game, roms, build, jobs):
    if game:
        version, zip_name = GAMES[game][:2]
        rom = roms / zip_name
        if not rom.is_file():
            raise RuntimeError(f"no {rom}")
    tool = "recomp_game" if game else "synth_gen"
    host = build / "recompiler"
    run(["cmake", "-S", HERE, "-B", host, "-G", "Ninja", f"-DCMAKE_TOOLCHAIN_FILE={HERE / 'cmake/ppc-linux-qemu.cmake'}"])
    run(["cmake", "--build", host, "--target", tool, "--parallel", jobs])
    out = build / f"code-{game or 'synthetic'}"
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    run(["qemu-ppc-static", host / tool, *([rom, version, out / "p", "24"] if game else [out / "p"])])
    return out


def package(xex, xsdk, build, game, version):
    if game:
        _, zips, name, folder, _ = GAMES[game]
        kind = "The game's program recompiled from your ROM set. This build holds the game's code: keep it to yourself."
        archive = f"midv-{game}-{version}-xbox360.zip"
    else:
        zips = ", ".join(g[1] for g in GAMES.values())
        name, folder, archive = "MidV Recomp", "MidVRecomp", f"midv-interpreted-{version}-xbox360.zip"
        kind = "Built without ROMs: the games are interpreted, far slower than a build recompiled from your ROM sets.\nIt is for trying the picture, sound and controls."
    out = build / "package"
    stage = out / folder
    shutil.rmtree(stage, ignore_errors=True)
    for d in ("licenses", "roms", "save"):
        (stage / d).mkdir(parents=True)
    shutil.copy2(xex, stage / "default.xex")
    shutil.copy2(REPO / "LICENSE", stage / "licenses/midv-recomp-LICENSE.txt")
    shutil.copy2(REPO / "pc/docs/release/LICENSES.txt", stage / "licenses/LICENSES.txt")
    shutil.copy2(xsdk / "LICENSE", stage / "licenses/xsdk-LICENSE.txt")
    shutil.copy2(xsdk / "THIRD_PARTY_NOTICES.md", stage / "licenses/xsdk-THIRD_PARTY_NOTICES.md")
    (stage / "README.txt").write_text(README.format(name=name, version=version, kind=kind, zips=zips), newline="\r\n")
    (stage / "roms/PUT_YOUR_ROM_SET_HERE.txt").write_text(f"{zips}\n", newline="\r\n")
    (stage / "save/.keep").write_text("")
    with zipfile.ZipFile(out / archive, "w", zipfile.ZIP_DEFLATED) as z:
        for path in sorted(stage.rglob("*")):
            if path.is_file():
                z.write(path, path.relative_to(out))
    return out / archive


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--game", choices=GAMES)
    ap.add_argument("--roms", type=Path, help="folder with your ROM sets")
    ap.add_argument("--synthetic", action="store_true", help="a check without ROMs: links the tests' made-up program, recompiled")
    ap.add_argument("--build-dir", type=Path, default=HERE / "build")
    ap.add_argument("--xsdk", type=Path, default=HERE / "extern/xsdk")
    ap.add_argument("--toolchain", type=Path, default=setup_xsdk.default_toolchain())
    ap.add_argument("--version", default="0.0.0.0", help="four numbers")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    args = ap.parse_args()
    if bool(args.game) != bool(args.roms):
        ap.error("--game and --roms go together")
    parts = args.version.split(".")
    if len(parts) != 4 or not all(p.isdigit() for p in parts):
        ap.error("--version takes four numbers")
    xsdk, toolchain, build = args.xsdk.resolve(), args.toolchain.expanduser().resolve(), args.build_dir.resolve()
    for need in (xsdk / "build/libxsdk.a", setup_xsdk.compiler(toolchain)):
        if not need.is_file():
            ap.error(f"missing {need}: run python3 pc/xbox360/scripts/setup_xsdk.py")
    options = []
    if args.game:
        version, _, name, _, title_id = GAMES[args.game]
        code = recompile(args.game, args.roms.resolve(), build, args.jobs)
        options = [f"-DMIDV_RECOMP_DIR={code}", f"-DMIDV_VERSION={version}", f"-DMIDV_TITLE={name}", f"-DMIDV_TITLE_ID={title_id}"]
    if args.synthetic:
        options = [f"-DMIDV_RECOMP_DIR={recompile(None, None, build, args.jobs)}", "-DMIDV_VERSION=synthetic"]
    env = dict(os.environ, PATH=str(toolchain / "bin") + os.pathsep + os.environ.get("PATH", ""))
    out = build / f"console-{args.game or ('synthetic' if args.synthetic else 'interpreted')}"
    run(["cmake", "-S", HERE / "console", "-B", out, "-G", "Ninja", f"-DCMAKE_TOOLCHAIN_FILE={xsdk / 'cmake/xsdk.cmake'}",
         f"-DXSDK_TOOLCHAIN={toolchain}", f"-DMIDV_X360_VERSION={args.version}", *options], env=env)
    run(["cmake", "--build", out, "--parallel", args.jobs], env=env)
    print(f"{out / 'default.xex'}: {(out / 'default.xex').stat().st_size // 1024} KB")
    if args.synthetic:
        return
    print(f"package: {package(out / 'default.xex', xsdk, build, args.game, args.version)}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.CalledProcessError, RuntimeError) as error:
        sys.exit(f"build_xbox360: {error}")
