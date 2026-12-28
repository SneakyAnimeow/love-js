# Callbacks & Lifecycle

A love-js game runs the same core callbacks as LÖVE 11.5: `love.load`, `love.update(dt)`, `love.draw()`, `love.quit()`, plus all input, window, joystick, touch, thread, and error callbacks.

There are two supported styles for defining callbacks in the top-level `main.ts` / `main.js` module:

1. **Named ESM exports** — `export function update(dt: number) { ... }`
2. **Classic global assignment** — `love.update = (dt) => { ... }`

Both styles can be mixed freely.

## Style A: Named ESM exports

Named exports are convenient because TypeScript infers the callback signatures from the `love` types and no import is needed for the callback itself:

```ts
import love from "@love-js/love";

export async function load(): Promise<void> {
  love.graphics.setNewFont(18);
}

export function update(dt: number): void {
  // game logic
}

export function draw(): void {
  love.graphics.print("Hello love-js!", 16, 16);
}

export function keypressed(key: string): void {
  if (key === "escape") love.event.quit(0);
}
```

When `main` is imported, love-js installs the following named exports onto `love` **only when the corresponding `love.*` callback is not already defined**:

`load`, `update`, `draw`, `quit`, `keypressed`, `keyreleased`, `textinput`, `mousepressed`, `mousereleased`, `mousemoved`, `wheelmoved`, `resize`, `focus`, `visible`.

All other callbacks listed below (`textedited`, `joystick*`, `gamepad*`, `touch*`, `mousefocus`, `directorydropped`, `filedropped`, `threaderror`, `errorhandler`, `lowmemory`, `displayrotated`) are assigned with Style B (`love.callbackName = ...`).

## Style B: Classic global `love` callbacks

`love` is exposed as a global AND as the default export of `love`, so classic LÖVE-style assignments work directly. Assigned callbacks take precedence over same-named ESM exports:

```ts
import love from "@love-js/love";

love.load = async () => {
  love.graphics.setNewFont(18);
};

love.update = (dt: number) => {
  // game logic
};

love.draw = () => {
  love.graphics.print("Hello from the classic style!", 16, 16);
};

love.keypressed = (key: string) => {
  if (key === "escape") love.event.quit(0);
};
```

The global is also available without an import, but importing `love` gives you TypeScript types and explicit dependencies.

## Lifecycle walkthrough

The runtime follows LÖVE's boot sequence, with a cooperative Node.js frame loop.

### 1. Boot and init

When you run `npx love-js <game>` (or start a native build):

1. The filesystem module mounts the game folder or `.love` archive and sets up the module loader.
2. If no game path or programmatic callbacks exist, the LÖVE 11.5 No Game screen is installed.
3. `conf.ts` / `conf.js` is imported and `conf(t)` is called with the default configuration.
4. Enabled modules are opened in LÖVE order, then the window is created using the configuration.
5. The save identity is applied, and `main.ts` / `main.js` is imported. Named ESM callbacks are installed.

If the game folder contains neither `main.ts`/`main.js` nor `conf.ts`/`conf.js` (and no programmatic callbacks were defined before boot), love-js reports `"No code to run"` with a hint to place `main.ts` or `main.js` at the top level.

### 2. `love.load(arg, unfilteredArg)`

Called once after the window and modules exist, **before the first frame**.

- `arg` — the game arguments parsed by `love.arg.parseGameArguments` (CLI options and the game path removed).
- `unfilteredArg` — the raw argument list passed to the runtime.

Unlike LÖVE's blocking loop, **`love.load` may be `async`**. The default `love.run` awaits it before the first frame, so you can load files, fetch data, or initialize workers with `await`. The timer is stepped after `load` finishes, so loading time is not counted in the first frame's `dt`.

```ts
export async function load(
  arg: string[],
  unfilteredArg: string[]
): Promise<void> {
  console.log("Game arguments:", arg);
  love.graphics.setNewFont(18);
}
```

### 3. `love.update(dt)`

Called every frame with the elapsed time in seconds since the previous frame. Keep it synchronous and fast.

### 4. `love.draw()`

Called every frame after `update`, only when the graphics module is active (`love.graphics.isActive()`). The default `love.run` resets the graphics transform, clears the screen with the background color, calls `love.draw()`, and then calls `love.graphics.present()`.

