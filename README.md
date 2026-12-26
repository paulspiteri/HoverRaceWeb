# HoverRaceWeb

A web port of [HoverRace](https://github.com/HoverRace/HoverRace), the classic multiplayer hovercraft racing game originally by Richard Langlois / GrokkSoft Inc.

## What's Changed from the Original

The original HoverRace was a Windows-only game built on MFC and DirectX. This fork replaces that platform-specific stack with cross-platform and web-friendly alternatives:

- **MFC / DirectX / Win32 removed** — replaced with [SDL3](https://github.com/libsdl-org/SDL) for window management and input
- **[Sokol](https://github.com/floooh/sokol)** for OpenGL (native) / WebGL2 (browser) rendering
- **[Emscripten](https://emscripten.org/)** to compile the C++ game engine to WebAssembly, running natively in the browser
- **WebRTC** (via [simple-peer](https://github.com/feross/simple-peer)) for peer-to-peer multiplayer networking
- **React** frontend for the game lobby and user interface

## Architecture

The project has three main parts:

### C++ Game Engine
The original game logic — physics, collisions, track loading, object simulation, rendering — is preserved in C++ and built with CMake. It compiles to both a native binary (SDL3 + OpenGL) and a WebAssembly module (Emscripten + WebGL2) from the same codebase.

The web build packages the tracks, textures and fonts in `hoverrace.data` alongside the WASM module.

### React Frontend (`Web/Client`)
A React 19 / TypeScript / Vite app that hosts the WASM game module and provides the game lobby UI. Players can create or join games, see who's in the lobby, and track lap times. The frontend talks to the WASM engine via Emscripten's exported C function interface.

Mobile is supported via touch joystick controls.

### Node.js Backend (`Web/Server`)
A lightweight Express server that handles game lobby signaling — creating and listing games, coordinating WebRTC peer connections. Actual gameplay data flows directly peer-to-peer; the server is not in the game data path. Lap times and leaderboards are persisted in SQLite.

## Building

### Prerequisites

- CMake 3.20+
- Python 3 with Pillow for HD texture builds
- Emscripten SDK (for web build)
- Node.js 20+

A [Nix flake](flake.nix) is provided that sets up the full development environment including Emscripten, CMake, Node.js, and graphics libraries.

### Web Build

```sh
./build-web.sh
```

This compiles the C++ engine to `hoverrace.js` / `hoverrace.wasm` via Emscripten and places the output in the frontend's `public/` directory.

Then build and run the frontend:

```sh
cd Web/Client
npm install
npm run dev
```

And the backend:

```sh
cd Web/Server
npm install
npm run dev
```

### Native Build

On NixOS, build and launch the SDL3 + OpenGL game from the repository root with

```sh
nix develop -c ./build-native.sh --run
```

Run the same command after editing a shader in `VideoServices/GL/shaders/`.
The Linux Nix shell supplies the pinned C++ dependencies and shader compiler.

For a manual build, run the game from the output directory so it can find its assets.

```sh
cmake -B build
cmake --build build
cd build/out
./GameSDL
```

The default track is Steeplechase. Hold Shift to accelerate, use Left and Right
to steer, and press Up to jump. Press **H** during a race to switch between
SD and HD textures on desktop or in the browser.

## HD textures

Edit the PNGs in `Textures/HD/` and run the normal native or web build.
CMake generates `Assets/ObjFac1.dathd` inside the build directory when inputs
change. Commit the source PNGs and manifest. Generated packs are ignored by Git.
See [HD textures](Textures/README.md) for extraction, partial packs and the file format.

## Tracks

Four tracks are included from the original game:

- Classic H
- Steeplechase
- The Alley 2
- The River

## License

GrokkSoft HoverRace SourceCode License v0.1 — see original license terms from the upstream repository.
