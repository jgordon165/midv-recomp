# Xbox 360 port

The V-Unit games (Cruis'n USA, Cruis'n World, Off Road Challenge) for a homebrew-enabled Xbox 360. The pipeline follows
[cruisin-usa](https://github.com/jgordon165/cruisin-usa) (`docs/xbox360.md`) and
[daytona-arcade-recomp](https://github.com/jgordon165/daytona-arcade-recomp) (`platform/xbox360`).

**State: stage 1 of 3. There is no `.xex` yet.**

1. **The shared machine on a big-endian host** (done, except that no ROM set has run on it yet).
2. **The console program**: the games' recompiled code linked into `default.xex` (the PC loads it as a DLL), video, sound,
   controls and saves with [xsdk](https://github.com/xenosworks/xsdk).
3. **Build and release workflows.** Recompiled code is made from the ROMs, so the `.xex` is ROM-derived: the ROM sets come
   from a private repository and releases go to a private one, as with Daytona.

Cruis'n Exotica (Zeus 2) and California Speed (Seattle, Voodoo) are other boards and not part of this.

## What is here

| | |
|---|---|
| `CMakeLists.txt` | a project of its own; `../CMakeLists.txt` stays the Windows program |
| `compat/windows.h` | the few Windows names the shared code uses, for hosts without them |
| `link_none.cpp` | no link between cabinets |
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
