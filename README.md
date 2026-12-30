# Neon Shape-Merge

A zero-asset, 100% procedural 2D physics drop-and-merge puzzle game inspired by Suika Game and 2048. Built in C++17 with [Raylib](https://www.raylib.com/), custom GLSL shaders, a procedural Web Audio synthesizer, and a WebAssembly port via Emscripten for Vercel and embedded web portals (such as CrazyGames).

## Play Live

**https://neonshapemerge.vercel.app**

## Features

* **Custom 2D Physics Engine**: Fixed-timestep (`1/120s`, 8 substeps) rigid-body circle solver with restitution, friction, rolling angular velocity, squash-and-stretch deformation, hitstop, and instant red-line overflow detection.
* **Zero External Assets (100% Procedural)**: Every orb, glow, shockwave, particle, font texture, and sound effect is generated mathematically in code—zero `.png`, `.ttf`, `.wav`, or `.mp3` files bundled.
* **3 Custom GLSL Fragment Shaders**: Dual-compiled for GLSL ES 1.00 (WebGL 1) and GLSL 330 (native desktop):
  * `orbShader`: Analytical SDF anti-aliased orbs (crisp edges even with MSAA disabled), glass cores, Fresnel neon rims, specular highlights, and per-tier rotating geometric glyphs.
  * `bgShader`: Reactive cyber-grid playfield that warps and illuminates along up to 4 simultaneous merge shockwaves.
  * `blurShader`: Quarter-resolution 2-pass separable Gaussian bloom with automatic 30-frame FPS quality scaling.
* **Procedural Web Audio Synth**: Full-volume, dynamics-compressed Web Audio API synthesizer bridged via `EM_JS` with velocity-scaled collision clinks, ascending pentatonic combo chimes, sub-bass merge punches, Supernova chords, iOS `AudioContext` recovery on `touchend`/`visibilitychange`, and a persistent `SFX ON/OFF` toggle.
* **Daily Seeded Challenge**: Deterministic `Xoshiro128` PRNG seeded by UTC date (`YYYYMMDD`) so every player worldwide gets the exact same drop sequence for 24 hours.
* **Tactical Controls & Persistence**: `HOLD` / swap slot (1 swap per drop), `NEXT` orb preview, ghost landing trajectory, 10-tier Evolution Ring ladder, and automatic `localStorage` persistence for high scores and in-progress board state.
* **Global Network & Live Leaderboards**: Powered by Firebase Realtime Database with a non-blocking neon username modal (including a **Play as Guest** option), indexed Classic & Daily Top 5 leaderboards, a live **Next Rival** HUD tracker, a real-time **Live Merge Feed** for Tier 8+ merges and Supernovas, silent timeout handling, and automatic retry of failed score submissions.
* **Responsive Cross-Platform Layout**: Dynamically adapts between `1600x860` 16:9 widescreen (for embedded 800×450 iframes), `1020x960` classic desktop, and `720px`-wide dynamic-height mobile portrait with `env(safe-area-inset-top/bottom)` notch support, synced GLFW web hitboxes, and touch drag-to-aim / release-to-drop controls.
* **Iframe & Portal Ready**: Prevents host-page scrolling on Arrow, Space, PageUp/Down, wheel, and non-modal touchmove inputs, and ships as a ~460 KB 3-file WebAssembly bundle in `public/`.

## Controls

| Action | Desktop | Mobile / Touch |
| :--- | :--- | :--- |
| **Aim** | Move mouse | Drag finger |
| **Drop Orb** | Left click | Release finger |
| **Hold / Swap** | `H`, `C`, `Shift`, or Right click | Tap `HOLD` box |
| **Toggle Daily / Classic** | `D` | Tap `CLASSIC` / `DAILY` pill |
| **Mute / Unmute SFX** | `M` | Tap `SFX ON` / `SFX OFF` pill |
| **Restart Run** | `R` | Tap screen on Game Over |

## Local Development Setup

### Prerequisites (Windows)

1. Install [MSYS2](https://www.msys2.org/).
2. Open the MSYS2 UCRT64 terminal and install GCC and Raylib:
```bash
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-gdb mingw-w64-ucrt-x86_64-raylib make
```
3. Add `C:\msys64\ucrt64\bin` to your Windows `PATH`.

### Building for Desktop

Open the project in VS Code and press **Ctrl+Shift+B** (or run directly):
```powershell
g++ main.cpp -o NeonShapeMerge.exe -O2 -Wall -lraylib -lopengl32 -lgdi32 -lwinmm
```

### Building for Web (Emscripten)

1. Activate your local [Emscripten (emsdk)](https://emscripten.org/docs/getting_started/downloads.html) environment:
```powershell
.\emsdk\emsdk_env.ps1
```
2. Compile `main.cpp` and `shell.html` into `public/`:
```powershell
em++ -o public/index.html main.cpp -Os -Wall raylib/src/libraylib.web.a -Iraylib/src -Lraylib/src -s USE_GLFW=3 -s FULL_ES2=1 -s ALLOW_MEMORY_GROWTH=1 --shell-file shell.html -DPLATFORM_WEB
```
Or on Linux/macOS (with `emsdk` activated), run the included build script:
```bash
RAYLIB_SRC=/path/to/raylib/src ./build_web.sh
```
3. Preview locally:
```powershell
python -m http.server 8000 --directory public
```

### Firebase Realtime Database Rules

Publish `database.rules.json` in **Firebase Console → Realtime Database → Rules** to enable indexed leaderboard (`score`) and live feed (`time`) queries with schema validation.

## Tuning Constants

At the top of `main.cpp`, you can tune physics and pacing via `constexpr` values:

* `GRAVITY`: Downward acceleration (`2000.0f`).
* `RESTITUTION` & `FRICTION`: Bounce elasticity (`0.2f`) and wall/floor damping (`0.99f`).
* `DROP_CD`: Cooldown between drops (`0.45f`).
* `LVL_R` & `LVL_C`: Radius scaling and neon colors across all 10 merge tiers.

## Changelog

See [CHANGELOG.md](CHANGELOG.md) for a full list of releases and notable changes.

---

<div align="center">
<strong>A Sabtain Ali production</strong>
</div>
