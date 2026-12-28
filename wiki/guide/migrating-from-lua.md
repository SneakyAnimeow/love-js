# Migrating from Lua

This guide covers the practical differences between upstream **LÖVE 11.5 (Lua/LuaJIT)** and **love-js 11.5**, where the same C++ engine runs on Node.js with JavaScript/TypeScript game code.

The good news: almost all LÖVE APIs keep their LÖVE 11.5 names, arguments, and semantics — including where LÖVE uses 1-based indices. Most porting work is mechanical Lua-to-TypeScript syntax translation plus adopting Node.js async patterns.

## 1. Entry points and callbacks

A love-js game folder (or `.love` archive) contains:

- **`conf.ts`** / `conf.js` (optional) — exports `conf(t: LoveConfig)` to configure title, window, modules, identity, etc.
- **`main.ts`** / `main.js` — the game entry point. It must be at the **top level** of the game folder or archive.

### `conf.lua` to `conf.ts`

::: code-group

```lua [conf.lua]
function love.conf(t)
  t.title = "My Game"
  t.window.width = 800
  t.window.height = 600
  t.window.vsync = 1
  t.modules.physics = true
end
```

```ts [conf.ts]
import type { LoveConfig } from "@love-js/love";

export function conf(t: LoveConfig): void {
  t.title = "My Game";
  t.window!.width = 800;
  t.window!.height = 600;
  t.window!.vsync = 1;
  t.modules.physics = true;
}
```

:::

If `conf.ts` is absent, love-js uses the standard LÖVE defaults. See [Configuration](/guide/config) for every field.

### `main.lua` to `main.ts`

When the game module is imported, named ESM exports are installed as LÖVE callbacks automatically — only when the corresponding `love.*` callback is not already defined:

`load`, `update`, `draw`, `quit`, `keypressed`, `keyreleased`, `textinput`, `mousepressed`, `mousereleased`, `mousemoved`, `wheelmoved`, `resize`, `focus`, `visible`.

::: code-group

```lua [main.lua]
local angle = 0

function love.load()
  love.graphics.setBackgroundColor(0.08, 0.1, 0.16, 1)
end

function love.update(dt)
  angle = angle + dt
end

function love.draw()
  love.graphics.print("Hello LÖVE", 16, 16)
end

function love.keypressed(key)
  if key == "escape" then
    love.event.quit(0)
  end
end
```

```ts [main.ts]
import love from "@love-js/love";

let angle = 0;

export function load(): void {
  love.graphics.setBackgroundColor(0.08, 0.1, 0.16, 1);
}

export function update(dt: number): void {
  angle += dt;
}

export function draw(): void {
  love.graphics.print("Hello love-js", 16, 16);
}

export function keypressed(key: string): void {
  if (key === "escape") {
    love.event.quit(0);
  }
}
```

:::

The classic LÖVE style also works unchanged in spirit — `love` is exposed as a global and as the default export, so either form is valid:

```ts
import love from "@love-js/love";

love.load = () => {};
love.update = (dt) => {};
love.draw = () => {};
```

Callbacks receive the same arguments as LÖVE. `love.load(arg, unfilteredArg)` receives the game arguments; `love.arg.parseGameArguments` is already applied to the first argument. In love-js, **`load` may be `async`** and is awaited before the first frame:

```ts
export async function load(arg: string[], unfilteredArg: string[]): Promise<void> {
  // async initialization is awaited before the first frame
}

export function keypressed(key: string, scancode: string, isrepeat: boolean): void {
  if (key === "escape") love.event.quit(0);
}
```

See [Callbacks](/guide/callbacks) for the complete callback reference and lifecycle.

### PhysFS imports instead of `require()`

love-js installs a Node module loader hook backed by PhysFS:

- Relative imports inside a game resolve through `love.filesystem` (works from disk folders **and** `.love` ZIP archives).
- Supported extensions are tried automatically: `""`, `.ts`, `.mts`, `.js`, `.mjs`, `.cjs`, `.json`, `/index.ts`, `/index.js`.
- Both `import "./helper.ts"` and extensionless `import "./helper"` work, including TypeScript files.
- Inside PhysFS-loaded modules, `import love from "@love-js/love"`, `"@love-js/love/enet"`, `"@love-js/love/socket"`, and `"@love-js/love/utf8"` resolve directly to the love-js runtime (and give out-of-the-box TypeScript autocomplete in editors). Short aliases `"love"`, `"love/enet"`, `"love/socket"`, and `"love/utf8"` are also recognized at runtime inside PhysFS.
- Bare specifiers such as npm packages or `node:*` built-ins are delegated to Node's normal resolver relative to the game's source directory.

