# Building from Source

Prebuilt 64-bit native binaries for Linux, macOS, and Windows are downloaded automatically when you `npm install @love-js/love`, so you only need this guide if you want to:

- work on the love-js runtime, native addon, or packager,
- build the native addon for your own machine or a new platform,
- run the test suite, or
- produce local release artifacts.

Building from source requires **Node.js 22+** (22.6.0 minimum, 22.18+ recommended), **CMake 3.15+**, and a C++17 compiler.

## Architecture overview

love-js is a Node.js / TypeScript port and fork of **LÖVE 11.5 (Mysterious Mysteries)**. It replaces the Lua/LuaJIT scripting runtime with JavaScript/TypeScript running on Node.js, while reusing the original LÖVE C++ engine.

### 1. Lua-free LÖVE 11.5 C++ static core (`liblove_core.a`)

- The upstream LÖVE 11.5 C++ engine is compiled as a static library with **`LOVE_CORE_ONLY=ON`** and **`LOVE_NO_LUA`** (no Lua, LuaJIT, or Lua bindings).
- `native/CMakeLists.txt` adds the LÖVE source tree as a CMake subdirectory with `LOVE_CORE_ONLY` forced on. It works both inside this fork (the repository root contains `src/common/Object.h`) and when the fork is checked out as a sibling `../love/` directory.
- The static core provides all engine subsystems: data, filesystem (PhysFS), timer, system, event, window (SDL2), keyboard, mouse, joystick, touch, sound, audio (OpenAL), image, video (Theora), font (FreeType), graphics (OpenGL), math, physics (Box2D), thread channels, and bundled ENet.
- The core is compiled with C++17 (`CMAKE_CXX_STANDARD 17`) and position-independent code.

### 2. Context-aware Node-API v9 native addon (`liblove_node.node`)

- The addon is a Node-API module compiled with **`NAPI_VERSION=9`**, `NAPI_CPP_EXCEPTIONS`, and `LOVE_NO_LUA`, using `node-addon-api` (`napi.h`).
- Output: `build/liblove_node.node` (the CMake target forces all multi-config generators to place the `.node` file directly in the build root).
- It is **context-aware**: per-environment state is stored with Node-API instance data, so multiple Node contexts/worker threads can share the same native addon, including the C++ `love::thread::Channel` registry and native `love::Object` transfers between the main thread and `worker_threads`.
- Sources live in `native/src/`: the base object/variant/reference layer (`addon.cpp`, `js_runtime.cpp`, `js_reference.cpp`, `js_variant.cpp`, `data_pack.cpp`) and one binding per module in `native/src/modules/` (`mod_data.cpp`, `mod_math.cpp`, `mod_image.cpp`, `mod_font.cpp`, `mod_filesystem.cpp`, `mod_timer.cpp`, `mod_system.cpp`, `mod_event.cpp`, `mod_window.cpp`, `mod_keyboard.cpp`, `mod_mouse.cpp`, `mod_joystick.cpp`, `mod_touch.cpp`, `mod_sound.cpp`, `mod_audio.cpp`, `mod_video.cpp`, `mod_physics.cpp`, `mod_thread.cpp`, `mod_enet.cpp`, `mod_graphics.cpp`, plus graphics helper files).
- Because Node-API is ABI-stable and the headers are read from the project-local `node_modules/node-api-headers` and `node_modules/node-addon-api` directories, the build uses **zero global `~/.node-gyp` cache**: no `node-gyp` install step, no header download, and no global cache. On Windows, the Node-API import library is generated from `node_api.def` using MSVC's `lib.exe`.

### 3. TypeScript runtime layer (`packages/love/src/`)

The JavaScript/TypeScript layer ports LÖVE's boot and helper scripts and adds Node.js integration:

- `boot.ts` — boot/init sequence, configuration loading, module opening, window creation, `main` module import, and the cooperative libuv frame loop.
- `callbacks.ts` — ports of LÖVE's `callbacks.lua`, including the default `love.run` and `love.errorhandler`.
- `arg.ts` — port of `arg.lua` (CLI option and game argument parsing).
- `loader.ts` — PhysFS-backed Node module loader hooks (`registerHooks`) that resolve relative `.ts`/`.js`/`.json` imports and love aliases from disk folders and `.love` archives.
- `nogame.ts` / `nogame_assets.ts` — the 1:1 LÖVE 11.5 Duckloon No Game screen port.
- `wrappers/` — TypeScript wrappers for shaders (`graphicsShader.ts`), video (`graphicsVideo.ts`), and threads (`thread.ts`).
- `compat/` — LuaSocket (`socket.ts`) and Lua 5.3 UTF-8 (`utf8.ts`) compatibility shims; `enet.ts` exposes the bundled ENet module as `love/enet`.
- `packager/` — self-contained build pipeline (config resolution, ZIP archiver, icon conversion, Node SEA generation, macOS/Windows/Linux packaging, and cached cross-target downloads).
- `cli.ts` — the `love-js` CLI (`run`, `pack`, `build`, `--lite`, version/help).

