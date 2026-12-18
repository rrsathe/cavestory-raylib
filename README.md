# cavestory-raylib

A clean-room, self-contained **C++20 + raylib 5.5** reimplementation of **Cave Story (`Doukutsu.exe`)** built via reverse engineering with Ghidra 12.2 + REA.

## Features
- **Zero external runtime dependencies:** Stage tables (`gTMT`, 95 entries) and PixTone SFX parameters (87 entries / 86 unique sounds) are compiled as native C++20 `constexpr` tables; `assets/` (`data/`, `audio/wave100.bin`, and 42 `.org` tracks) is self-contained and staged automatically next to the built executable.
- **Exact 50 Hz fixed-timestep simulation:** 512-subpixel fixed-point player physics, slope/water/spike/wind tile collision, Polar Star + EXP/level-up, early-game NPCs, and TSC script VM (`Head.tsc` + stage `.tsc`).
- **Audio & UI:** Software Organya (`WAVE100` + 8 melody + 6 drum channels) and PixTone synthesizer streaming through raylib; `320x240` nearest-neighbor `RenderTexture2D` presentation; Title screen, HUD, Camp (`Q`), Mini-Map (`W`), Stage Select (`<SLP`), and `Profile.dat` (`1540` bytes) save/load.
- **Portable & C++ Core Guidelines compliant:** RAII wrappers for all raylib GPU/audio handles, `<raylib.h>` isolated to `src/render/` and `src/audio/`, `.editorconfig`, `.clang-format`, `.clang-tidy`, `.clangd`, and deterministic `FetchContent` (`raylib` 5.5 pinned by SHA-256).

## Prerequisites
- **C++20 compiler:** MSVC 2022 (`cl`), Clang 16+, or GCC 13+ (MinGW-w64 / Linux)
- **CMake:** 3.20+
- **Ninja:** 1.10+
- **Git:** (plus internet access on first configure to fetch `raylib` 5.5)

## Quick Start (3 Commands)
```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug --output-on-failure
```

For a **Release** build:
```bash
cmake --preset release
cmake --build --preset release
ctest --preset release --output-on-failure
```

## Running the Game
Launch directly with no arguments (automatically locates `assets/` next to the executable and writes `Profile.dat` under `saves/`):
```bash
./build/release/cavestory-raylib.exe
```

### Controls
- **Arrow keys:** Move / Look up / Inspect (Down)
- **Z:** Jump / Confirm
- **X:** Shoot / Cancel
- **A / S:** Previous / Next weapon
- **Q:** Inventory (Camp)
- **W:** Mini-Map (once Map System is acquired)
- **Esc:** Pause / Reset (`F2`) / Quit (`Esc`)

### CLI Options
- `--windowed`: Force windowed mode even if `Config.dat` requests fullscreen
- `--start-action`: Skip Opening/Title and boot directly into stage gameplay
- `--stage <id>`: Initial stage ID when using `--start-action` (default `13`, Start Point)
- `--data-dir <path>` / `--audio-dir <path>` / `--config <path>` / `--save-dir <path>`: Override default paths
- `--headless-smoke`: Run deterministic headless verification without opening a window

## Editor & IDE Setup
Universal, editor-agnostic configuration files are included at the repository root:
- `.clangd` (`CompilationDatabase: build/debug`) for `clangd`-based editors (Zed, VS Code, Neovim, CLion)
- `.clang-format` & `.clang-tidy` for C++20 formatting and C++ Core Guidelines static analysis
- `.editorconfig` & `.gitattributes` for consistent indentation and line endings

## Repository Layout
```text
cavestory-raylib/
├── .github/workflows/ci.yml  # GitHub Actions Windows CI
├── assets/
│   ├── audio/
│   │   ├── org/              # 42 Organya (.org) music tracks
│   │   └── wave100.bin       # 25,600-byte Organya waveform table
│   └── data/                 # Stage maps (.pxm/.pxa/.pxe/.tsc), sprites (.pbm), npc.tbl
├── src/
│   ├── audio/                # Organya & PixTone synthesis + raylib AudioStream/Sound RAII
│   ├── core/                 # Config.dat, 50 Hz clock, input masks, paths, game mode FSM, engine
│   ├── formats/              # PBM, PXM/PXA/PXE, npc.tbl, TSC, Profile.dat, constexpr stage table
│   ├── render/               # 320x240 RenderTexture2D presenter, HUD, Title, overlays, raylib RAII
│   └── sim/                  # Player physics, map collision, NPCs, weapons, TSC VM, World
├── tests/                    # Standalone CTest suite (test_formats, test_sim, test_audio)
├── tools/                    # Optional Doukutsu.exe PE extractor (CAVESTORY_BUILD_TOOLS=ON)
├── CMakeLists.txt
└── CMakePresets.json
```
