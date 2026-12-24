# Xbox 360 port

The V-Unit games (Cruis'n USA, Cruis'n World, Off Road Challenge) for a homebrew-enabled Xbox 360. The pipeline follows
[cruisin-usa](https://github.com/jgordon165/cruisin-usa) (`docs/xbox360.md`) and
[daytona-arcade-recomp](https://github.com/jgordon165/daytona-arcade-recomp) (`platform/xbox360`).

**State: the console program builds; it has not run on a console yet, and no ROM set has gone through the pipeline yet.**

1. **The shared machine on a big-endian host**: done.
2. **The console program**: recompiled code linked into `default.xex` (the PC loads it as a DLL); the picture drawn by the
   CPU as MAME draws it, scaled by the GPU; sound, controls, saves, a menu. Next: speed, and the polygons on the GPU.
3. **Build and release workflows**: written.

## How a game gets into the `.xex`

`tools/recomp_game.cpp` starts the machine from the ROM set with the interpreter, finds the code in memory and writes it as
C++ (upstream's recompiler; its x86 translator is not needed). It is built for big-endian PowerPC and run by qemu, so the
code it writes is checked against the console's memory layout. xsdk's compiler builds that code into the `.xex`. What has
no recompiled block is interpreted, and the log counts it.

**A recompiled `.xex` holds the game's code: keep it private.** The build without ROMs holds none and interprets the ROM
set on the console. It is far too slow to play; it is for trying the picture, sound and controls.

```sh
sudo apt install build-essential ninja-build cmake curl xz-utils bzip2 texinfo bison flex libgmp-dev libmpfr-dev \
  libmpc-dev glslang-tools g++-powerpc-linux-gnu qemu-user-static
python3 pc/xbox360/scripts/setup_xsdk.py                                # once, about an hour
python3 pc/xbox360/scripts/build_xbox360.py                             # without ROMs
python3 pc/xbox360/scripts/build_xbox360.py --roms <folder> --game usa  # or world, offroad
```

The controls are in the package's `README.txt` and `console/pad.h`. `.github/workflows/xbox360-release.yml` builds every
game it finds a ROM set for and publishes to a private repository; its first lines say how to set it up.

Cruis'n Exotica (Zeus 2) and California Speed (Seattle, Voodoo) are other boards and not part of this.

## What is here

| | |
|---|---|
| `CMakeLists.txt` | a project of its own; `../CMakeLists.txt` stays the Windows program |
| `compat/windows.h` | the few Windows names the shared code uses, for hosts without them |
| `link_none.cpp` | no link between cabinets |
| `console/` | the console program: `main.cpp`, `pad.h` (controls), `video_xenos.c` (from cruisin-usa) |
| `machine_setup.h` | the machine's settings, the same for the console and the recompiler |
| `tools/recomp_game.cpp` | the recompiler |
| `scripts/` | xsdk's setup and the build |
| `tests/synth_*.cpp` | a made-up program for each processor, recompiled and run beside the interpreter |
| `tests/cpu_probe.cpp` | both processor cores on random instructions, no ROM needed |
| `tests/rom_lanes_test.cpp` | the ROM loader's byte lanes |
| `tests/game_probe.cpp` | the whole machine from a ROM set: a hash of RAM, picture and sound every 60 frames |

## Changes in `../src`

- `emu_compat.h`, `adsp2100.h`: the byte order was fixed to little-endian; it follows the host now.
- `rom_lanes.h`, `midvunit.cpp`: ROM bytes go to their place in the host's words.
- `320c3x_ops.ipp`: `PUSH` and `STI` to an indirect address left the order of two side effects to the compiler (it shows
  for `PUSH SP` and `STI ARn,*ARn++`). The address comes first now, the way clang orders it in the shipped modules.
- `2100ops.hxx`: `NORM` with SE past 32 shifted by more than the word, which C++ leaves open. It does what x86 does.
- The x86 translators are never used on other hosts (`CRUISN_HAS_TRANSLATOR`): recompiled blocks, or the interpreter.

## The checks

```sh
sudo apt install ninja-build g++-powerpc-linux-gnu qemu-user-static
cmake -S pc/xbox360 -B build/le -G Ninja && cmake --build build/le
cmake -S pc/xbox360 -B build/be -G Ninja -DCMAKE_TOOLCHAIN_FILE=$PWD/pc/xbox360/cmake/ppc-linux-qemu.cmake && cmake --build build/be
diff <(build/le/cpu_probe) <(qemu-ppc-static build/be/cpu_probe)
diff <(build/le/game_probe crusnusa.zip 4.5 1200) <(qemu-ppc-static build/be/game_probe crusnusa.zip 4.5 1200)
```

`.github/workflows/xbox360.yml` runs them; the last one only with your ROM sets in a private repository (set up as its
first lines say).