`packages/love/types/` contains the strict TypeScript declarations for all 19 engine modules plus `enet`, `socket`, and `utf8`. `packages/cli/` provides the `@love-js/cli` package and `love-js` binary.

### Runtime module loading

When the runtime is imported (`packages/love/src/index.ts` or compiled `dist/index.js`), it loads the native addon in this order:

1. `LOVE_JS_ADDON_PATH` environment variable, if set.
2. Local build at `build/liblove_node.node` (relative to the repository/package root).
3. Prebuilt platform package `@love-js/native-<platform>-<arch>` from `optionalDependencies`.
4. Otherwise it throws an actionable error listing the supported 64-bit platforms.

The CLI (`packages/love/bin/love-js.mjs`, or `@love-js/cli`) prefers compiled `packages/love/dist/` when it exists, otherwise it runs the TypeScript sources in `packages/love/src/` directly on Node 22+.

## Prerequisites

- **Node.js 22+** (package `engines` requires `>=22.6.0`; Node 22.18+ recommended for default TypeScript type stripping).
- **CMake 3.15 or newer** and a C++17 compiler.
- Platform libraries listed below (SDL2, FreeType, OpenAL Soft, Ogg/Vorbis/Theora, ModPlug, mpg123, OpenGL, and zlib on Windows).
- `npm install` at the repository root installs the build/test tooling: `node-addon-api`, `node-api-headers`, `typescript`, and `vitest`.

All platforms share these top-level npm scripts:

```bash
npm run configure:native   # cmake -S native -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
npm run build:native       # cmake --build build --parallel
npm run build              # configure:native + build:native
npm run build:js           # compile packages/love/src/**/*.ts -> packages/love/dist/**/*.js
npm run typecheck          # tsc -p tsconfig.json
npm test                   # vitest run --dir tests --testTimeout=30000
```

## macOS (Homebrew)

```bash
brew install cmake sdl2 freetype openal-soft libogg libvorbis theora libmodplug mpg123 pkg-config
npm install
npm run build
npm run typecheck
npm test
```

Notes:

- Xcode Command Line Tools (`xcode-select --install`) provide the C/C++/Objective-C toolchain.
- The CMake configuration automatically prefers Homebrew's **`openal-soft`** over Apple's deprecated OpenAL framework and adds the Homebrew prefixes (`/opt/homebrew`, `/usr/local`, and their `opt/openal-soft` paths) to the search path.
- The addon links with `-undefined dynamic_lookup` on macOS, as required for Node-API addons.

## Linux (Ubuntu / Debian)

```bash
sudo apt-get update
sudo apt-get install -y \
  build-essential cmake pkg-config \
  libsdl2-dev libfreetype-dev libopenal-dev \
  libogg-dev libvorbis-dev libtheora-dev \
  libmodplug-dev libmpg123-dev libgl1-mesa-dev
npm install
npm run build
npm run typecheck
npm test
```

CI additionally installs `xvfb`, `file`, and `patchelf` to run headless tests and package Linux release artifacts:

```bash
sudo apt-get install -y xvfb file patchelf
```

## Windows (MSVC + vcpkg)

