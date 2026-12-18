# cavestory-raylib

A clean-room, self-contained **C++20 + raylib 5.5** reimplementation of **Cave Story (`Doukutsu.exe`)** built via reverse engineering with Ghidra 12.2 + REA.

## Features
- **Zero runtime dependency on `Doukutsu.exe`:** Stage tables (`gTMT`, 95 entries) and PixTone SFX parameters (87 entries / 86 unique sounds) are compiled as native C++20 `constexpr` tables; `assets/data/` and `assets/audio/` (`wave100.bin` + 42 `.org` tracks) are self-contained inside the repository and automatically staged next to the built executable.
- **Exact 50 Hz fixed-timestep simulation:** 512-subpixel fixed-point player physics, slope/water/spike/wind tile collision, Polar Star + EXP/level-up, early-game NPCs, and TSC script VM (`Head.tsc` + stage `.tsc`).
- **Audio & UI:** Software Organya (`WAVE100` + 8 melody + 6 drum channels) and PixTone synthesizer streaming through raylib; `320x240` nearest-neighbor `RenderTexture2D` presentation; Title screen, HUD, Camp (`Q`), Mini-Map (`W`), Stage Select (`<SLP`), and `Profile.dat` (`1540` bytes) save/load.
- **C++ Core Guidelines:** RAII wrappers for all raylib GPU/audio handles (`ScopedTexture2D`, `ScopedRenderTexture2D`, `ScopedWindow`, `ScopedAudioDevice`, `ScopedAudioStream`, `ScopedSound`), `<raylib.h>` isolated to `src/render/` and `src/audio/`, `.clang-format` & `.clang-tidy`, and strict `-Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor -Wold-style-cast -Woverloaded-virtual` compiler flags.

## Repository Structure
```text
cavestory-raylib/
├── assets/
│   ├── audio/
│   │   ├── org/          # 42 Organya (.org) music tracks
│   │   └── wave100.bin   # 25,600-byte Organya waveform table
│   └── data/             # Stage maps (.pxm/.pxa/.pxe/.tsc), sprites (.pbm), npc.tbl
├── src/
│   ├── audio/            # Organya & PixTone synthesis + raylib AudioStream/Sound RAII
│   ├── core/             # Config.dat, 50 Hz clock, input masks, paths, game mode FSM, engine
│   ├── formats/          # PBM, PXM/PXA/PXE, npc.tbl, TSC, Profile.dat, constexpr stage table
│   ├── render/           # 320x240 RenderTexture2D presenter, HUD, Title, overlays, raylib RAII
│   └── sim/              # Player physics, map collision, NPCs, weapons, TSC VM, World
├── tests/                # Standalone CTest suite (test_formats, test_sim, test_audio)
├── tools/                # Optional Doukutsu.exe PE extractor (CAVESTORY_BUILD_TOOLS=ON)
├── CMakeLists.txt
├── CMakePresets.json
├── .clang-format
└── .clang-tidy
```

## Prerequisites
- C++20 compiler (`g++` 13+ / MinGW-w64, `clang++` 16+, or MSVC 2022)
- CMake 3.20+ and Ninja
- Internet access on first configure to fetch `raylib` 5.5 via `FetchContent`

## Build & Test
```powershell
# Configure & build Debug
cmake --preset debug
cmake --build --preset debug

# Configure & build Release
cmake --preset release
cmake --build --preset release

# Run CTest suite (unit tests + standalone headless smoke)
ctest --preset debug --output-on-failure
ctest --preset release --output-on-failure
```

## Running the Game
Run directly with zero arguments (automatically locates `assets/` next to the executable and saves `Profile.dat` under `saves/`):
```powershell
.\build\release\cavestory-raylib.exe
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
