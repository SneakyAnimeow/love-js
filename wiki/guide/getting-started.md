# Getting Started

**love-js 11.5** (npm package `@love-js/love` `11.5.0`) runs the original LÖVE 11.5 C++ engine on **Node.js** with **TypeScript/JavaScript** game code instead of Lua. All 19 engine modules are available with LÖVE 11.5 semantics, and you get the Node.js ecosystem (async/await, `fetch`, timers, `worker_threads`, npm packages) alongside the classic 60 FPS game loop.

This guide takes you from an empty folder to a running game.

## Requirements

- **Node.js 22.6.0 or newer** (minimum; declared in the package `engines` field).
- **Node.js 22.18 or newer recommended** — TypeScript game files run out of the box with no experimental flag, and the built-in `--watch-path` dev workflow works smoothly.
- A **64-bit** operating system: macOS, Windows, or Linux.
- Prebuilt native binaries are installed automatically for your platform, so **no compiler, CMake, or system libraries are needed** to use love-js.

::: tip Supported platforms
Only 64-bit desktop platforms are supported. 32-bit targets and mobile platforms (iOS and Android) are out of scope.
:::

| Platform | Target identifier | Prebuilt binary |
| --- | --- | --- |
| macOS (Apple Silicon) | `darwin-arm64` | Yes |
| macOS (Intel) | `darwin-x64` | Yes |
| Windows x64 | `win32-x64` | Yes |
| Windows ARM64 | `win32-arm64` | Yes |
| Linux x64 | `linux-x64` | Yes |
| Linux ARM64 | `linux-arm64` | Yes |

## Quick Start

Create a new project folder and install the package:

```bash
mkdir my-game
cd my-game
npm init -y
npm install @love-js/love
npm install --save-dev typescript
```

The TypeScript install is optional but recommended for IDE autocomplete and type checking.

A love-js game is a folder containing:

- `conf.ts` (or `conf.js`) — optional configuration for title, window, modules, etc.
- `main.ts` (or `main.js`) — required entry point at the **top level** of the game folder (or `.love` archive).

We will keep both files in a `src/` folder so the project root can hold `package.json` and `tsconfig.json`.

```text
my-game/
├── package.json
├── tsconfig.json
└── src/
    ├── conf.ts
    └── main.ts
```

### Recommended `tsconfig.json`

Inside a game, love-js resolves the `love` module (and `love/enet`, `love/socket`, `love/utf8`) through its PhysFS loader. For the editor to see the full LÖVE API — all 19 modules plus the compatibility shims — map the module names to the bundled declaration files in `node_modules/@love-js/love/types/`:

```json
{
  "compilerOptions": {
    "target": "ES2022",
    "module": "NodeNext",
    "moduleResolution": "NodeNext",
    "strict": true,
    "noEmit": true,
    "allowImportingTsExtensions": true,
    "skipLibCheck": true,
    "baseUrl": ".",
    "paths": {
      "love": ["./node_modules/@love-js/love/types/love.d.ts"],
      "love/enet": ["./node_modules/@love-js/love/types/enet.d.ts"],
      "love/socket": ["./node_modules/@love-js/love/types/socket.d.ts"],
      "love/utf8": ["./node_modules/@love-js/love/types/utf8.d.ts"],
      "@love-js/love": ["./node_modules/@love-js/love/types/love.d.ts"],
      "@love-js/love/enet": ["./node_modules/@love-js/love/types/enet.d.ts"],
      "@love-js/love/socket": ["./node_modules/@love-js/love/types/socket.d.ts"],
      "@love-js/love/utf8": ["./node_modules/@love-js/love/types/utf8.d.ts"]
    }
  },
  "include": ["src/**/*.ts"]
}
```

`love.d.ts` pulls in the full type surface for all engine modules (`data`, `filesystem`, `timer`, `system`, `event`, `window`, `keyboard`, `mouse`, `joystick`, `touch`, `sound`, `audio`, `image`, `video`, `font`, `graphics`, `math`, `physics`, `thread`), while the `enet`, `socket`, and `utf8` declaration files cover the bundled compatibility modules.

You can type-check at any time with:

```bash
npx tsc --noEmit
```

::: tip Imports
Inside game files loaded by the PhysFS loader, use:

```ts
import love from "love";
```

The loader also maps `@love-js/love` to the same runtime, so `import love from "@love-js/love"` works too. Use the `love` alias in game code and the `paths` mapping above keeps your editor happy.
:::

### Create `src/conf.ts`

