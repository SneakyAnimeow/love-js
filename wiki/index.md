---
layout: home

hero:
  name: 'love-js'
  text: 'LÖVE 11.5 on Node.js & TypeScript'
  tagline: 'The full native C++ LÖVE 2D engine — OpenGL, Box2D, OpenAL Soft, SDL2 — scripted with modern TypeScript, async/await, and npm.'
  image:
    src: '/logo.svg'
    alt: 'love-js logo'
  actions:
    - theme: brand
      text: 'Get Started'
      link: '/guide/getting-started'
    - theme: alt
      text: 'API Reference'
      link: '/api/'
    - theme: alt
      text: 'Native Builds'
      link: '/guide/packaging'

features:
  - icon: 🎮
    title: 'Full LÖVE 11.5 Parity'
    details: 'All 19 native C++ modules + ENet + LuaSocket/UTF-8 compat'
  - icon: 📦
    title: 'Zero-Config npm Install'
    details: 'Prebuilt 64-bit native binaries for macOS, Windows, and Linux'
  - icon: ⚡
    title: 'Native TypeScript & Node 22'
    details: 'Strict types, async/await, fetch, worker_threads, npm packages'
  - icon: 🚀
    title: 'Self-Contained Native Builds'
    details: 'Ship double-clickable .app, GUI .exe with custom icons, and Linux builds'
  - icon: 🕹️
    title: 'Classic LÖVE Workflow'
    details: 'conf.ts, main.ts, .love ZIP archives, and the iconic No Game screen'
  - icon: 📜
    title: 'Open Source (MIT + Zlib)'
    details: 'Free for indie and commercial games'
---

<div class="love-showcase">

<div class="showcase-pill-wrap">
  <span class="showcase-pill">Zero config · Ready in seconds</span>
</div>

<h2 class="showcase-heading">
  Hello World in <span class="showcase-accent">12 Lines</span>
</h2>

<p class="showcase-lead">
  Install the prebuilt native bindings, drop a <code>main.ts</code> next to an optional
  <code>conf.ts</code>, and run it with the <code>love-js</code> CLI. No CMake, compiler,
  or Lua runtime required.
</p>

```bash
npm install @love-js/love
npx love-js ./my-game
```

```ts
import love from "@love-js/love";
let angle = 0;
export function update(dt: number) { angle += dt; }
export function draw() {
  const [w, h] = love.graphics.getDimensions();
  love.graphics.push();
  love.graphics.translate(w / 2, h / 2);
  love.graphics.rotate(angle);
  love.graphics.setColor(0.91, 0.19, 0.43, 1);
  love.graphics.rectangle("fill", -60, -60, 120, 120);
  love.graphics.pop();
}
```

::: code-group

```ts [conf.ts]
import type { LoveConfig } from "@love-js/love";

export function conf(t: LoveConfig): void {
  t.title = "Hello love-js";
  t.window!.width = 800;
  t.window!.height = 600;
  t.window!.resizable = true;
}
```

```bash [Use a .love archive]
npx love-js pack ./my-game game.love
npx love-js ./game.love
```

```bash [Build a native app]
npx love-js build ./my-game ./dist
```

:::

<div class="showcase-actions">
  <a class="VPButton medium brand" href="/love-js/guide/getting-started">Get Started</a>
  <a class="VPButton medium alt" href="/love-js/api/">API Reference</a>
  <a class="VPButton medium alt" href="/love-js/guide/migrating-from-lua">Migrating from Lua</a>
</div>

<p class="showcase-footnote">
  Requires Node.js 22+ · Prebuilt binaries for macOS, Windows, and Linux · MIT + Zlib licensed
</p>

</div>