### 5. `love.quit()`

Called when a `quit` event is processed. This is your chance to save data or clean up timers and watchers.

- Return `false` or nothing (`void`) to allow the game to quit.
- Return `true` to **cancel** the quit and keep the game running.

```ts
export function quit(): boolean {
  saveProgress();
  return false; // allow the process to exit
}
```

The quit event carries the exit code (`love.event.quit(code)`); when quitting is not cancelled, that code becomes the process exit code. Returning `"restart"` from a custom step function respawns the process with the same arguments.

### 6. Errors and the error handler

If a callback throws, the error is passed to `love.errorhandler` (with `love.errhand` accepted as an alias). The default handler prints the error, switches to an 800×600 error window, and draws the classic blue LÖVE error screen with the message. **Esc** quits and **Ctrl+C / Cmd+C** copies the full error text to the clipboard.

A custom `errorhandler` receives the error and may return a step function (invoked each frame, returning a number or `"restart"` to exit, or `undefined` to keep displaying) or `undefined` to exit immediately:

```ts
love.errorhandler = (msg: unknown) => {
  console.error("Game crashed:", msg);
  // Returning undefined exits with code 1; return a step function to keep a window alive.
  return undefined;
};
```

## Complete callback reference

The **Named export** column shows whether `export function name(...)` in `main.ts` is installed automatically. Every callback can be assigned via `love.name = ...`, including those marked "No".

### Lifecycle

| Callback | Signature | Named export | Notes |
| --- | --- | --- | --- |
| `load` | `(arg: string[], unfilteredArg: string[]) => void` or `Promise<void>` | Yes | Awaited before the first frame; supports `async`. |
| `update` | `(dt: number) => void` | Yes | Called every frame with delta time in seconds. Not awaited. |
| `draw` | `() => void` | Yes | Called after `update` when graphics is active. |
| `quit` | `() => boolean` or `void` | Yes | Return `true` to cancel quitting. |

### Keyboard and text

| Callback | Signature | Named export | Notes |
| --- | --- | --- | --- |
| `keypressed` | `(key: string, scancode: string, isrepeat: boolean) => void` | Yes | `key` uses LÖVE key constants such as `"escape"`, `"space"`, `"a"`, `"left"`. |
| `keyreleased` | `(key: string, scancode: string) => void` | Yes | Fired when a key is released. |
| `textinput` | `(text: string) => void` | Yes | Printable text input (respects `love.keyboard.setTextInput`). |
| `textedited` | `(text: string, start: number, length: number) => void` | No | Text composition/edit events from IMEs. Assign via `love.textedited`. |

### Mouse and pointer

| Callback | Signature | Named export | Notes |
| --- | --- | --- | --- |
| `mousepressed` | `(x: number, y: number, button: number, istouch: boolean, presses: number) => void` | Yes | `button` is 1 (left), 2 (right), 3 (middle), etc. |
| `mousereleased` | `(x: number, y: number, button: number, istouch: boolean, presses: number) => void` | Yes | Fired on button release. |
| `mousemoved` | `(x: number, y: number, dx: number, dy: number, istouch: boolean) => void` | Yes | `dx`/`dy` are relative motion. |
| `wheelmoved` | `(x: number, y: number) => void` | Yes | Mouse wheel scrolling delta. |
| `mousefocus` | `(focused: boolean) => void` | No | Called when the mouse enters or leaves the window. Assign via `love.mousefocus`. |

### Window, display, and drag-and-drop

| Callback | Signature | Named export | Notes |
| --- | --- | --- | --- |
| `resize` | `(w: number, h: number) => void` | Yes | Window resized to `w`×`h`. |
| `focus` | `(focused: boolean) => void` | Yes | Window gained or lost keyboard focus. |
| `visible` | `(visible: boolean) => void` | Yes | Window shown or hidden. |
| `directorydropped` | `(dir: string) => void` | No | A folder was dropped onto the window. |
| `filedropped` | `(file: DroppedFile) => void` | No | A file was dropped onto the window. Use `file:getFilename()`, `file:read()`, etc. |
| `lowmemory` | `() => void` | No | Memory pressure notification. |
| `displayrotated` | `(index: number, orientation: string) => void` | No | Display orientation changed. |
| `quit` | `() => boolean` or `void` | Yes | Sent by `love.event.quit` or the window close button. |