`conf.ts` exports a `conf(t: LoveConfig)` function. It is called once before modules and the window are created:

```ts
import type { LoveConfig } from "love";

export function conf(t: LoveConfig): void {
  t.title = "My First love-js Game";
  t.window!.width = 960;
  t.window!.height = 540;
  t.window!.resizable = true;
  t.window!.vsync = 1;
}
```

Because `t.window` is typed as `LoveWindowConfig | null` (setting it to `null` skips window creation), use the non-null assertion `t.window!` or assign a whole new window object. See [Configuration](/guide/config) for every available field.

### Create `src/main.ts`

Named ESM exports such as `load`, `update`, `draw`, and `keypressed` are installed as LÖVE callbacks automatically. This example draws text and a rotating shape and moves a player around with the keyboard:

```ts
import love from "love";

const player = { x: 480, y: 270, speed: 240 };
let angle = 0;

export async function load(): Promise<void> {
  love.graphics.setBackgroundColor(0.08, 0.1, 0.16, 1);
  love.graphics.setNewFont(18);
}

export function update(dt: number): void {
  let dx = 0;
  let dy = 0;

  if (love.keyboard.isDown("left", "a")) dx -= 1;
  if (love.keyboard.isDown("right", "d")) dx += 1;
  if (love.keyboard.isDown("up", "w")) dy -= 1;
  if (love.keyboard.isDown("down", "s")) dy += 1;

  if (dx !== 0 || dy !== 0) {
    const length = Math.hypot(dx, dy);
    player.x += (dx / length) * player.speed * dt;
    player.y += (dy / length) * player.speed * dt;
  }

  angle += dt;
}

export function draw(): void {
  const [w, h] = love.graphics.getDimensions();

  // Rotating square in the center of the window.
  love.graphics.push();
  love.graphics.translate(w / 2, h / 2);
  love.graphics.rotate(angle);
  love.graphics.setColor(0.25, 0.78, 0.96, 1);
  love.graphics.rectangle("fill", -60, -60, 120, 120, 12, 12);
  love.graphics.pop();

  // Player circle moved by the keyboard.
  love.graphics.setColor(1, 0.85, 0.3, 1);
  love.graphics.circle("fill", player.x, player.y, 18);

  // HUD text.
  love.graphics.setColor(1, 1, 1, 1);
  love.graphics.print("Move with WASD or arrow keys", 16, 16);
  love.graphics.print(`FPS: ${love.timer.getFPS()}`, 16, 42);
}

export function keypressed(key: string): void {
  if (key === "escape") love.event.quit(0);
}
```

The classic LÖVE style (`love.load = ...`, `love.update = ...`, `love.draw = ...`) also works. See [Callbacks](/guide/callbacks) for the full lifecycle and every supported event.

### Run the game

From the project root:

```bash
npx love-js src/
```

You should see a 960×540 window with the rotating square, a yellow player circle you can move with WASD or the arrow keys, and HUD text showing the FPS. Press **Esc** to quit.

You can also run `.love` archives:

```bash
npx love-js my-game.love
```

and pass arguments through to the game after the game path or `--`:

```bash
npx love-js src/ -- --fullscreen
```

### The No Game screen

Run `npx love-js` with no arguments to launch love-js's 1:1 port of the classic LÖVE 11.5 **Duckloon No Game screen** — a bouncing, physics-driven duck with the familiar LÖVE logo and version text. It is the same original No Game screen ported from `love/src/scripts/nogame.lua`.

```bash
npx love-js
```

Useful CLI commands:

```bash
npx love-js --version        # love-js 11.5 (Mysterious Mysteries) [Node.js v22.x.x]
npx love-js --help           # usage, pack/build commands and build options
npx love-js pack src/ my-game.love
npx love-js build src/ dist/
```

## Next steps

- [Callbacks](/guide/callbacks) — the full lifecycle, named exports vs classic global callbacks, every input/window callback, and async Node.js integration.
- [Configuration](/guide/config) — annotated `conf.ts`, every window option, all 18 toggleable modules, and defaults.
- [Hot Reload](/guide/hot-reload) — auto-restart on save and true in-window live reload that preserves game state.
- [Packaging](/guide/packaging) — `.love` archives, self-contained native apps for macOS/Windows/Linux, and lightweight bundles.
- [Migrating from Lua](/guide/migrating-from-lua) — practical porting guide for existing LÖVE 11.5 games.
- [Building from Source](/guide/building-from-source) — architecture, native build prerequisites, tests, and licensing.
- [API Reference](/api/) — module-by-module API documentation.
