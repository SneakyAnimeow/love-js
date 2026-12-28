# Configuration

Every love-js game can include an optional **`conf.ts`** (or **`conf.js`**) at the top level of the game folder or `.love` archive. If it is absent, love-js uses the standard LÖVE defaults.

`conf.ts` exports a function named `conf` that receives a mutable configuration object typed as `LoveConfig`:

```ts
import type { LoveConfig } from "@love-js/love";

export function conf(t: LoveConfig): void {
  t.title = "My Game";
  t.window!.width = 800;
  t.window!.height = 600;
}
```

The JavaScript equivalent works too:

```js
export function conf(t) {
  t.title = "My Game";
  t.window.width = 800;
  t.window.height = 600;
}
```

`conf(t)` runs **before** the engine modules are opened and before the window is created. Only mutate `t` inside it — do not call `love.graphics` or other module APIs there, because most modules do not exist yet.

::: tip Nullable `t.window`
`LoveConfig.window` is typed as `LoveWindowConfig | null` so you can set `t.window = null` to skip window creation entirely (for example in headless tools or tests). When mutating individual properties, use `t.window!.width = ...` or assign a complete new window object, as shown below.
:::

## Complete annotated `conf.ts`

This example sets every top-level, window, module, and audio option:

```ts
import type { LoveConfig } from "@love-js/love";

export function conf(t: LoveConfig): void {
  // ---------------------------------------------------------------------------
  // Top-level metadata and engine options
  // ---------------------------------------------------------------------------
  t.title = "My Game";
  t.version = "11.5"; // defaults to love._version ("11.5")
  t.console = false; // LÖVE parity flag; packaging uses its own console option
  t.identity = "my_game"; // save directory identity (false derives one automatically)
  t.appendidentity = false;
  t.externalstorage = false; // Android save-storage flag (no effect on desktop)
  t.accelerometerjoystick = true; // LÖVE parity flag (mobile setting)
  t.gammacorrect = false;

  // ---------------------------------------------------------------------------
  // Window — all 20 options
  // ---------------------------------------------------------------------------
  t.window = {
    title: "My Game", // optional; falls back to t.title
    icon: "assets/icon.png", // PhysFS image path, or null for no icon
    width: 800,
    height: 600,
    x: null, // null lets the window manager / centering choose the position
    y: null,
    minwidth: 1,
    minheight: 1,
    fullscreen: false,
    fullscreentype: "desktop", // "desktop" or "exclusive"
    display: 1,
    vsync: 1, // 1 = on, 0 = off (boolean also accepted)
    msaa: 0,
    stencil: true, // optional; omit for the engine default
    depth: false, // optional; number of bits or boolean; omit for the engine default
    borderless: false,
    resizable: true,
    centered: true,
    highdpi: false,
    usedpiscale: true,
  };

  // ---------------------------------------------------------------------------
  // Modules — all 18 toggleable engine modules (set any to false to disable)
  // ---------------------------------------------------------------------------
  t.modules = {
    audio: true,
    data: true,
    event: true,
    font: true,
    graphics: true,
    image: true,
    joystick: true,
    keyboard: true,
    math: true,
    mouse: true,
    physics: true,
    sound: true,
    system: true,
    thread: true,
    timer: true,
    touch: true,
    video: true,
    window: true,
  };

  // ---------------------------------------------------------------------------
  // Audio
  // ---------------------------------------------------------------------------
  t.audio = {
    mixwithsystem: true,
    mic: false,
  };
}
```

## Top-level configuration reference

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `title` | `string` | `"Untitled"` | Default window title. `t.window.title` overrides it when set. |
| `version` | `string` | `love._version` (`"11.5"`) | Game version metadata for LÖVE parity. |
| `window` | window object or `null` | full default window object | Window settings (see the next table). Set to `null` to skip window creation. |
| `modules` | object of booleans | all 18 `true` | Enables or disables engine modules before they are opened (see the modules table). |
| `audio` | object | `{ mixwithsystem: true, mic: false }` | Audio settings (see the audio table). |
| `console` | `boolean` | `false` | Windows console preference for LÖVE parity. Packaging has its own `console` setting in [Packaging](/guide/packaging). |
| `identity` | `string` or `false` | `false` | Save directory name used by `love.filesystem`. When `false`, love-js derives an identity from the game folder or archive name (leading dots stripped, extension removed, remaining dots replaced with underscores; falls back to `"lovegame"`). |
| `appendidentity` | `boolean` | `false` | Passed as the append flag to `love.filesystem.setIdentity`. |
| `externalstorage` | `boolean` | `false` | Passed to `love.filesystem._setAndroidSaveExternal`; Android save-storage option with no effect on desktop. |
| `accelerometerjoystick` | `boolean` | `true` | LÖVE parity option for using a mobile accelerometer as a joystick; no desktop effect. |
| `gammacorrect` | `boolean` | `false` | Applied through `love._setGammaCorrect` when the native runtime provides it. |

## Window options reference (`t.window`)

