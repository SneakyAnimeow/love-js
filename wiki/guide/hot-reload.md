# Hot Reload & Development Workflow

love-js is a Node.js runtime, which gives you two complementary ways to iterate quickly without rebuilding or repackaging:

1. **Auto-restart on save** — zero dependencies, uses Node 22's built-in file watcher. Fast to set up; restarts the process (the window closes and reopens, state is lost).
2. **True in-window live hot-reload** — keeps the SDL2 window open, preserves game state, and shows an in-window red error screen if a reload fails. Uses `node:fs` + cache-busted dynamic `import()`.

Both work with TypeScript source files on Node.js 22.18+ (22.6+ requires the experimental type-stripping flag).

## Option 1: Zero-dependency auto-restart on save

Node 22 ships a built-in watch mode. Point it at your `src/` directory and run the love-js CLI:

```json
{
  "scripts": {
    "dev": "node --watch-path=src --watch-preserve-output ./node_modules/@love-js/love/bin/love-js.mjs src/"
  }
}
```

Then run:

```bash
npm run dev
```

How it works:

- `--watch-path=src` tells Node to watch the entire `src/` directory (recursively) and restart the process when any file changes.
- `--watch-preserve-output` keeps previous terminal output instead of clearing the console on every restart, so you can see errors that led to the restart.
- `./node_modules/@love-js/love/bin/love-js.mjs src/` is the same CLI entry point you get from `npx love-js src/`.

::: warning Platform note and TypeScript note
- Node's `--watch-path` flag is documented as supported on **macOS and Windows only**; on Linux it throws `ERR_FEATURE_UNAVAILABLE_ON_PLATFORM`. On Linux, use [Option 2](#option-2-true-in-window-hot-reload) or an external watcher such as `nodemon`.
- On Node.js 22.6–22.17, add `--experimental-strip-types` before the script path (or set `NODE_OPTIONS=--experimental-strip-types`) so `.ts` game files run. Node.js 22.18+ enables type stripping by default.
- To also watch folders outside `src/` (such as a top-level `assets/` directory), repeat the flag: `--watch-path=src --watch-path=assets`.
:::

Because auto-restart spawns a fresh process, it works for **every** file, including `conf.ts` and shared modules, and it handles syntax errors cleanly: fix the file, save again, and Node restarts. The trade-off is that each save closes and recreates the window, losing all in-memory game state.

## Option 2: True in-window hot-reload

This setup keeps one love-js process and one SDL2 window alive for the whole session. A tiny stable host (`src/main.ts`) watches `src/game.ts` with `node:fs`, re-imports it with a cache-busting query string, and forwards LÖVE callbacks to the newest module. Game state is stored on `globalThis` so it survives reloads, and any import/runtime error is caught and drawn as a red error screen inside the window until you fix and save the file.

::: tip Extra dev dependency for type checking
This example imports `node:fs`, `node:path`, `node:url`, and uses `process`/`globalThis`. The runtime needs no extra package, but if you run `tsc --noEmit` on this code, install Node's type definitions:

```bash
npm install --save-dev @types/node
```
:::

### `src/main.ts` — stable host, watcher, and error screen