::: code-group

```lua [Lua: helper.lua + main.lua]
-- helper.lua
local M = {}

function M.greeting(name)
  return "Hello, " .. name .. "!"
end

return M

-- main.lua
local helper = require("helper")

function love.draw()
  love.graphics.print(helper.greeting("LÖVE"), 16, 16)
end
```

```ts [TypeScript: helper.ts + main.ts]
// helper.ts
export function greeting(name: string): string {
  return `Hello, ${name}!`;
}

// main.ts
import love from "@love-js/love";
import { greeting } from "./helper.ts"; // extensionless "./helper" also works

export function draw(): void {
  love.graphics.print(greeting("love-js"), 16, 16);
}
```

:::

`.love` archives are standard ZIP files mounted through PhysFS. Run them directly (`love-js game.love`) or create them with `love-js pack <gameDir> [output.love]`. Packing requires `main.ts` or `main.js` at the top level and excludes `node_modules`, `.git`, `.DS_Store`, `dist`, and `*.love`; keep referenced npm dependencies bundled or self-contained if the archive must be portable.

Lua's `require("foo")` becomes an ES `import { ... } from "./foo.ts"` (or `import "./foo.ts"` for side effects). Lua tables used as arrays become JS arrays; tables used as records become objects or `Map`s.

## 2. Multi-return values become TypeScript tuples

Lua functions that return multiple values return **array/tuple values** in love-js, intended for direct destructuring:

::: code-group

```lua [Lua]
local w, h = love.graphics.getDimensions()
local x, y = body:getPosition()
local data, size = love.filesystem.read("save.txt")
local ok, err = love.filesystem.write("save.txt", "hello")
local r, g, b, a = love.graphics.getColor()
local dist, x1, y1, x2, y2 = love.physics.getDistance(fixtureA, fixtureB)
local success, error = file:open("r")
```

```ts [TypeScript]
const [w, h] = love.graphics.getDimensions();
const [x, y] = body.getPosition();
const [data, size] = love.filesystem.read("save.txt");
const [ok, err] = love.filesystem.write("save.txt", "hello");
const [r, g, b, a] = love.graphics.getColor();
const [dist, x1, y1, x2, y2] = love.physics.getDistance(fixtureA, fixtureB);
const [success, error] = file.open("r");
```

:::

Common patterns:

```ts
// Lua: local x1, y1, x2, y2, frac = world:rayCast(...) callback args
world.rayCast(x1, y1, x2, y2, (fixture, x, y, nx, ny, fraction) => fraction);
```

Notes:

- `love.filesystem.read` returns `[data, size]` on success or `[null, error]` on failure.
- `love.data.unpack` returns a JS array of unpacked values **plus a trailing 1-based next-position**, exactly like Lua 5.3 / LÖVE:

```ts
const values = love.data.unpack("<I2f", packed);
const nextPos = values[values.length - 1];
```

- Some APIs return arrays rather than tuples (for example `love.filesystem.getDirectoryItems()`, `love.physics.newPolygonShape().getPoints()`, and `joystick.getAxes()`). Destructuring arrays works the same, but remember they are 0-based JS arrays.

## 3. Indexing: 0-based JS arrays vs preserved 1-based LÖVE APIs

JavaScript arrays, typed arrays, and array-returning APIs are **0-based**:

::: code-group

```lua [Lua]
local items = love.filesystem.getDirectoryItems("sprites")
for i = 1, #items do
  print(items[i])
end

local points = polygonShape:getPoints() -- {x1, y1, x2, y2, ...}
local x1 = points[1]
```

```ts [TypeScript]
const items = love.filesystem.getDirectoryItems("sprites"); // string[]
for (const item of items) {
  console.log(item);
}

const points = polygonShape.getPoints(); // [x1, y1, x2, y2, ...]
const x1 = points[0];
```

:::

However, love-js deliberately preserves **LÖVE's 1-based indexing** wherever LÖVE's API defines it, so direct ports of Lua code keep working:

| API | Indexing |
| --- | --- |
| `SpriteBatch:add(...)` return value | 1-based sprite index |
| `SpriteBatch:set(index, ...)`, `setDrawRange(start, count)`, `getDrawRange()` | 1-based start / sprite index |
| `love.graphics.drawLayer(texture, layer, ...)` | 1-based layer |
| `Mesh:setVertex(index, ...)`, `getVertex`, `setVertexAttribute(vertexIndex, attribIndex, ...)`, `setDrawRange(start, count)` | 1-based vertex/attribute/start indices |
| `Joystick:getAxis(axisIndex)`, `getHat(hatIndex)`, `isDown(...buttons)`, `setPlayerIndex(index)`, `getPlayerIndex()`, `getGamepadMapping(...)`, `setGamepadMapping(...)`, `getConnectedIndex()` | 1-based axis/hat/button/player/connected indices |
| `ChainShape:getPoint(index)`, `getChildEdge(index)` | 1-based point/edge indices |
| `Text:getWidth(index)`, `getHeight(index)`, `getDimensions(index)` | 1-based line index |
| `Image`/`Texture`/`Canvas` mipmap-level getters and setters (e.g. `getDimensions(mipmap)`, `getWidth(mipmap)`) | 1-based mipmap level |
| `BezierCurve:getControlPoint(index)`, `setControlPoint`, `insertControlPoint(..., index)`, `removeControlPoint(index)` | 1-based control-point index |
| `love.data.unpack` next-position | 1-based byte position |
| `enet` peer ordering helpers such as `host:get_peer(index)` | 1-based peer index |
| `utf8` compat module (`char`, `codes`, `codepoint`, `len`, `offset`) | 1-based byte positions, matching Lua 5.3 |

`Quad` itself has no indexing concept: its viewport values are pixel coordinates/dimensions in texture space, and `getViewport()` returns the `[x, y, w, h]` tuple. Use `Quad` with `love.graphics.draw(texture, quad, ...)` or `spriteBatch.add(quad, ...)` as in LÖVE.

::: code-group

```lua [Lua]
local quad = love.graphics.newQuad(0, 0, 16, 16, image)
love.graphics.draw(image, quad, 100, 100)

mesh:setVertex(1, x, y, u, v)          -- 1-based vertex index
mesh:setDrawRange(1, vertexCount)

local cx, cy = curve:getControlPoint(1) -- 1-based control point

local batchIndex = spriteBatch:add(quad, 0, 0) -- 1-based sprite index

local vals = love.data.unpack("<I2f", packed)
local nextPos = vals[#vals]             -- 1-based byte position
```

```ts [TypeScript]
const quad = love.graphics.newQuad(0, 0, 16, 16, image);
love.graphics.draw(image, quad, 100, 100);

mesh.setVertex(1, x, y, u, v); // 1-based vertex index
mesh.setDrawRange(1, vertexCount);

const [cx, cy] = curve.getControlPoint(1); // 1-based control point

const batchIndex = spriteBatch.add(quad, 0, 0); // 1-based sprite index

const vals = love.data.unpack("<I2f", packed);
const nextPos = vals[vals.length - 1]; // 1-based byte position
```

:::

When porting Lua loops over returned tables, check whether the value is an indexed LÖVE handle (keep 1-based code) or a plain JS array returned from `getDirectoryItems`, `getPoints`, `getAxes`, etc. (shift to 0-based).

## 4. Data and binary interop

`love.data` supports LÖVE's `Data` hierarchy with zero-copy access to Node.js binary types.

### Zero-copy buffers

`Data:getBuffer()` returns an `ArrayBuffer` that **aliases the native C++ memory without copying**:

::: code-group

```lua [Lua]
local byteData = love.data.newByteData("hello")
local text = byteData:getString()
print(text) -- "hello"
-- Lua/LÖVE strings are immutable copies; use FFI or love.data APIs for mutation.
```

```ts [TypeScript]
const byteData = love.data.newByteData("hello");
const bytes = new Uint8Array(byteData.getBuffer());
bytes[0] = "H".charCodeAt(0); // mutates the underlying love::ByteData
console.log(byteData.getString()); // "Hello"
```

:::

The same applies to pixel buffers from `ImageData:getBuffer()` and sample buffers from `SoundData:getBuffer()`.

Keep the `Data` object alive (and do not call `release()`) while you hold a view into its buffer; releasing the `Data` invalidates the view.

Use `getBuffer()` / `Uint8Array` / `Buffer` for arbitrary binary bytes. `getString()` decodes the bytes as a JS string, which is convenient for text but not ideal for raw binary round-trips.

### Constructing Data from Node.js buffers