There are 20 window fields in `LoveWindowConfig`:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `title` | `string` or `undefined` | `undefined` | Window title override. When omitted, `t.title` is used. |
| `icon` | `string` or `null` or `undefined` | `undefined` | PhysFS path to a window icon image. Loaded with `love.image.newImageData` (requires the `image` module). `null` means no icon. |
| `width` | `number` | `800` | Window width in pixels. |
| `height` | `number` | `600` | Window height in pixels. |
| `x` | `number` or `null` | `null` | Initial window X position; `null` lets the window manager or centering choose it. |
| `y` | `number` or `null` | `null` | Initial window Y position; `null` lets the window manager or centering choose it. |
| `minwidth` | `number` | `1` | Minimum window width. |
| `minheight` | `number` | `1` | Minimum window height. |
| `fullscreen` | `boolean` | `false` | Start in fullscreen mode. |
| `fullscreentype` | `"desktop"` or `"exclusive"` | `"desktop"` | Fullscreen mode to use when `fullscreen` is enabled. |
| `display` | `number` | `1` | Display monitor index (LÖVE uses 1-based display indices). |
| `vsync` | `number` or `boolean` | `1` | Vertical sync. `1` enables it, `0` disables it; a boolean is also accepted. |
| `msaa` | `number` | `0` | Multisampling antialiasing samples (0 disables MSAA). |
| `stencil` | `boolean` or `undefined` | `undefined` | Whether to request a stencil buffer. Omitted by default, letting the engine choose; set explicitly for a stencil buffer. |
| `depth` | `number` or `boolean` or `undefined` | `undefined` | Depth buffer bits (or boolean). Omitted by default, letting the engine choose. |
| `borderless` | `boolean` | `false` | Create a borderless window. |
| `resizable` | `boolean` | `false` | Allow the window to be resized by the user. |
| `centered` | `boolean` | `true` | Center the window on the selected display. |
| `highdpi` | `boolean` | `false` | Request high-DPI mode on Retina/high-DPI displays. |
| `usedpiscale` | `boolean` | `true` | Automatically scale coordinates by the display's DPI scale factor. |

::: note
`vsync` also controls how the runtime schedules frames between libuv ticks: when the window is open and vsync is enabled (nonzero), frames are scheduled with `setImmediate`, otherwise with a 1 ms `setTimeout`. See [Callbacks](/guide/callbacks#async-and-the-node-js-event-loop).
:::

## Modules reference (`t.modules`)

`t.modules` contains **18 toggleable modules**. Every module defaults to `true`; set a key to `false` to prevent it from being opened during boot, which saves startup work and memory. Do not call a disabled module's APIs.

| Module | Default | Disabled effect |
| --- | --- | --- |
| `audio` | `true` | No `love.audio` module (playback, effects, recording). |
| `data` | `true` | No `love.data` helpers (`ByteData`, hashing, compression, `pack`/`unpack`). |
| `event` | `true` | No `love.event` queue; the default loop skips event pumping. |
| `font` | `true` | No `love.font` rasterizers, BMFont, or font module helpers. |
| `graphics` | `true` | No rendering; the default loop skips `love.draw()` and present. |
| `image` | `true` | No `love.image` image/pixel data loaders and encoders. |
| `joystick` | `true` | No joystick/gamepad enumeration, events, or vibration. |
| `keyboard` | `true` | No `love.keyboard` key state/text input APIs. |
| `math` | `true` | No `love.math` random generators, transforms, Bézier curves, triangulation, noise. |
| `mouse` | `true` | No `love.mouse` cursor and position APIs. |
| `physics` | `true` | No `love.physics` Box2D worlds, bodies, shapes, joints. |
| `sound` | `true` | No `love.sound` `SoundData`/`Decoder` decoding. |
| `system` | `true` | No `love.system` clipboard, OS queries, power, openURL, vibration. |
| `thread` | `true` | No `love.thread` channels or `worker_threads`-backed threads. |
| `timer` | `true` | No `love.timer` step/sleep/FPS/time helpers; the default loop runs with `dt = 0`. |
| `touch` | `true` | No `love.touch` touch-device queries and callbacks. |
| `video` | `true` | No `love.video` Ogg Theora streams. |
| `window` | `true` | No SDL2 window creation or `love.window` APIs. |

::: tip Modules outside `t.modules`
- `love.filesystem` is always enabled during boot (the game itself is loaded through it) and is not toggleable.
- `@love-js/love/enet`, `@love-js/love/socket`, and `@love-js/love/utf8` are compatibility modules you import directly (`import enet from "@love-js/love/enet"`, etc.). They are not controlled by `t.modules`; importing `@love-js/love/enet` opens the bundled ENet module.
- If you disable `graphics` or `window`, make sure your callbacks do not call those APIs without checking they exist.
:::

## Audio reference (`t.audio`)

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `mixwithsystem` | `boolean` | `true` | Passed to `love.audio.setMixWithSystem`; controls whether game audio mixes with system audio when the audio module is enabled. |
| `mic` | `boolean` | `false` | Accepted for LÖVE parity (microphone capture preference); not applied by the desktop boot path. |

## Related guides

- [Getting Started](/guide/getting-started) — project layout, `tsconfig.json`, and a minimal `conf.ts` + `main.ts`.
- [Callbacks](/guide/callbacks) — how configuration fits into the boot and frame lifecycle.
- [Hot Reload](/guide/hot-reload) — reload workflow for `conf.ts` changes (a full restart picks up config changes).
- [Packaging](/guide/packaging) — build metadata (`name`, `identifier`, `icon`, `version`, `console`) lives in `package.json` `"lovejs"` or `love-js.config.json`, separate from `conf.ts`.
- [API Reference](/api/love) — runtime module APIs.