Install dependencies with [vcpkg](https://vcpkg.io/) for x64:

```powershell
vcpkg install sdl2 freetype openal-soft libogg libvorbis libtheora libmodplug mpg123 zlib
npm install
cmake -S native -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake" -A x64
cmake --build build --config RelWithDebInfo --parallel
```

On Windows the addon also links the required system libraries explicitly (`opengl32`, `winmm`, `ws2_32`, `dwmapi`), and generates the Node-API import library from the bundled `node_api.def` with MSVC's `lib.exe`.

::: warning Upstream MSVC guard
Upstream LÖVE's `CMakeLists.txt` still contains a guard that rejects plain MSVC builds without `MEGA`. The vcpkg toolchain supplies the dependencies above, but if your configuration hits that upstream guard, use the upstream megasource route or a MinGW-w64 CMake generator. Node-API headers remain project-local (`node_modules/node-api-headers` + `node_modules/node-addon-api`), so this path also needs no global `~/.node-gyp` cache.
:::

## Typecheck, `build:js`, and the test suite

From the repository root after `npm install` and `npm run build`:

```bash
npm run typecheck   # strict TypeScript check across all 19 module declarations & examples
npm run build:js    # compile the runtime to packages/love/dist/*.js for npm / dist usage
npm test            # runs the full Vitest suite (41 tests)
```

### `npm run typecheck`

Runs `tsc -p tsconfig.json` with:

- `target: ES2022`, `module: NodeNext`, `moduleResolution: NodeNext`, `strict: true`, `noEmit: true`, `skipLibCheck: false`, `allowImportingTsExtensions: true`.
- Path mappings for `love`, `love/enet`, `love/socket`, `love/utf8` and the `@love-js/love` equivalents pointing at `packages/love/types/*.d.ts`.
- Includes `packages/love/types/**/*.d.ts` and `examples/**/*.ts`, so every module declaration and example game is strictly checked.

### `npm run build:js`

Runs `node scripts/build-js.mjs`, which:

- Compiles every TypeScript file under `packages/love/src/` to plain ESM JavaScript under `packages/love/dist/` (skipping `nogame.custom.ts`).
- Rewrites relative `.ts` import specifiers to `.js` so `@love-js/love` works seamlessly under `node_modules` on Node.js 22+.
- Is what npm publishing uses for the compiled runtime; the packager also copies `dist/` instead of `src/` when it exists.

::: tip CLI preference for `dist/`
Both `packages/love/bin/love-js.mjs` and the native packager prefer `packages/love/dist/` when `dist/index.js` exists. After changing runtime TypeScript files, rerun `npm run build:js` so the CLI/native builds pick up your changes — or delete `packages/love/dist/` while developing to execute the TypeScript sources directly.
:::

### `npm test` (Vitest)

Runs `vitest run --dir tests --testTimeout=30000`. The test phases cover the engine modules, data and graphics, physics and audio, `.love` archives and packaging, worker threads and shared channels, GC churn, config/target resolution, icon generation, and a real native SEA executable run.

On a **normal desktop session** (macOS, Windows, or Linux with a display):

```bash
npm test
```

On **headless Linux** (CI containers), run inside a virtual X display and disable the OpenAL audio driver so SDL2/OpenGL and audio initialization work without hardware:

```bash
ALSOFT_DRIVERS=null xvfb-run -a npm test
```

The same environment is used by the GitHub Actions workflow (`ALSOFT_DRIVERS: "null"` with `xvfb-run -a npm test`). `ALSOFT_DRIVERS=null` makes OpenAL Soft use its null backend, so no audio device is required; `xvfb-run -a` starts a temporary X server for window/OpenGL tests.

To run a single test file:

```bash
npx vitest run tests/phase6.test.ts
```

## Dual licensing and attribution

love-js is an **altered source version of LÖVE 11.5** and is **not** the original LÖVE software.

| Part | License | Copyright | License file |
| --- | --- | --- | --- |
| love-js additions and modifications — including `native/`, `packages/`, `examples/`, `tests/`, `docs/`, `.github/workflows/`, `src/common/ScriptRef.h`, and all changes to upstream LÖVE files | **MIT License** | Copyright (c) 2026 SneakyAnimeow | `LICENSE-MIT` |
| Upstream LÖVE 11.5 C++ engine code | **zlib License** | Copyright (c) 2006-2024 LOVE Development Team | `license.txt` (includes upstream and third-party notices for ENet, FreeType, SDL2, OpenAL, Box2D, PhysFS, and others) |

- The root `package.json` declares `"license": "MIT AND Zlib"`.
- By using, modifying, or distributing love-js, you **must preserve both license notices** and clearly mark altered source versions as such.
- When redistributing binaries or source derived from love-js, keep `LICENSE-MIT` and `license.txt` alongside the distribution (the release archives do this automatically).

## Related guides

- [Getting Started](/guide/getting-started) — install via npm and run your first game.
- [Migrating from Lua](/guide/migrating-from-lua) — porting LÖVE 11.5 Lua games to TypeScript.
- [Packaging](/guide/packaging) — build `.love` archives, self-contained native apps, and lightweight bundles.
- [Hot Reload](/guide/hot-reload) — fast iteration while developing.
- [API Reference](/api/) — generated module API documentation.
