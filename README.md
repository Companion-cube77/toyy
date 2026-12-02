# SplashBox

A 2D sandbox for the TrimUI Smart Pro (1280x720, Allwinner A133P, 4x Cortex-A53), plain C + SDL2.
Two modes: **Powder** (a falling-sand game like The Powder Toy: 29 reacting elements, heat, pressure, fire,
explosives, electricity) and **Splash Physics** (particle fluids and soft bodies). Controls are in `pkg/README.txt`.

## Build the SD-card package

Easiest (needs Docker, on Linux/macOS/WSL):

    ./build_docker.sh          # produces SplashBox.zip

Unzip `SplashBox.zip` onto the root of the SD card. It contains
`Apps/SplashBox` (stock firmware / CrossMix) and `Tools/tg5040/SplashBox.pak` (NextUI / MinUI).

Using the official TrimUI SDK instead (https://github.com/trimui/toolchain_sdk_smartpro, see its releases):

    make package CROSS=/path/to/sdk/bin/aarch64-linux-gnu- SDL_CFLAGS="-I/path/to/sdk/sysroot/usr/include/SDL2" SDL_LIBS="-L/path/to/sdk/sysroot/usr/lib -lSDL2"

Test on a computer: `make pc && ./splashbox-pc --windowed` (keys: arrows, Z=B, X=A, A=Y, S=X, Q/W=L1/R1, E/R=L2/R2, Tab=Select, Enter=Start).

## Layout

- `src/powder.c` falling-sand engine (320x180 cells: heat conduction, phase changes, burning, pressure, sparks); `src/powder_ui.c` its controls, picker, scenes and rendering.
- `src/sim.c` solver: double-density-relaxation fluids, contact/friction sand, shape-matched solid and soft bodies, cell-grid neighbour search, multithreaded in strips.
- `src/game.c` physics-mode tools, scenes, menu, HUD and renderer, plus the mode switch; `src/gfx.c` shared drawing helpers (metaball-style liquid surface).
- `src/main_sdl.c` window, controller mapping (`controls.cfg`), 60 fps loop. `src/par.c` thread pool.
- `tools/` host-only test harnesses (`pwtest.c` checks 15 powder-element behaviours, plus benchmarks and scripted-input tests).

## Build with GitHub (no local Docker)

Push this folder to a new GitHub repository. The workflow in `.github/workflows/build.yml` runs automatically:
open the repo's Actions tab, click the latest "Build SplashBox" run, and download the `SplashBox` artifact (it contains `SplashBox.zip`).