### Joystick and gamepad

| Callback | Signature | Named export | Notes |
| --- | --- | --- | --- |
| `joystickadded` | `(joystick: Joystick) => void` | No | A joystick was connected. |
| `joystickremoved` | `(joystick: Joystick) => void` | No | A joystick was disconnected. |
| `joystickpressed` | `(joystick: Joystick, button: number) => void` | No | Raw joystick button pressed. |
| `joystickreleased` | `(joystick: Joystick, button: number) => void` | No | Raw joystick button released. |
| `joystickaxis` | `(joystick: Joystick, axis: number, value: number) => void` | No | Axis moved; indices are LÖVE's 1-based axis numbers. |
| `joystickhat` | `(joystick: Joystick, hat: number, direction: string) => void` | No | Hat direction is `"c"`, `"u"`, `"r"`, `"d"`, `"l"`, `"ru"`, `"rd"`, `"ld"`, or `"lu"`. |
| `gamepadpressed` | `(joystick: Joystick, button: string) => void` | No | Gamepad button by name, e.g. `"a"`, `"b"`, `"start"`. |
| `gamepadreleased` | `(joystick: Joystick, button: string) => void` | No | Gamepad button released. |
| `gamepadaxis` | `(joystick: Joystick, axis: string, value: number) => void` | No | Gamepad axis by name, e.g. `"leftx"`, `"triggerright"`. |

### Touch

| Callback | Signature | Named export | Notes |
| --- | --- | --- | --- |
| `touchpressed` | `(id: number, x: number, y: number, dx: number, dy: number, pressure: number) => void` | No | Touch contact started. |
| `touchreleased` | `(id: number, x: number, y: number, dx: number, dy: number, pressure: number) => void` | No | Touch contact ended. |
| `touchmoved` | `(id: number, x: number, y: number, dx: number, dy: number, pressure: number) => void` | No | Touch contact moved. |

### Threads and errors

