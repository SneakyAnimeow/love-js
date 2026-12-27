# Packaging & Distribution

love-js offers three ways to package a game, depending on whether you want a tiny portable archive, a standalone app that players can double-click without Node.js, or a simple development bundle.

| Mode | Command | Player needs Node.js? | What you get | Best for |
| --- | --- | --- | --- | --- |
| `.love` ZIP archive | `npx love-js pack src/ my-game.love` | Yes (Node.js 22+ and a way to run love-js, such as the CLI) | A standard ZIP archive containing your game files | Small downloads, sharing source, running with the love-js CLI |
| Self-contained native build | `npx love-js build` | **No** | A Node.js SEA executable with the game archive, runtime, and native addon embedded | Shipping finished games to players |
| Lightweight bundle | `npx love-js build src/ dist/ --lite` | Yes (Node.js 22+) | `.love` archive, native addon, runtime, and `run.mjs` launcher | Quick distribution or CI artifacts for machines that already have Node.js |

A game folder must contain **`main.ts` or `main.js` at its top level** for packing and building. `conf.ts` / `conf.js` is optional.

## 1. `.love` ZIP archives

`love-js pack` packages a game folder into a `.love` ZIP archive:

```bash
npx love-js pack src/ my-game.love
```

- Syntax: `love-js pack <gameDir> [output.love]`.
- If `output.love` is omitted, the archive is written to the current directory as `<folderName>.love` (so `src/` becomes `src.love`).
- The game directory must exist and contain `main.ts` or `main.js` at the top level; the CLI reports an error otherwise. An existing output file is replaced.

Run an archive directly:

```bash
npx love-js my-game.love
```

### How packing works

The archiver is **pure JavaScript**, built on Node's `node:zlib` (deflate) with its own ZIP writer — no system `zip` tool is needed, so it behaves identically on Windows, macOS, and Linux.

- Entries are written with UTF-8 filenames and paths sorted deterministically.
- Directories and files named `node_modules`, `.git`, `.DS_Store`, or `dist` are excluded automatically, as are any `*.love` files.
- Files that do not compress smaller are stored uncompressed; compressed entries use deflate.
- ZIP64 is not supported: archives with more than 65,535 files throw an error.
- Because `node_modules` is excluded, keep any runtime npm dependencies bundled into your game or otherwise self-contained if the archive must be portable. The PhysFS module loader resolves relative imports inside the archive and delegates bare npm/`node:*` specifiers to Node's normal resolver relative to the game's source directory.

