# love-js 11.6 (LÖVE 11.5 + 3D on Node.js / TypeScript)

[![CI workflow](https://github.com/SneakyAnimeow/love-js/actions/workflows/main.yml/badge.svg)](https://github.com/SneakyAnimeow/love-js/actions/workflows/main.yml)
[![Wiki & API Docs](https://img.shields.io/badge/wiki-docs-EA316E?logo=readthedocs&logoColor=white)](https://sneakyanimeow.github.io/love-js/)
[![npm](https://img.shields.io/npm/v/%40love-js%2Flove?logo=npm&logoColor=white&label=npm&color=cb3837)](https://www.npmjs.com/package/@love-js/love)
[![Releases](https://img.shields.io/github/v/release/SneakyAnimeow/love-js?logo=github&label=release)](https://github.com/SneakyAnimeow/love-js/releases)
[![License: MIT + Zlib](https://img.shields.io/badge/license-MIT%20%2B%20Zlib-blue.svg)](#dual-licensing--attribution)
[![Node.js 22+](https://img.shields.io/badge/Node.js-22%2B-339933?logo=nodejs&logoColor=white)](https://nodejs.org/)

**love-js 11.6** is a Node.js / TypeScript port & fork of [LÖVE 11.5 (Mysterious Mysteries)](https://github.com/love2d/love) with a built-in LÖVR-inspired 3D engine (`love.d3`). It replaces the Lua/LuaJIT scripting runtime with **JavaScript/TypeScript on Node.js**. The original LÖVE C++ engine is compiled as a Lua-free static core (`LOVE_NO_LUA` / `liblove_core.a`) and exposed to Node.js through a context-aware Node-API (`NAPI_VERSION=9`) native addon (`build/liblove_node.node`), while a TypeScript runtime layer ports LÖVE's boot, configuration, callback, event, shader, video, thread, and No Game logic to Node.js.

The result is LÖVE 11.5 feature parity across all 19 engine modules, with Node.js's ecosystem (async/await, `setTimeout`, `fetch`, npm packages, `worker_threads`) available alongside the classic 60fps game loop.

## Built-in 3D Engine (`love.d3`)

love-js ships a complete, LÖVR-inspired 3D engine built directly into the runtime — no extra packages, no WebGL shims, and no external asset files required:

- **Drop-in 3D API** — `love.d3` (also importable as `@love-js/love/d3`) provides cameras, orbit/FPS controllers, PBR materials, built-in primitives, billboards, skyboxes, and immediate-mode render passes. Pure 2D games can opt out with `t.modules.d3 = false` in `conf.ts` for zero overhead.
- **Studio lighting & shadows** — a built-in default camera and studio key light, hemisphere ambient light, distance fog, metallic-roughness PBR shading, procedural or cubemap skyboxes, and real-time 3×3 PCF directional shadow maps (`love.d3.newShadowMap` / `love.d3.renderShadows`).
- **Native model loading** — C++ glTF 2.0 / GLB (`cgltf`), OBJ + MTL (`fast_obj`), and STL loaders with GPU skeletal skinning and keyframe animations.
- **Native 3D rigid-body physics** — `love.d3.physics` wraps JoltPhysics v5.2.0 with dynamic/kinematic/static bodies, box/sphere/capsule/cylinder/convex/mesh colliders, joints, contact callbacks, tag filters, and ray/overlap queries.
- **Seamless zero-copy 2D + 3D compositing** — draw 2D HUDs over 3D scenes, place 2D images/canvases as billboards in 3D, or render 3D into any LÖVE Canvas and reuse it as a regular 2D texture.
- **Compiled in, not bolted on** — JoltPhysics, `cgltf`, and `fast_obj` are vendored into the single native addon, so prebuilt binaries work out of the box.

```ts
import love from "@love-js/love";

export function load() {
  const d3 = (love as any).d3;
  const camera = d3.newCamera({ fov: 55, position: [0, 3.2, 7] }).lookAt(0, 1, 0);
  const cube = d3.newMaterial({ baseColor: [0.95, 0.45, 0.35, 1], roughness: 0.35 });
  const floor = d3.newMaterial({ baseColor: [0.22, 0.26, 0.34, 1], roughness: 0.85 });
  const shadowMap = d3.newShadowMap({ resolution: 1024, size: 14, near: 1, far: 30 });
  love.draw = () => {
    d3.renderShadows(shadowMap, (sp: any) => sp.box(0, 0.6, 0, 1.2, 1.2, 1.2));
    d3.render(camera, { shadowMap }, (pass: any) => {
      pass.skybox();
      pass.setMaterial(floor).plane(0, 0, 0, 14, 14);
      pass.setMaterial(cube).box(0, 0.6, 0, 1.2);
    });
  };
}
```

Try the self-contained showcase with `npx love-js ./examples/3d-sandbox` — [`examples/3d-sandbox`](examples/3d-sandbox) demonstrates procedural checkerboard and billboard textures, studio lighting, real-time shadow maps, PBR boxes and spheres, a JoltPhysics pyramid + pendulum, click-to-shoot raycasting, and a 2D HUD over the 3D scene. Read the full [3D Guide](https://sneakyanimeow.github.io/love-js/guide/3d.html) for materials, native models, shadows, physics, and compositing recipes.

## Install via npm (Recommended)

Prebuilt 64-bit native binaries for Linux, macOS, and Windows are published to npm. `npm install` downloads **only the matching platform binary automatically** (via `optionalDependencies`) — **zero CMake, compiler, or system libraries needed**:

```bash
npm install @love-js/love
```

Run games and pack `.love` archives with the `love-js` CLI (via `npx`, or install `@love-js/cli` globally):

```bash
npx love-js ./my-game
npx love-js pack ./my-game game.love
```

TypeScript games get full autocomplete and strict type checking for all 19 modules out of the box:

```ts
import love from "@love-js/love";
```

### Enabling automated npm publishing (maintainers)

The `publish-npm` job in `.github/workflows/release.yml` publishes the six platform packages plus `@love-js/love` and `@love-js/cli` on tagged releases. It is skipped cleanly (without failing the release) until `NPM_TOKEN` is configured.

1. Create the `@love-js` organization on npm, **or** set the repository variable `NPM_SCOPE` to `@<your-npm-user>` to publish under your own scope.
2. Create an npm automation/granular access token with publish permission for that scope and add it as the repository secret `NPM_TOKEN`.
3. Push a release tag such as `v11.5.0` or `11.5` (or run the `release` workflow manually).

The npm version is derived from the release tag: `11.5` becomes `11.5.0`, a leading `v` is stripped, and an already valid SemVer tag (e.g. `11.5.0`) is kept as-is.

## Self-Contained Native Builds

`love-js build` produces a standalone native executable with the Node.js runtime, `.love` archive, and love-js runtime embedded (via Node.js Single Executable Applications), so players do not need Node.js installed:

```bash
# Build for the current host from package.json / love-js.config.json / src/
npx love-js build

# Explicit game folder and output directory
npx love-js build ./my-game ./dist

# Cross-platform targets (repeatable or comma-separated)
npx love-js build ./my-game --target darwin-arm64,linux-x64,win32-x64
npx love-js build ./my-game --target all --name "My Game" --version 1.2.3
```

Configure defaults in `package.json` under `"lovejs"` (a `love-js.config.json` file is also supported; CLI flags take precedence):

```json
{
  "name": "my-game",
  "version": "1.0.0",
  "lovejs": {
    "name": "My Game",
    "executable": "my-game",
    "identifier": "com.example.mygame",
    "author": "My Studio",
    "targets": ["host"],
    "icon": "assets/icon.png",
    "console": false
  }
}
```

Supported targets: `darwin-arm64`, `darwin-x64`, `win32-x64`, `win32-arm64`, `linux-x64`, `linux-arm64`, `host`, and `all`. On macOS the output is `<name>.app` with an `.icns` icon; Windows produces a patched `.exe` with an `.ico`; Linux produces a portable folder (or an AppImage with `--appimage` when `appimagetool` is available).

Icons are converted automatically: point `--icon` or the `"lovejs.icon"` config field at a PNG/JPEG (or supply a prebuilt `.icns` / `.ico`) and love-js generates all required macOS `.icns`, Windows `.ico`, and 512px Linux PNG assets. Other build flags include `--console` / `--no-console`, `--codesign-identity <id>`, `--node-version <ver>`, and `-o, --out <dir>`.

Pass `--lite` to keep the lightweight JavaScript bundle mode (`.love` archive + native addon + runtime + `run.mjs` launcher) that requires Node.js on the target machine.

## Feature Parity

| Feature | Status | Notes |
| --- | --- | --- |
| `love.data` | ✅ Full | `Data`/`ByteData`/`DataView`/`CompressedData`, `hash`, `compress`/`decompress`, `encode`/`decode`, and Lua 5.3-compatible `pack`/`unpack`/`getPackedSize`; zero-copy `getBuffer(): ArrayBuffer` |
| `love.filesystem` | ✅ Full | PhysFS-backed virtual filesystem, save/identity directories, mounting, symlinks, `.love` ZIP archives, and a TypeScript/JavaScript module loader for game files |
| `love.timer` | ✅ Full | `step`, `sleep`, `getDelta`, `getFPS`, `getAverageDelta`, `getTime` |
| `love.system` | ✅ Full | OS/processor queries, clipboard, power info, `openURL`, vibration |
| `love.event` | ✅ Full | Event queue, `push`/`pump`/`poll` generator, handlers, quit/restart, custom events, thread errors |
| `love.window` | ✅ Full | SDL2 window creation/modes, fullscreen, DPI, icons, title, message boxes |
| `love.keyboard` | ✅ Full | Key/scancode queries, key repeat, text input |
| `love.mouse` | ✅ Full | Position, buttons, cursor system/image cursors, grab, visible, relative mode |
| `love.joystick` | ✅ Full | Joystick/gamepad enumeration, axes, buttons, hats, vibration, mappings (LÖVE 1-based indices preserved) |
| `love.touch` | ✅ Full | Touch press/move/release queries across touch devices |
| `love.sound` | ✅ Full | `SoundData`, `Decoder`, WAV/OGG/MP3/ModPlug decoding via LÖVE's lullaby backend |
| `love.audio` | ✅ Full | OpenAL sources, queueable sources, effects, filters, recording devices, spatial audio |
| `love.image` | ✅ Full | `ImageData`/`CompressedImageData`, pixel mapping, PNG/JPEG/etc. encoding/decoding via LÖVE's image backend |
| `love.video` | ✅ Full | Ogg Theora `VideoStream` and `love.graphics.newVideo` wrapper with audio sync |
| `love.font` | ✅ Full | TrueType/FreeType rasterizers, BMFont rasterizers, fonts, glyph data, fallbacks |
| `love.graphics` | ✅ Full | OpenGL renderer: Images, Canvases, Shaders (GLSL1/GLSL3/ESSL via LÖVE's shader wrapper), Meshes, SpriteBatches, Particles, Text, Fonts, Quads, Transforms, stencils, blend modes |
| `love.math` | ✅ Full | RandomGenerator, Transform, BezierCurve, triangulation, noise, color/geometry helpers |
| `love.physics` | ✅ Full | Box2D: Worlds, Bodies, Fixtures, Shapes (Circle/Polygon/Edge/Chain), all Joint types, contacts, ray casts, bounding-box queries |
| `love.thread` | ✅ Full | Node.js `worker_threads` threads, shared C++ `Channel` registry, native `Object` transfer, `performAtomic`, `wait()` + `waitAsync()` |
| **Built-in 3D Engine (`love.d3`)** | ✅ Full | LÖVR-inspired passes, PBR materials, procedural/cubemap skyboxes, 3×3 PCF directional shadows, glTF/GLB/OBJ+MTL/STL models with skinning + animation, and JoltPhysics v5.2.0 rigid-body physics (`love.d3.physics`); opt out with `t.modules.d3 = false` |
| **Bundled libenet** | ✅ Included | Native libenet exposed as `@love-js/love/enet` (`import enet from "@love-js/love/enet"`) |
| **LuaSocket compat shim** | ✅ Included | `love/socket` (`gettime`, `sleep`, `dns`, `udp`, `tcp`) built on Node.js `net`/`dgram`/`dns` |
| **UTF-8 compat shim** | ✅ Included | `love/utf8` with Lua 5.3 1-based byte-offset semantics (`char`, `codes`, `codepoint`, `len`, `offset`) |
| **1:1 No Game screen** | ✅ Included | Original LÖVE 11.5 Duckloon No Game screen ported 1:1 (`packages/love/src/nogame.ts`) |
| **TypeScript declarations** | ✅ Included | Complete strict `.d.ts` definitions for all 19 modules, `enet`, `socket`, and `utf8` |
| **`.love` archives** | ✅ Included | Run, pack, and distribute `.love` ZIP archives; PhysFS + module loader read TS/JS directly from archives |

## Quick Start

Requires **Node.js 22+** and **CMake 3.15+** to build the native addon. See [Building from Source](#building-from-source) for platform dependencies.

```bash
npm install
npm run build        # builds Lua-free liblove_core.a + build/liblove_node.node (zero ~/.node-gyp cache)
npm run typecheck    # strict TypeScript check across all 19 module declarations & examples
npm test             # runs the full test suite (41 tests)
```

### CLI Commands

The CLI lives in `@love-js/cli` (`packages/cli`) and exposes the `love-js` binary:

```bash
# Launch the 1:1 LÖVE 11.5 No Game screen
love-js

# Run a game folder or .love archive
love-js ./examples/physics-playground
love-js ./examples/3d-sandbox
love-js ./examples/hello-ts
love-js ./my-game.love

# Pass arguments through to the game (after the game path or --)
love-js ./my-game -- --fullscreen

# Pack a TS/JS game folder into a .love ZIP archive
love-js pack ./examples/physics-playground playground.love

# Build a self-contained native app for the current platform (Node.js SEA)
love-js build ./examples/hello-ts ./dist/hello

# Build a lightweight JS bundle instead (archive + native addon + runtime + run.mjs)
love-js build ./examples/hello-ts ./dist/hello --lite

# Version and help
love-js --version
love-js --help
```

Inside a source checkout you can run the same commands with `node packages/cli/src/index.ts`:

```bash
node packages/cli/src/index.ts
node packages/cli/src/index.ts ./examples/physics-playground
node packages/cli/src/index.ts ./examples/3d-sandbox
node packages/cli/src/index.ts pack ./examples/physics-playground playground.love
node packages/cli/src/index.ts build ./examples/physics-playground ./dist/playground
node packages/cli/src/index.ts --version
node packages/cli/src/index.ts --help
```

## Prebuilt Release Targets (64-bit Desktop)

Tagged releases (`v*`, `11.*`) are built by GitHub Actions for **64-bit desktop** platforms only. Each platform archive bundles the native addon (`build/liblove_node.node`), the `packages/` runtime/CLI, `package.json`, licenses, and `readme.md`; macOS archives include relocated dylibs, and Windows archives include runtime DLLs plus a `love-js.cmd` launcher.

| Target | Platform | Release asset |
| --- | --- | --- |
| Linux x64 | Ubuntu 24.04, x86_64 | `love-js-<tag>-linux-x64.tar.gz` |
| Linux x64 AppImage | Ubuntu 24.04, x86_64 | `love-js-<tag>-x86_64.AppImage` |
| Linux arm64 | Ubuntu 24.04 ARM, aarch64 | `love-js-<tag>-linux-arm64.tar.gz` |
| Linux arm64 AppImage | Ubuntu 24.04 ARM, aarch64 | `love-js-<tag>-aarch64.AppImage` |
| macOS arm64 | Apple Silicon | `love-js-<tag>-macos-arm64.tar.gz` |
| macOS x64 | Intel | `love-js-<tag>-macos-x64.tar.gz` |
| macOS Universal .app | arm64 + x86_64 (`love-js.app`) | `love-js-<tag>-macos.zip` |
| Windows x64 | MSVC x64 | `love-js-<tag>-windows-x64.zip` |
| Windows arm64 | MSVC ARM64 | `love-js-<tag>-windows-arm64.zip` |
| Source tarball | Any platform | `love-js-<tag>-src.tar.gz` |

Releases also publish `SHA256SUMS.txt` covering every asset.

> **Scope:** 32-bit targets (x86, 32-bit ARM) are **not supported**, and mobile platforms (**iOS** and **Android**) are **out of scope for now**. Continuous integration builds and tests the same 64-bit Linux, macOS, and Windows matrix on every push and pull request.

## Minimal TypeScript Game

A game is a folder containing `conf.ts` (optional) and `main.ts` (or `main.js`). Named ESM exports are installed as LÖVE callbacks, and the classic `love.load = ...` style is also supported.

`conf.ts`:

```ts
import type { LoveConfig } from "@love-js/love";

export function conf(t: LoveConfig): void {
  t.title = "My love-js Game";
  t.window!.width = 800;
  t.window!.height = 600;
  t.window!.resizable = true;
  t.window!.vsync = 1;
}
```

`main.ts`:

```ts
import love from "@love-js/love";

let angle = 0;

export async function load(): Promise<void> {
  love.graphics.setBackgroundColor(0.08, 0.1, 0.16, 1);
}

export function update(dt: number): void {
  angle += dt;
}

export function draw(): void {
  const [w, h] = love.graphics.getDimensions();
  love.graphics.push();
  love.graphics.translate(w / 2, h / 2);
  love.graphics.rotate(angle);
  love.graphics.setColor(0.25, 0.78, 0.96, 1);
  love.graphics.rectangle("fill", -80, -80, 160, 160);
  love.graphics.pop();
}

export function keypressed(key: string): void {
  if (key === "escape") love.event.quit(0);
}
```

See `examples/hello-ts`, `examples/physics-playground`, and `examples/3d-sandbox` for complete runnable games.

## Building from Source

The native build uses CMake directly (`native/CMakeLists.txt`) to compile LÖVE's C++ engine with `LOVE_CORE_ONLY=ON` / `LOVE_NO_LUA` into `liblove_core.a`, then links the Node-API addon (`NAPI_VERSION=9`, `node-addon-api`) into `build/liblove_node.node`.

**Zero global `~/.node-gyp` cache:** the build reads Node-API headers from the project-local `node_modules/node-api-headers` and `node_modules/node-addon-api` directories and uses Node-API (ABI-stable), so no `node-gyp` install step, no header download, and no `~/.node-gyp` cache are used.

All platforms start with:

```bash
npm install          # installs node-addon-api, node-api-headers, TypeScript, vitest
npm run build        # configure + build native addon
npm run typecheck
npm test
```

### macOS

```bash
brew install cmake sdl2 freetype openal-soft libogg libvorbis theora libmodplug mpg123 pkg-config
npm install
npm run build
```

The build automatically prefers Homebrew's `openal-soft` over Apple's deprecated OpenAL framework.

### Linux (Ubuntu / Debian)

```bash
sudo apt-get update
sudo apt-get install -y \
  build-essential cmake pkg-config \
  libsdl2-dev libfreetype-dev libopenal-dev \
  libogg-dev libvorbis-dev libtheora-dev \
  libmodplug-dev libmpg123-dev libgl1-mesa-dev
npm install
npm run build
```

### Windows (MSVC + vcpkg)

Install dependencies with [vcpkg](https://vcpkg.io/) (x64):

```powershell
vcpkg install sdl2 freetype openal-soft libogg libvorbis libtheora libmodplug mpg123 zlib
npm install
cmake -S native -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake" -A x64
cmake --build build --config RelWithDebInfo --parallel
```

> **Note:** upstream LÖVE's `CMakeLists.txt` still contains a guard that rejects plain MSVC builds without `MEGA`; the vcpkg toolchain supplies the dependencies above, but if your configuration hits that upstream guard, use the upstream megasource route or a MinGW-w64 CMake generator. Node-API headers remain project-local (`node_modules/node-api-headers` + `node_modules/node-addon-api`), so this path also needs no global `~/.node-gyp` cache.

## Migrating from Lua

Porting an existing LÖVE 11.5 game from Lua to TypeScript/JavaScript? Read **[docs/MIGRATING_FROM_LUA.md](docs/MIGRATING_FROM_LUA.md)** for practical guidance on entry points, multi-return tuples, array indexing, binary `Data` interop, the cooperative libuv loop, worker threads, networking/compat shims, shaders, and video.

For API semantics beyond the porting notes, the upstream LÖVE 11.5 documentation remains the reference:

- LÖVE wiki / API documentation: <https://love2d.org/wiki>
- LÖVE 11.5 release / source: <https://github.com/love2d/love>

## Dual Licensing & Attribution

love-js is an **altered source version** of LÖVE 11.5 and is **not** the original LÖVE software.

- **love-js additions and modifications** (including `native/`, `packages/`, `examples/`, `tests/`, `docs/`, `.github/workflows/`, `src/common/ScriptRef.h`, and all changes to upstream LÖVE files) are **MIT Licensed** — Copyright (c) 2026 SneakyAnimeow, see [`LICENSE-MIT`](LICENSE-MIT).
- **Upstream LÖVE 11.5 C++ engine code** remains **zlib Licensed** — Copyright (c) 2006-2024 LOVE Development Team, see [`license.txt`](license.txt) for the full upstream license and third-party notices (ENet, FreeType, SDL2, OpenAL, Box2D, PhysFS, etc.).
- **Bundled 3D libraries** — [JoltPhysics](https://github.com/jrouwe/JoltPhysics) v5.2.0, [`cgltf`](https://github.com/jkuhlmann/cgltf), and [`fast_obj`](https://github.com/thisistherk/fast_obj) are MIT-licensed and compiled into the native addon for `love.d3` physics and model loading.
- **3D API inspiration & credits** — the `love.d3` (`love["3d"]`) immediate-mode 3D graphics and 3D physics API is heavily inspired by **[LÖVR](https://lovr.org/)** ([`bjornbytes/lovr`](https://github.com/bjornbytes/lovr), MIT Licensed). Thank you to Bjorn Swenson and the LÖVR contributors for the design inspiration.

By using, modifying, or distributing love-js, you must preserve both license notices and clearly mark altered source versions as such.