| Callback | Signature | Named export | Notes |
| --- | --- | --- | --- |
| `threaderror` | `(thread: LoveThread, errorstr: string) => void` | No | Sent when a `love.thread` worker throws. **The default implementation throws an Error**, so override it (with `love.threaderror = ...`) if you want to handle worker failures gracefully. |
| `errorhandler` | `(msg: unknown) => StepFn` or `undefined` | No | Handles uncaught errors from the main loop. `love.errhand` is accepted as an alias. Assign via `love.errorhandler`. |
| `run` | `() => Promise<StepFn>` | No | Replaces the entire frame loop. See [Customizing `love.run`](#customizing-love-run). |

## Async and the Node.js event loop {#async-and-the-node-js-event-loop}

love-js replaces LÖVE's blocking sleep-based loop with a **cooperative libuv frame loop**. Between frames, the runtime yields to Node's event loop:

- With vsync enabled (and no error screen active), the next frame is scheduled with `setImmediate(...)`.
- With vsync disabled, the next frame is scheduled with `setTimeout(..., 1)`.
- While the error handler is active, the next frame is scheduled every `100` ms.
- `love.load` is awaited before the loop starts, and `love.run` is awaited (it may be `async`).

This means ordinary Node.js asynchronous work runs alongside 60 FPS rendering without blocking:

- `await` inside `async love.load()` (and inside async helpers you start)
- `setTimeout` / `setInterval`
- `fetch` and `node:http` / `node:net` / `node:dgram`
- `fs/promises` and other `node:*` built-ins
- WebSockets (Node 22 provides a global `WebSocket`)
- `worker_threads` (which power `love.thread`)
- npm packages and native Node addons

```ts
import love from "@love-js/love";

let status = "loading...";
let latestMessage = "";

export async function load(): Promise<void> {
  try {
    const res = await fetch("https://example.com/hello.txt");
    status = await res.text();
  } catch (err) {
    status = `offline: ${String(err)}`;
  }

  // A Node timer fires while the game continues to render at 60 FPS.
  setTimeout(() => {
    status = "timer fired while the game loop kept rendering";
  }, 500);

  const ws = new WebSocket("wss://example.com/feed");
  ws.addEventListener("message", (event) => {
    latestMessage = String(event.data);
  });
}

export function update(dt: number): void {
  // Keep this synchronous and fast.
}

export function draw(): void {
  love.graphics.print(status, 16, 16);
  if (latestMessage) {
    love.graphics.print(`message: ${latestMessage}`, 16, 42);
  }
}
```

::: tip Keep the main thread free
- Keep `update` and `draw` synchronous and fast.
- Do **not** block the main thread with long loops, synchronous I/O, `love.timer.sleep()`, or `Atomics.wait()`.
- To delay in game code, use `await new Promise((resolve) => setTimeout(resolve, ms))` inside async functions, or accumulate `dt` in `update`.
- Async callbacks can safely call LÖVE APIs, but rendering still happens in `draw` during the frame loop.
- For heavy work, use `love.thread` workers and prefer `thread.waitAsync()` over `thread.wait()` on the main thread.
:::

Callbacks other than `load` are invoked synchronously by the frame loop; if you make `update` or `draw` `async`, its returned Promise is not awaited. Use async functions for fire-and-forget work that updates state later, not for per-frame synchronization.

## Customizing `love.run` {#customizing-love-run}

`love.run` owns the main loop. In love-js it has the type:

```ts
run?: () => Promise<() => number | string | undefined>;
```

The runtime calls `love.run()` once after initialization and awaits the result. `love.run` is therefore allowed to be `async` and perform asynchronous setup before resolving. It **must return a step function**; love-js calls that step function once per libuv tick. The scheduler (outside your code) yields to the event loop between ticks, so do not write an infinite `while` loop inside `love.run` — return a step function instead.

What the step function returns:

- `undefined` — continue to the next frame.
- A `number` — finish the loop and exit with that process exit code.
- `"restart"` — the runtime respawns a fresh process with the same arguments and waits for it.

A minimal custom `love.run` that mirrors the default behavior:

```ts
import love from "@love-js/love";

love.run = async () => {
  if (love.load) {
    await love.load(love.arg.parseGameArguments(process.argv.slice(2)), process.argv.slice(2));
  }

  // Don't include load time in the first frame's dt.
  if (love.timer) love.timer.step();

  let dt = 0;

  return function step(): number | string | undefined {
    if (love.event) {
      love.event.pump();
      for (const [name, a, b, c, d, e, f] of love.event.poll()) {
        if (name === "quit") {
          if (!love.quit || !love.quit()) {
            return typeof a === "number" ? a : 0;
          }
        }
        love.handlers[name](a, b, c, d, e, f);
      }
    }

    if (love.timer) dt = love.timer.step();
    if (love.update) love.update(dt);

    if (love.graphics && love.graphics.isActive()) {
      love.graphics.origin();
      love.graphics.clear(...love.graphics.getBackgroundColor());
      if (love.draw) love.draw();
      love.graphics.present();
    }

    return undefined;
  };
};
```

A customized loop with async setup and delta-time clamping:

```ts
import love from "@love-js/love";

love.run = async () => {
  // Async work finishes before the first frame.
  const config = await fetch("https://example.com/settings.json")
    .then((res) => res.json())
    .catch(() => ({ title: "Offline Game" }));

  love.window.setTitle(config.title);
  love.graphics.setNewFont(16);
  if (love.load) await love.load([], process.argv.slice(2));

  return function step(): number | string | undefined {
    love.event.pump();
    for (const [name, a, b, c, d, e, f] of love.event.poll()) {
      if (name === "quit") {
        if (!love.quit || !love.quit()) return typeof a === "number" ? a : 0;
      }
      love.handlers[name](a, b, c, d, e, f);
    }

    // Clamp dt so a long pause does not teleport physics objects.
    const dt = Math.min(love.timer.step(), 1 / 15);
    if (love.update) love.update(dt);

    if (love.graphics.isActive()) {
      love.graphics.origin();
      love.graphics.clear(...love.graphics.getBackgroundColor());
      if (love.draw) love.draw();
      love.graphics.present();
    }

    return undefined;
  };
};
```

::: warning No blocking loop
Putting `while (true) { ... }` inside `love.run` would starve libuv: timers, `fetch`, filesystem promises, WebSockets, and `worker_threads` messages would never run. Always return the step function and let the runtime's cooperative scheduler drive it.
:::

If you only need per-frame ordering tweaks, keep the default `love.run` and adapt `love.update` / `love.draw` instead.