`.love` is the same ZIP container format LÖVE uses and is mounted through PhysFS by love-js. The contents are TypeScript/JavaScript, so they are run by love-js (not the Lua LÖVE runtime). Players running a `.love` archive need Node.js 22.18+ (22.6+ minimum) and the love-js runtime/CLI installed; for players without Node.js, use a [self-contained native build](#2-self-contained-native-builds).

## 2. Self-contained native builds

```bash
npx love-js build
```

`love-js build` produces a **standalone native executable** containing:

- A Node.js runtime with a Single Executable Application (SEA) blob embedded,
- Your packed `game.love` archive,
- The love-js TypeScript runtime,
- The native `liblove_node.node` addon and its shared libraries/DLLs.

Players **do not need Node.js installed**. The embedded bootstrap locates the application payload relative to the executable (macOS `Contents/Resources/app`, folder `resources/`, or Linux AppImage `usr/lib/love-js`), sets `LOVE_JS_ADDON_PATH` to `native/liblove_node.node`, imports the bundled runtime, and calls `love.bootAndRun(["--fused", "<appDir>/game.love", ...args])`. The `--fused` flag marks the game as fused (`love.filesystem.isFused()` returns `true`), and extra command-line arguments are forwarded to the game.

```bash
# Build for the current host using package.json / love-js.config.json / src/
npx love-js build

# Explicit game folder and output directory
npx love-js build ./my-game ./dist

# Cross-platform targets (repeatable or comma-separated)
npx love-js build ./my-game --target darwin-arm64,linux-x64,win32-x64
npx love-js build ./my-game --target all --name "My Game" --version 1.2.3
```

If the game folder is omitted, it is resolved from:

1. `love-js.config.json` `"entry"`,
2. `package.json` `"lovejs".entry`,
3. `src/` when it contains `main.ts` or `main.js`,
4. otherwise the current directory.

When the entry folder is named `src`, the default application name comes from the **project folder** (the parent of `src/`), not `"src"`.

### Build configuration: `package.json` `"lovejs"` and `love-js.config.json`

Build defaults can live in `package.json` under `"lovejs"` or in a dedicated `love-js.config.json` file:

```json
{
  "name": "my-game",
  "version": "1.0.0",
  "author": "My Studio",
  "lovejs": {
    "name": "My Game",
    "executable": "my-game",
    "identifier": "com.example.mygame",
    "version": "1.2.3",
    "author": "My Studio",
    "copyright": "Copyright (c) 2026 My Studio",
    "icon": "assets/icon.png",
    "entry": "src",
    "outDir": "dist",
    "console": false,
    "targets": ["host"],
    "codesignIdentity": "-",
    "appImage": false,
    "nodeVersion": "22.18.0"
  }
}
```

Or as `love-js.config.json`:

```json
{
  "name": "My Game",
  "executable": "my-game",
  "identifier": "com.example.mygame",
  "version": "1.2.3",
  "author": "My Studio",
  "copyright": "Copyright (c) 2026 My Studio",
  "icon": "assets/icon.png",
  "entry": "src",
  "outDir": "dist",
  "console": false,
  "targets": "darwin-arm64,win32-x64,linux-x64",
  "codesignIdentity": "-",
  "appImage": false,
  "nodeVersion": "22.18.0"
}
```

**Precedence:** CLI flags override `love-js.config.json`, which overrides `package.json` `"lovejs"`, which overrides top-level `package.json` fields (`name`, `version`, `author`), which override built-in defaults. Configuration files are searched for in the current working directory (and the parent directory of an explicitly passed game folder); a `package.json` containing a `"lovejs"` object is preferred over one without it.

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `name` | `string` | `package.json` `name` if present, otherwise the entry folder basename, or `"My Game"` | Application display name. When the entry folder is `src`, the parent project folder name is used instead of `"src"`. Used for the macOS `<name>.app` bundle, Windows version strings, and Linux desktop entry. |
| `executable` | `string` | Sanitized `name` | Executable/base file name. Lowercased; runs of characters outside `a-z`, `0-9`, `_`, `-` become `-`; leading/trailing `-` trimmed; falls back to `"game"`. Example: `"My Cool Game!!"` becomes `"my-cool-game"`. |
| `identifier` | `string` | `com.lovejs.<executable>` | macOS `CFBundleIdentifier` / application identifier. |
| `version` | `string` | `package.json` version, or `"1.0.0"` | Application version. Used in `Info.plist` and the Windows `VersionInfo` resource. |
| `author` | `string` | `package.json` `author` (string or `.name`), or `"Unknown"` | Author metadata. |
| `copyright` | `string` | `Copyright (c) <year> <author>` | Copyright metadata (Windows `LegalCopyright`). |
| `icon` | `string` | none | Path to an icon source (`.png`, `.jpg`, `.icns`, or `.ico`). Resolved relative to the config file that declares it (or the current directory when passed with `--icon`). |
| `entry` | `string` | `src/` if it has `main.ts`/`main.js`, otherwise the current directory | Game folder containing `main.ts` or `main.js`. Resolved relative to the config file that declares it. |
| `outDir` | `string` | `dist/<executable>` | Output directory. Config values are resolved relative to the config file's directory; the CLI value is resolved relative to the current directory. |
| `console` | `boolean` | `false` | Windows only: `false` patches the executable with the GUI subsystem (no console window); `true` keeps the console subsystem. Also controls `Terminal=` in the Linux `.desktop` entry. |
| `targets` | `string` or `string[]` | `["host"]` | Target platforms. Accepts comma-separated strings and/or arrays; tokens are `darwin-arm64`, `darwin-x64`, `win32-x64`, `win32-arm64`, `linux-x64`, `linux-arm64`, plus the aliases `host`, `current`, and `all`. Duplicates are removed and order is preserved. |
| `codesignIdentity` | `string` | none (uses `"-"` ad-hoc signing) | macOS `codesign` identity, such as a Developer ID. Only used when building on a macOS host. |
| `appImage` | `boolean` | `false` | Build an AppImage on Linux hosts using `appimagetool` from `PATH`. Ignored with a message on non-Linux hosts. |
| `nodeVersion` | `string` | Current `process.version` | Node.js runtime version to embed. A leading `v` is added if missing (for example `22.18.0` becomes `v22.18.0`). |
| `npmScope` | `string` | `@love-js` | Advanced: npm scope used to locate/download prebuilt native packages named `<npmScope>/native-<target>`. |

Relative `icon` and `entry` paths are resolved against the directory containing the declaring config file (`love-js.config.json` or `package.json`); `outDir` from a config file is also resolved against that directory.

### Build CLI flags

All options accepted by `love-js build`:

| Flag | Value | Description |
| --- | --- | --- |
| `-t`, `--target` | target list | Target platforms. Repeatable (`--target darwin-arm64 --target linux-x64`) or comma-separated (`--target linux-x64,win32-x64`). Valid targets: `darwin-arm64`, `darwin-x64`, `win32-x64`, `win32-arm64`, `linux-x64`, `linux-arm64`, `host`, `all`. Default: `host`. |
| `--name` | string | Application display name. |
| `--executable` | string | Executable file name (sanitized). |
| `--identifier` | string | macOS bundle identifier / application id. |
| `--version` | string | Application version. Note: because `build` owns its flag parsing, `love-js build --version 1.2.3` sets the app version; bare `love-js --version` prints the CLI version. |
| `--author` | string | Author metadata. |
| `--copyright` | string | Copyright metadata. |
| `--icon` | path | Source icon (`.png`, `.jpg`, `.icns`, `.ico`), resolved relative to the current directory. |
| `--console` | boolean | Keep a console window (Windows console subsystem). |
| `--no-console` | boolean | Hide the console window (Windows GUI subsystem, the default). |
| `--codesign-identity` | string | macOS `codesign` identity. Default: ad-hoc `"-"`. |
| `--appimage` | boolean | Build an AppImage on Linux hosts (requires `appimagetool` on `PATH`). |
| `--node-version` | string | Node.js runtime version to embed/download. Default: the current Node version. |
| `-o`, `--out` | directory | Output directory. Default: `dist/<executable>`. |
| `--lite` | boolean | Build the lightweight bundle (`.love` archive + native addon + runtime + `run.mjs` launcher). |
| `-h`, `--help` | — | Show the build help text. |

Positional arguments are `[gameDir] [outDir]`; if both a positional output directory and `-o`/`--out` are given, `--out` wins. A `--` token ends option parsing and treats the remaining arguments as positionals. Boolean flags (`--console`, `--no-console`, `--appimage`, `--lite`) also accept inline values such as `--console=false`, `--lite=true`, `--appimage=yes`, or `--console=off`. Unknown build flags cause an error and print usage.

### Automatic icon conversion

Point `--icon` or the `"icon"` config key at a **single raster image** — PNG, JPEG, BMP, or TGA (any image love-js's image backend can decode; a square PNG is recommended). love-js converts it automatically in pure native code on any host platform — no ImageMagick, `iconutil`, or external tools:

1. The source image is decoded to RGBA.
2. It is resized with an area-average filter to 16, 32, 48, 64, 128, 256, 512, and 1024 pixels square.
3. Every size is encoded as PNG.
4. Platform outputs are generated:
   - **macOS `.icns`** — a real ICNS container with PNG chunks (`icp4` 16, `icp5` 32, `icp6` 64, `ic07` 128, `ic08` 256, `ic09` 512, `ic10` 1024), written as `Contents/Resources/AppIcon.icns` and referenced from `Info.plist` via `CFBundleIconFile`.
   - **Windows `.ico`** — a multi-image ICO containing PNG entries for 16, 32, 48, 64, 128, and 256 pixels, embedded into the executable's icon resources with `resedit`.
   - **Linux PNG** — the 512×512 PNG is written as `icon.png` beside the executable and used by the `.desktop` file and AppImage.

Prebuilt **`.icns`** and **`.ico`** files are also accepted and passed through verbatim. Note that a prebuilt `.icns` only supplies the macOS icon and a prebuilt `.ico` only supplies the Windows icon; to get all platform icons from one file, supply a PNG or JPEG.

::: tip Window icon vs bundle icon
The packager icon is the operating-system application/bundle/executable icon. To set the icon shown in the window title bar and taskbar at runtime, use `t.window.icon` in `conf.ts` (see [Configuration](/guide/config)).
:::

### Per-platform output structure

Every build writes into `outDir` (default `dist/<executable>`), inside a per-target folder named `<executable>-<target>`. For example, `--name "My Game" --executable my-game` with targets `darwin-arm64` and `win32-x64` produces `dist/my-game/my-game-darwin-arm64/` and `dist/my-game/my-game-win32-x64/`.

#### macOS (`darwin-arm64`, `darwin-x64`)

```text
dist/my-game/
└── my-game-darwin-arm64/
    └── My Game.app/
        ├── Contents/
        │   ├── Info.plist
        │   ├── MacOS/
        │   │   └── my-game              # SEA executable
        │   └── Resources/
        │       ├── AppIcon.icns         # when an icon is supplied
        │       └── app/
        │           ├── game.love
        │           ├── love/
        │           │   ├── package.json
        │           │   └── dist/...     # or src/... if no compiled dist exists
        │           └── native/
        │               ├── liblove_node.node
        │               ├── libs/...
        │               └── *.dylib      # bundled shared libraries
```

- `Info.plist` includes `CFBundleName` and `CFBundleDisplayName` (`name`), `CFBundleIdentifier` (`identifier`), `CFBundleExecutable` (`executable`), `CFBundleVersion` and `CFBundleShortVersionString` (`version`), `CFBundlePackageType` `APPL`, `LSMinimumSystemVersion` `15.0`, `NSHighResolutionCapable` `true`, and `CFBundleIconFile` `AppIcon` when an icon exists.
- On a **macOS host**, each nested `.node`/`.dylib`/`.so` binary is signed with `codesign`, then the executable, then the entire `.app` bundle. The default identity is ad-hoc `"-"`; pass a Developer ID with `--codesign-identity` for distribution.
- On a **non-macOS host**, signing is skipped with a log message and the bundle is written unsigned (you must sign/notarize it on a Mac before distribution).

#### Windows (`win32-x64`, `win32-arm64`)

```text
dist/my-game/
└── my-game-win32-x64/
    ├── my-game.exe                      # SEA executable, patched PE resources
    └── resources/
        ├── game.love
        ├── love/
        │   ├── package.json
        │   └── dist/...                 # or src/...
        └── native/
            ├── liblove_node.node
            ├── libs/...
            └── *.dll                    # runtime DLLs
```

- The copied Node `node.exe` is patched with `resedit` **before** the SEA blob is injected.
- The executable's `VersionInfo` resource is populated: `FileDescription` and `ProductName` from `name`, `CompanyName` from `author` (falling back to `name`), `FileVersion` and `ProductVersion` from `version`, `LegalCopyright` from `copyright`, `OriginalFilename` as `<executable>.exe`, and `InternalName` as the executable name. The numeric file/product version is parsed as `major.minor.patch` and written as four parts with revision `0`.
- The PE optional-header subsystem is set to **Windows GUI** (`2`) when `console` is false (the default), hiding a console window for players, or **Windows console** (`3`) when `--console` / `console: true` is used.
- The supplied icon is embedded as icon resource group `1` (language `1033`).
- Distribute the whole target folder as a ZIP; there is no installer generated.

#### Linux (`linux-x64`, `linux-arm64`)

```text
dist/my-game/
└── my-game-linux-x64/
    ├── my-game                          # SEA executable (mode 755)
    ├── my-game.desktop
    ├── icon.png                         # 512px PNG when an icon is supplied
    └── resources/
        ├── game.love
        ├── love/
        │   ├── package.json
        │   └── dist/...                 # or src/...
        └── native/
            ├── liblove_node.node
            ├── libs/...
            └── *.so*                    # shared libraries
```

- The generated `.desktop` entry contains `Type=Application`, `Name=` the display name, `Exec=` the executable, `Icon=icon.png`, `Terminal=true` when `console` is enabled (otherwise `false`), and `Categories=Game;`.
- The portable folder can be tarred or zipped and run directly from the extracted directory.

With `--appimage` / `"appImage": true` on a **Linux host** that has `appimagetool` on `PATH`, love-js also assembles an AppDir with `AppRun`, `usr/bin/<executable>`, `usr/lib/love-js/` (containing `game.love`, `love/`, and `native/`), the `.desktop` entry, and `icon.png` (or a 1×1 transparent fallback PNG if no icon was supplied), then runs `appimagetool` to create `<executable>-x86_64.AppImage` or `<executable>-aarch64.AppImage` inside the target folder. If the first invocation fails (for example due to missing FUSE), it retries with `--appimage-extract-and-run`. If `appimagetool` is missing, or the host is not Linux, love-js logs a message and keeps the portable folder.

### Cross-platform packaging from one machine

Every target directory can be built from a single host machine:

```bash
# macOS + Windows + Linux from a macOS machine
npx love-js build src/ dist/my-game \
  --target darwin-arm64,darwin-x64,win32-x64,linux-x64 \
  --name "My Game" \
  --executable my-game \
  --identifier com.example.mygame \
  --version 1.2.3 \
  --author "My Studio" \
  --icon assets/icon.png

# All six supported targets
npx love-js build src/ dist/my-game --target all
```

How target assets are resolved:

- **Node.js runtime:** For the host target using the current Node version, the current `process.execPath` is reused. Otherwise love-js downloads the official archive from `https://nodejs.org/dist/<version>/node-<version>-<os>-<arch>.tar.gz` (`.zip` on Windows), extracts the `node` / `node.exe` binary, and caches it.
- **Native addon:** For the host target, love-js checks (in order) `LOVE_JS_ADDON_PATH` (file or directory), the repo's local `build/liblove_node.node`, and an installed `@love-js/native-<target>` package. For non-host targets (or when no host addon is found) it fetches npm metadata for `<npmScope>/native-<target>@<version>` (falling back to the `latest` tag if that version is not published), downloads the tarball, and caches it.
- **Caching:** Downloaded runtimes and native packages are cached so repeat builds and multi-target builds do not re-download:

| Environment | Cache root |
| --- | --- |
| `LOVE_JS_CACHE_DIR` set | The directory named by the variable |
| `XDG_CACHE_HOME` set | `$XDG_CACHE_HOME/love-js` |
| macOS (default) | `~/Library/Caches/love-js` |
| Windows (default) | `%LOCALAPPDATA%\love-js` |
| Linux (default) | `~/.cache/love-js` |

Cached assets are stored under `node/<vX.Y.Z>/<target>/node` (`node.exe` on Windows) and `native/<loveVersion>/<target>/liblove_node.node`, with temporary downloads under `tmp/`.

::: warning Cross-platform limitations
- First-time builds for non-host targets require network access to nodejs.org and the npm registry (or an existing cache / `LOVE_JS_CACHE_DIR`).
- macOS code signing only runs on a macOS host; macOS apps cross-built elsewhere are unsigned.
- AppImage generation only runs on a Linux host with `appimagetool`; cross-built Linux outputs remain portable folders.
- Windows PE patching (icon, version info, GUI/console subsystem) uses the pure-JS `resedit` library and works from any host.
:::

## 3. Lightweight bundles

For a small bundle that keeps using a locally installed Node.js runtime, pass `--lite`:

```bash
npx love-js build src/ dist/ --lite
```

This writes directly into the given output directory (if omitted, the default is `dist/<gameFolderName>`):

```text
dist/
├── src.love                 # archive named after the game folder basename
├── run.mjs                  # executable ESM launcher
├── build/
│   ├── liblove_node.node
│   ├── libs/...             # when present
│   └── *.dll                # Windows runtime DLLs when present
└── packages/
    └── love/
        ├── package.json
        └── dist/...         # or src/... if no compiled dist exists
```

- The game archive is named after the game folder's basename, so `src/` produces `src.love`. Passing a folder with the desired name (for example `npx love-js build my-game dist/ --lite`) gives a nicer archive name.
- The native addon is copied from `LOVE_JS_ADDON_PATH` (if set), the local `build/liblove_node.node`, or the installed `@love-js/native-<platform>-<arch>` package.
- The runtime is copied from `packages/love/dist` when present (installed npm packages), otherwise from `packages/love/src`.
- `run.mjs` is marked executable and imports `packages/love/<dist or src>/index` then calls `love.bootAndRun([archive, ...process.argv.slice(2)])`, forwarding the exit code.

Run it with any Node.js 22+ installation:

```bash
node dist/run.mjs
# or, because run.mjs has a node shebang and executable permissions:
./dist/run.mjs
```

Players need Node.js 22.18+ (22.6+ minimum) on the target machine; the bundle itself is fully self-contained apart from Node.js. Use a full native build when players should not need Node.js at all.

## Related guides

- [Getting Started](/guide/getting-started) — project structure and running games.
- [Configuration](/guide/config) — runtime `conf.ts` options such as `t.window.icon` and `t.identity`.
- [Hot Reload](/guide/hot-reload) — development workflow before packaging.
- [Building from Source](/guide/building-from-source) — how to build the native addon locally if you are not using prebuilt npm packages.