```ts
import love from "@love-js/love";
import { existsSync, statSync, watch } from "node:fs";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";

type GameModule = Record<string, ((...args: any[]) => any) | undefined>;

const sourceDir = resolve(love.filesystem.getSource());
const isFolderGame = existsSync(sourceDir) && statSync(sourceDir).isDirectory();
const entryPath = join(sourceDir, "game.ts");
const entryUrl = pathToFileURL(entryPath).href;

let current: GameModule = {};
let lastError: unknown = null;
let generation = 0;
let watcher: ReturnType<typeof watch> | null = null;
let reloadTimer: ReturnType<typeof setTimeout> | null = null;

// Import game.ts from disk with a cache-busting query so Node treats each save
// as a brand-new ES module. For packaged .love archives, fall back to the
// normal PhysFS-relative import (no live reload in archives).
async function importGame(): Promise<GameModule> {
  if (isFolderGame) {
    const url = `${entryUrl}?v=${++generation}`;
    return (await import(url)) as GameModule;
  }
  return (await import("./game.ts")) as GameModule;
}

async function reloadGame(): Promise<void> {
  try {
    const next = await importGame();
    // Run the new module's setup first; if it throws, keep the previous module.
    next.load?.();
    current.dispose?.();
    current = next;
    lastError = null;
    console.log(`[hot-reload] loaded game.ts (generation ${generation})`);
  } catch (err) {
    lastError = err;
    console.error("[hot-reload] failed to load game.ts:", err);
  }
}

function scheduleReload(): void {
  if (reloadTimer) clearTimeout(reloadTimer);
  reloadTimer = setTimeout(() => {
    reloadTimer = null;
    void reloadGame();
  }, 80);
}

function drawErrorScreen(err: unknown): void {
  const [w, h] = love.graphics.getDimensions();
  const message = err instanceof Error ? (err.stack ?? err.message) : String(err);

  love.graphics.setColor(0.45, 0.05, 0.05, 1);
  love.graphics.rectangle("fill", 0, 0, w, h);
  love.graphics.setColor(1, 1, 1, 1);
  love.graphics.printf(
    `Hot-reload error - fix src/game.ts and save to recover\n\n${message}`,
    16,
    16,
    w - 32
  );
}

export async function load(): Promise<void> {
  love.graphics.setBackgroundColor(0.06, 0.08, 0.12, 1);
  love.graphics.setNewFont(18);

  if (isFolderGame) {
    try {
      watcher = watch(sourceDir, { recursive: true }, () => scheduleReload());
      console.log(`[hot-reload] watching ${sourceDir}`);
    } catch (err) {
      console.error("[hot-reload] fs.watch unavailable:", err);
    }
  }

  await reloadGame();
}

export function update(dt: number): void {
  if (lastError) return;
  try {
    current.update?.(dt);
  } catch (err) {
    lastError = err;
    console.error("[hot-reload] runtime error in update:", err);
  }
}

export function draw(): void {
  if (lastError) {
    drawErrorScreen(lastError);
    return;
  }
  try {
    current.draw?.();
  } catch (err) {
    lastError = err;
    console.error("[hot-reload] runtime error in draw:", err);
    drawErrorScreen(lastError);
  }
}

export function mousepressed(
  x: number,
  y: number,
  button: number,
  istouch: boolean,
  presses: number
): void {
  if (lastError) return;
  try {
    current.mousepressed?.(x, y, button, istouch, presses);
  } catch (err) {
    lastError = err;
    console.error("[hot-reload] runtime error in mousepressed:", err);
  }
}

export function keypressed(
  key: string,
  scancode: string,
  isrepeat: boolean
): void {
  if (lastError) {
    if (key === "escape") love.event.quit(0);
    return;
  }
  try {
    current.keypressed?.(key, scancode, isrepeat);
  } catch (err) {
    lastError = err;
    console.error("[hot-reload] runtime error in keypressed:", err);
  }
}

export function quit(): boolean {
  if (reloadTimer) clearTimeout(reloadTimer);
  watcher?.close();
  watcher = null;
  current.dispose?.();
  current = {};
  return false;
}
```

### `src/game.ts` — reloadable game module

```ts
import love from "@love-js/love";

interface GameState {
  angle: number;
  clicks: number;
}

const host = globalThis as typeof globalThis & {
  __hotReloadState?: GameState;
};

// Stored on globalThis so state survives module reloads.
const state: GameState = (host.__hotReloadState ??= {
  angle: 0,
  clicks: 0,
});

// Module-local state resets each time the module is re-imported.
let spacePresses = 0;

export function load(): void {
  console.log("[game.ts] loaded; preserved clicks =", state.clicks);
}

export function update(dt: number): void {
  state.angle += dt;
}

export function draw(): void {
  const [w, h] = love.graphics.getDimensions();

  love.graphics.push();
  love.graphics.translate(w / 2, h / 2);
  love.graphics.rotate(state.angle);
  love.graphics.setColor(0.25, 0.78, 0.96, 1);
  love.graphics.rectangle("fill", -70, -70, 140, 140, 14, 14);
  love.graphics.pop();

  love.graphics.setColor(1, 1, 1, 1);
  love.graphics.print("Edit src/game.ts and save to hot-reload.", 16, 16);
  love.graphics.print(`Clicks preserved across reloads: ${state.clicks}`, 16, 44);
  love.graphics.print(`Module-local counter: ${spacePresses}`, 16, 72);
}

export function mousepressed(): void {
  state.clicks += 1;
}

export function keypressed(key: string): void {
  if (key === "space") {
    spacePresses += 1;
  }
  if (key === "escape") {
    love.event.quit(0);
  }
}

export function dispose(): void {
  // Release native objects created by this module here (images, fonts, sources).
}
```

Run it the same way as any game:

```bash
npx love-js src/
```

What happens when you iterate:

- Click in the window a few times to raise the preserved click count, then edit anything in `src/game.ts` and save. The module is re-imported with a new `?v=N` query, the red screen clears, and the click counter continues where it left off.
- Introduce a syntax error or throw in `load()`/`update()`/`draw()`: the window stays open and shows the **red error screen** with the stack trace. Fix the file and save — the next successful reload restores your game.
- Changes to `conf.ts` (window size, vsync, modules) are applied at boot only, so they still need a restart. Changes to `main.ts` itself are not reloaded by Option 2; keep fast-changing logic in `game.ts` (or use Option 1).

## Practical tips

### Importing love inside `file://` dynamic imports

The `"love"` alias is resolved by love-js's **PhysFS module loader hook**, which only applies when the importing module's URL is a `lovefs://` URL (or is loaded through `main.ts`). A hot-reloaded module loaded from a `file://` URL such as `file:///.../src/game.ts?v=2` is outside PhysFS, so Node cannot resolve the bare specifier `"love"`.

Use the npm package name inside hot-reloaded modules:

```ts
// src/game.ts (loaded via file:// dynamic import)
import love from "@love-js/love";
```

`@love-js/love` resolves through your project's `node_modules` to the same runtime singleton, including its native addon. The same applies to compatibility modules:

```ts
import enet from "@love-js/love/enet";
import socket from "@love-js/love/socket";
import utf8 from "@love-js/love/utf8";
```

The `tsconfig.json` from [Getting Started](/guide/getting-started) maps both `love` and `@love-js/love` (and their submodules) to the same declarations, so editor autocomplete works for either import style.

### Cache-busting covers only the top-level module

`import(`${entryUrl}?v=${generation}`)` gives `game.ts` a fresh module identity on every reload, but its **relative imports do not get the query string**. A module imported as `./helper.ts` inside `game.ts` resolves to the same cached URL on disk and will not re-run when `helper.ts` changes. Options:

- Keep the reloadable logic in `game.ts`.
- Or give helper imports a cache-busted dynamic import of their own (an async `load()` can `await import("./helper.ts?v=" + generation)` and re-export/assign what you need).
- Use [Option 1](#option-1-zero-dependency-auto-restart-on-save) for multi-file refactors where losing state is acceptable.

Also note that relative imports inside a `file://` module resolve against the real filesystem, not PhysFS. That is fine for development against a game folder, which is why the example checks `isFolderGame` and falls back to a normal PhysFS import for packaged games.

### Handling asset reloads cleanly

Always load assets through `love.filesystem` paths (`"assets/player.png"`), never with `import.meta.url` or `node:fs`, because PhysFS virtualizes game assets (and the same code works in `.love` archives).

Create native resources after the module is imported and release the old ones in `dispose()`. The host code calls `next.load()` **before** `current.dispose()`, so a broken asset keeps the previous working module alive and shows the red error screen instead of crashing:

```ts
import love from "@love-js/love";

let playerImage: ReturnType<typeof love.graphics.newImage> | null = null;

export function load(): void {
  // Re-created from disk on every hot reload.
  playerImage = love.graphics.newImage("assets/player.png");
}

export function dispose(): void {
  // Free the old native Image (also fine to let GC collect it).
  playerImage?.release();
  playerImage = null;
}

export function draw(): void {
  if (playerImage) {
    love.graphics.draw(playerImage, 32, 32);
  }
}
```

Because the watcher uses `watch(sourceDir, { recursive: true })`, editing an image inside `src/assets/` triggers the same reload flow. If your assets live outside `src/`, add a second `watch(...)` call for that folder or keep them under `src/`.

### Other good practices

- Put long-lived state on `globalThis` or in `main.ts` (the stable host); variables declared at the top level of `game.ts` are recreated on every reload.
- Add wrappers in `main.ts` for whichever additional callbacks your game uses. Named ESM exports cover `load`, `update`, `draw`, `quit`, `keypressed`, `keyreleased`, `textinput`, `mousepressed`, `mousereleased`, `mousemoved`, `wheelmoved`, `resize`, `focus`, and `visible`; for callbacks like `gamepadpressed`, `textedited`, or `touchmoved`, assign a forwarding function to `love.callbackName` (see [Callbacks](/guide/callbacks)).
- Remove or bypass the hot-reload host for release builds — or keep it, since packaged builds skip the watcher and simply import `game.ts` through PhysFS.
- Debounce watcher events (the example waits 80 ms) because editors often emit multiple changes per save (write, rename, metadata).