`love.data.newByteData` accepts:

- a size number: `love.data.newByteData(1024)`
- a JS string
- a Node.js `Buffer`
- an `ArrayBuffer` or any `ArrayBufferView` (`Uint8Array`, `DataView`, etc.)
- another `Data` object, optionally with `(offset, size)`

```ts
import { readFileSync } from "node:fs";

const fileBytes = readFileSync("asset.bin"); // Node Buffer
const byteData = love.data.newByteData(fileBytes);
const slice = love.data.newDataView(byteData, 4, 16);
```

Likewise, binary-accepting APIs (`love.data.compress` / `decompress` / `encode` / `decode` / `hash`, `love.data.unpack`, `love.filesystem.write` / `append`, `ENetPeer:send` / `broadcast`, etc.) accept `string | Uint8Array | ArrayBufferView | ArrayBuffer | Data`.

### `love.data.pack` / `unpack`

Lua 5.3 format strings are supported with the same semantics:

::: code-group

```lua [Lua]
local packed = love.data.pack("data", "<I2b>I4fdz", 0x1234, -42, 0xdeadbeef, 1.5, 3.25, "lovejs")
local vals = { love.data.unpack("<I2b>I4fdz", packed) }
local nextPos = vals[#vals] -- 1-based next position
local size = love.data.getPackedSize("<I4") -- 4
```

```ts [TypeScript]
const packed = love.data.pack("data", "<I2b>I4fdz", 0x1234, -42, 0xdeadbeef, 1.5, 3.25, "lovejs");

const vals = love.data.unpack("<I2b>I4fdz", packed);
// vals[0] === 0x1234, vals[1] === -42, ..., vals[5] === "lovejs"
// vals[6] === packed.getSize() + 1  (next 1-based position)

const packedString = love.data.pack("string", "<I4", 12345); // binary JS string
const size = love.data.getPackedSize("<I4"); // 4
```

:::

Passing `"data"` as the container returns `ByteData`; `"string"` returns a JS string. Prefer the `"data"` container for binary payloads.

`love.data.hash(...)` returns raw bytes as a Node `Buffer` / `Uint8Array` rather than a Lua binary string:

::: code-group

```lua [Lua]
local digest = love.data.hash("sha256", "abc")
-- digest is a raw binary Lua string
```

```ts [TypeScript]
const digest = love.data.hash("sha256", "abc");
console.log(Buffer.from(digest).toString("hex"));
```

:::

## 5. Cooperative libuv event loop

love-js replaces LÖVE's blocking `love.run` sleep-based loop with a **cooperative libuv frame loop**. Between frames it yields to Node's event loop (scheduled with `setImmediate` when vsync is on, `setTimeout(..., 1)` otherwise), so ordinary Node.js async work runs alongside 60 FPS rendering:

- `await` inside `async love.load()`
- `setTimeout` / `setInterval`
- `fetch` and `node:http` / `net` / `dgram`
- `worker_threads` (used by `love.thread`)
- npm packages and `node:*` built-ins

::: code-group

```lua [Lua]
local status = "loading..."

function love.load()
  -- LÖVE's Lua loop sleeps between frames; use love.thread or
  -- libraries for asynchronous I/O.
end

function love.update(dt)
  -- Poll worker channels or accumulate timers manually.
end

function love.draw()
  love.graphics.print(status, 16, 16)
end
```

```ts [TypeScript — async load, fetch, and timers]
import love from "@love-js/love";

let status = "loading...";

export async function load(): Promise<void> {
  // love.load is awaited before the first frame
  const res = await fetch("https://example.com/hello.txt");
  status = await res.text();

  setTimeout(() => {
    status = "timer fired while the game loop kept rendering";
  }, 500);
}

export function update(dt: number): void {}

export function draw(): void {
  love.graphics.print(status, 16, 16);
}
```

:::

Importing npm packages or Node built-ins from a game works the same way:

```ts
import { randomUUID } from "node:crypto";
import { greeting } from "./helper.ts"; // resolved via PhysFS
```

Guidelines:

- Keep `update` and `draw` synchronous and fast. Do not block the main thread with long loops, synchronous I/O, `love.timer.sleep()`, or `Atomics.wait`.
- To delay in game code, use `await new Promise((resolve) => setTimeout(resolve, ms))` inside async functions, or accumulate `dt` in `update`.
- Async callbacks can safely call LÖVE APIs, but rendering still happens in `draw` during the frame loop.
- Do not write a blocking `while` loop inside `love.run`; the runtime calls the returned step function once per tick and yields to libuv between frames. See [Callbacks](/guide/callbacks#async-and-the-node-js-event-loop).

## 6. Multithreading with `love.thread`

`love.thread` is implemented on Node.js `worker_threads` while sharing the same C++ `love::thread::Channel` registry and native `love::Object` transfers between the main thread and every worker through the context-aware addon.

::: code-group

```lua [Lua]
local results = love.thread.getChannel("results")
results:clear()

local workerCode = [[
  local label, inputData, multiplier = ...
  local out = love.thread.getChannel("results")
  local text = inputData:getString()
  out:push(love.data.newByteData(text .. ":" .. tostring(multiplier * 7)))
]]

local payload = love.data.newByteData("love-js-thread")
local thread = love.thread.newThread(workerCode)
thread:start("job", payload, 6)
thread:wait() -- blocks the main thread in LÖVE

local reply = results:pop()
print(reply:getString()) -- "love-js-thread:42"
```

```ts [TypeScript]
import love from "@love-js/love";

const results = love.thread.getChannel("results");
results.clear();

const workerCode = `
  const [label, inputData, multiplier] = globalThis.__loveThreadArgs;
  const out = love.thread.getChannel("results");
  const text = inputData.getString();
  out.push(love.data.newByteData(text + ":" + (multiplier * 7)));
`;

const payload = love.data.newByteData("love-js-thread");
const thread = love.thread.newThread(workerCode);
thread.start("job", payload, 6);

// Non-blocking wait (keeps the 60fps loop alive); use thread.wait() for blocking behavior.
await thread.waitAsync();

if (thread.getError()) {
  console.error(thread.getError());
} else {
  const reply = results.pop();
  console.log(reply.getString()); // "love-js-thread:42"
}
```

:::

Key differences from LÖVE/Lua:

- Worker source can be a code string, a PhysFS filename, a `File`, `FileData`, `Data`, or a `File`-like object. A string containing a newline or `;`, or one that is not an existing PhysFS file, is treated as **code**; otherwise it is read as a file from `love.filesystem`.
- Worker code executes as an **ES module** inside the worker. `love` is available globally, and arguments passed to `thread:start(...)` are available as `globalThis.__loveThreadArgs` (also passed to a default-exported function or `main` function if the module exports one).
- Worker threads open thread-safe modules: `data`, `thread`, `timer`, `math`, `system`, `filesystem`, and best-effort `image` and `sound`. Graphics, window, and audio are main-thread modules (as in LÖVE).
- Channels carry primitives, plain arrays/objects, and native love Objects (`ByteData`, `FileData`, etc.): `push`, `supply`, `pop`, `demand`, `peek`, `getCount`, `hasRead`, `clear`, and `performAtomic(fn, ...args)`.
- `thread:wait()` blocks the calling thread until the worker finishes (matching LÖVE, but it blocks the main rendering loop when called on the main thread).
- `thread:waitAsync()` is a love-js addition that returns a `Promise<void>` and lets the libuv frame loop keep running while awaiting completion.
- `getError()` returns the worker error string (or `null`); worker errors are also pushed to the main thread as a `threaderror` event. `isRunning()` and `release()` (terminates the worker) are supported.

### Atomic channel updates

`performAtomic` runs a callback atomically with respect to other threads using the same channel. In Lua it takes a function receiving the channel; in TypeScript the same pattern applies:

::: code-group

```lua [Lua]
local counter = love.thread.getChannel("counter")
counter:performAtomic(function(ch)
  local cur = ch:pop()
  ch:push(cur + 1)
end)
```

```ts [TypeScript]
const counter = love.thread.getChannel("counter");
counter.performAtomic((ch) => {
  const cur = ch.pop();
  ch.push(cur + 1);
});
```

:::

Prefer `waitAsync()` (or polling `isRunning()` in `update`) on the main thread instead of `wait()`, so timers, networking, and rendering keep running. Check `getError()` after a thread completes.

## 7. Networking and compatibility modules

### Bundled libenet — `love/enet`

Native libenet is included in the C++ core and exposed as `enet`:

::: code-group

```lua [Lua]
local enet = require("enet")

local host = enet.host_create("127.0.0.1:0", 8, 2)
local address = host:get_socket_address()

local client = enet.host_create(nil, 2, 2)
local peer = client:connect(address, 2, 99)

function love.update(dt)
  for i = 1, 20 do
    local ev = host:service(0)
    if ev then
      if ev.type == "connect" then
        print("peer connected")
      elseif ev.type == "receive" then
        print(ev.data)
      end
    end
    client:service(0)
  end
end
```

```ts [TypeScript]
import enet from "@love-js/love/enet";

const host = enet.host_create("127.0.0.1:0", 8, 2);
const address = host.get_socket_address();

const client = enet.host_create(null, 2, 2);
const peer = client.connect(address, 2, 99); // peer.index() is 1-based

function pump(): void {
  for (let i = 0; i < 20; i++) {
    const ev = host.service(0); // timeout in ms; null when no event
    if (ev?.type === "connect") {
      console.log("peer connected");
    } else if (ev?.type === "receive") {
      console.log(ev.data); // UTF-8 string
      console.log([...ev.dataBuffer]); // raw Uint8Array bytes
    }
    client.service(0);
  }
}

export function update(): void {
  pump();
}
```

:::

- `host_create(address?, peerCount?, channelCount?, inBandwidth?, outBandwidth?)`.
- `host.service(timeoutMs)` returns `null` or `{ type: "connect" | "disconnect" | "receive", peer, data, ... }`; packet flags are `"reliable" | "unreliable" | "unsequenced"`.
- `peer.send(data, channel?, flags?)` and `host.broadcast(...)` accept strings or binary data (`Uint8Array`, `Buffer`, `Data`).
- Call `service` / `flush` in `update` or from an async loop; call `destroy()` on hosts when done.

### LuaSocket compat shim — `love/socket`

`love/socket` provides a lightweight LuaSocket-compatible API built on Node.js `net`, `dgram`, and `dns`:

::: code-group

```lua [Lua]
local socket = require("socket")

print(socket.gettime()) -- seconds as float
socket.sleep(0.1)

local udp = socket.udp()
udp:setsockname("*", 0)
udp:sendto("ping", "127.0.0.1", 12345)

local tcp = socket.tcp()
tcp:connect("example.com", 80)
tcp:send("GET / HTTP/1.0\r\n\r\n")
local line, err = tcp:receive("*l")
tcp:close()

local ip, info = socket.dns.toip("localhost")
print(ip)
```

```ts [TypeScript]
import socket from "@love-js/love/socket";

console.log(socket.gettime()); // seconds as float
const udp = socket.udp();
await udp.setsockname("*", 0);
const [ok, err] = await udp.sendto("ping", "127.0.0.1", 12345);

const tcp = socket.tcp();
await tcp.connect("example.com", 80);
await tcp.send("GET / HTTP/1.0\r\n\r\n");
const [line, recvErr] = tcp.receive("*l"); // non-blocking; null + "timeout" if none yet
tcp.close();

const [ip, info] = await socket.dns.toip("localhost"); // Promises
```

:::

Important differences from LuaSocket:

- Network methods that perform async work return **Promises**: `udp:setsockname`, `udp:sendto`, `udp:send`, `tcp:connect`, `tcp:send`, `dns.toip`, `dns.tohostname`. Use `await`.
- `receive` / `receivefrom` are non-blocking polling calls returning `null` and `"timeout"` when no data is pending; `settimeout` is a stub returning `1`.
- `socket.sleep(seconds)` performs a blocking wait (via `Atomics.wait`), matching LuaSocket's synchronous sleep — prefer `setTimeout` / Promise-based delays on the main thread.
- `gettime()` returns UNIX time in seconds (float).
- The same object is also exported from the main module: `import love, { socket } from "@love-js/love"`.

### Lua 5.3 UTF-8 compat shim — `love/utf8`

JS strings are Unicode (UTF-16 internally), so use `love/utf8` when porting Lua code that relies on **UTF-8 byte offsets**. It deliberately preserves Lua 5.3's **1-based byte positions**:

::: code-group

```lua [Lua]
local utf8 = require("utf8")

local s = "Aé🚀" -- 7 UTF-8 bytes, 3 codepoints
print(utf8.len(s))                  -- 3
print(utf8.char(65, 0xe9, 0x1f680)) -- Aé🚀

local cps = { utf8.codepoint(s, 1, -1) } -- {65, 233, 128640}
print(utf8.offset(s, 3))            -- 4 (byte position of third codepoint)
for bytePos, cp in utf8.codes(s) do
  print(bytePos, cp)                -- 1,65  2,233  4,128640
end
```

```ts [TypeScript]
import utf8 from "@love-js/love/utf8";

const s = "Aé🚀"; // 7 UTF-8 bytes, 3 codepoints
utf8.len(s); // 3 (or [null, pos] on invalid UTF-8)
utf8.char(65, 0xe9, 0x1f680); // "Aé🚀"
utf8.codepoint(s, 1, -1); // [65, 233, 128640]
utf8.offset(s, 3); // 4 (byte position of third codepoint)
for (const [bytePos, codepoint] of utf8.codes(s)) {
  console.log(bytePos, codepoint); // 1,65  2,233  4,128640
}
```

:::

- `codes(s)` yields `[bytePosition, codepoint]` pairs (1-based byte position).
- `charpattern` matches Lua 5.3's UTF-8 character pattern.
- Also exported from the main module: `import love, { utf8 } from "@love-js/love"`.

## 8. Shaders and GLSL

`love.graphics.newShader(code1, code2?)` wraps LÖVE 11.5's Lua shader wrapper (`wrap_GraphicsShader.lua`) in TypeScript, so **existing LÖVE GLSL shaders port without changes** to GLSL source strings:

::: code-group

```lua [Lua]
local shader = love.graphics.newShader([[
  extern vec4 tint;
  vec4 effect(vec4 color, Image tex, vec2 texcoord, vec2 pixcoord) {
    return Texel(tex, texcoord) * color * tint;
  }
]])

shader:send("tint", {0.2, 0.4, 0.8, 1.0})
love.graphics.setShader(shader)
love.graphics.draw(image, 0, 0)
love.graphics.setShader()
```

```ts [TypeScript]
const shader = love.graphics.newShader(`
  extern vec4 tint;
  vec4 effect(vec4 color, Image tex, vec2 texcoord, vec2 pixcoord) {
    return Texel(tex, texcoord) * color * tint;
  }
`);

shader.send("tint", [0.2, 0.4, 0.8, 1.0]);
love.graphics.setShader(shader);
love.graphics.draw(image, 0, 0);
love.graphics.setShader();
```

:::

Notes:

- LÖVE shader conventions are supported: `vec4 position(mat4 clipSpaceFromLocal, vec4 localPosition)` for vertex shaders, `vec4 effect(vec4 color, Image tex, vec2 texcoord, vec2 pixcoord)` for pixel shaders, custom `void effect()` / multi-canvas `love_Canvases`, and macros such as `Image`, `ArrayImage`, `CubeImage`, `VolumeImage`, `Texel`, `texture`, `TransformMatrix`, `ProjectionMatrix`, `love_PixelCoord`, and `love_ScreenSize`.
- Use `#pragma language glsl3` (or `essl1`, `essl3`, or the default `glsl1`) to select a shader target. GLSL 3 shaders require `love.graphics.getSupported().glsl3`; otherwise an error is raised. Error messages are transformed to LÖVE-style line numbers.
- `shader.send(name, ...values)` accepts numbers, booleans, strings, arrays, `Transform`s, `Texture`s, and `Data`; `shader.sendColor(name, ...)` handles colors.
- Use JS template literals for multi-line shader source (Lua `[[ ... ]]` long strings). Avoid `${...}` inside those template literals (regular GLSL never uses that sequence).

### Video

Video uses LÖVE 11.5's Ogg Theora backend (`love.video` plus the `love.graphics.newVideo` wrapper):

::: code-group

```lua [Lua]
local video = love.graphics.newVideo("intro.ogv", { audio = true })
video:play()

function love.draw()
  love.graphics.draw(video, 0, 0)
end
```

```ts [TypeScript]
const video = love.graphics.newVideo("intro.ogv"); // { audio?: boolean, dpiscale?: number }
video.play();

export function draw(): void {
  love.graphics.draw(video, 0, 0);
}
```

:::

- `love.graphics.newVideo(file, settings?)` accepts a filename (PhysFS path), a `VideoStream`, or a `File`. `settings` is `{ audio?: boolean, dpiscale?: number }`; the legacy boolean `loadaudio` argument is also accepted.
- Audio is enabled by default when `love.audio` is loaded and an audio track exists: the wrapper creates a streaming `Source` via `love.audio.newSource(stream.getFilename(), "stream")` and syncs the video to it.
- With `{ audio: false }` (or if no audio source can be created), the stream is put in delta-time sync mode (`stream.setSync()`).
- `love.video.newVideoStream(file)` creates the underlying `VideoStream` (`play`, `pause`, `seek`, `rewind`, `tell`, `isPlaying`, `setSync`).
- `Video` is a `Drawable`; draw it with `love.graphics.draw(video, ...)` and query `getWidth()`, `getHeight()`, `getDimensions()`, and `getPixelDimensions()`.
- Ensure the `audio` module is enabled in `conf.ts` if you want video audio; LÖVE 11.5 video support is limited to Ogg Theora (`.ogv`).

## 9. Object lifecycle and garbage collection

Native LÖVE objects — images, canvases, fonts, shaders, sources, `ByteData`, `Transform`s, Box2D worlds/bodies/fixtures, channels, threads, and so on — are C++ `love::Object` instances wrapped by JavaScript objects. Each wrapper supports:

- `type(): string` — the LÖVE object type name.
- `typeOf(name: string): boolean` — checks a type or base type.
- `release(): boolean` — explicitly frees the underlying native object (Lua's `:release()` becomes `.release()`).

V8 garbage collection finalizers also free native objects that become unreachable, so ordinary short-lived allocations are automatically cleaned up. However, GPU, audio, and other heavyweight resources are best released deterministically when you are done with them — especially in hot-reload `dispose()` hooks or when swapping levels.

::: code-group

```lua [Lua]
local image = love.graphics.newImage("player.png")
-- ... use image ...
image:release()

-- Lua frees unreferenced Data when it becomes unreachable (or call :release()).
local data = love.data.newByteData("hello")
```

```ts [TypeScript]
const image = love.graphics.newImage("player.png");
// ... use image ...
image.release(); // deterministic cleanup (optional; GC also finalizes)

const byteData = love.data.newByteData("hello");
const bytes = new Uint8Array(byteData.getBuffer()); // zero-copy view
// Keep byteData alive (and unreleased) while using `bytes`;
// releasing it invalidates the view.
```

:::

Important rules:

- **Do not use an object after `release()`.** Methods on a released native object are invalid, and any `ArrayBuffer` view obtained from `getBuffer()` becomes dangling.
- **Keep `Data` alive while holding zero-copy buffer views.** Views from `Data:getBuffer()`, `ImageData:getBuffer()`, and `SoundData:getBuffer()` alias native memory without copying. Copy the bytes (`new Uint8Array(view)`) if you need them to outlive the `Data`.
- **Lua `collectgarbage()` has no direct equivalent and is not needed.** JS manages its own heap; for native resources prefer `release()` and structured lifecycle functions (for example `dispose()` on hot reload).
- **Box2D and callbacks:** `userData` and callback functions passed into `love.physics` objects are kept by the wrappers; when you destroy a world with `world.destroy()`, drop your own references to its bodies, fixtures, and shapes. For long-running games, explicitly release temporary textures, canvases, `ImageData`, `SoundData`, and `Transform`s if you create them every frame.
- **Native identity:** native objects passed through `love.thread` channels or events are wrapped so the same underlying object keeps its JS wrapper identity (`===`) within a context.

## Quick porting checklist

1. Rename `conf.lua` to `conf.ts`; export `conf(t: LoveConfig)` and use `t.window!` for property mutations.
2. Rename `main.lua` to `main.ts`; replace `function love.load()` with `export function load()` (or `love.load = ...`). Remember `load` can be `async`.
3. Convert `require` to ES `import`; convert local multi-return assignments to tuple destructuring (`const [a, b] = ...`).
4. Change Lua 1-based table loops to 0-based **only** for plain JS arrays; keep 1-based indices for SpriteBatch, Mesh, Joystick, ChainShape, Text, Bezier, mipmap, `unpack`, and `utf8` APIs listed above.
5. Replace `love.filesystem` binary strings with `Data` plus `getBuffer()` / `Uint8Array` / `Buffer`, and keep `pack` / `unpack` format strings.
6. Use `async` / `await` for loading and Node I/O; do not block the main thread; prefer `thread.waitAsync()` over `wait()` on the main thread.
7. Swap LuaSocket/TCP code to `love/socket` (await async methods) or Node `net` / `dgram`; use `love/enet` for ENet; use `love/utf8` for Lua 5.3 byte-offset string logic.
8. Port shader strings verbatim (using JS template literals); port video setups to `love.graphics.newVideo` with `{ audio, dpiscale }`.
9. Call `.release()` on heavyweight native objects when replacing them; never touch an object or buffer view after release.
