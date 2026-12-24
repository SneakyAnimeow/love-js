/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 *
 * Ported from LÖVE 11.5 Lua scripts, which are:
 * Copyright (c) 2006-2024 LOVE Development Team
 * Licensed under the zlib License (see license.txt).
 */

// 1:1 TypeScript port of LÖVE 11.5's original No Game screen (love/src/scripts/nogame.lua)
// Previous custom love-js No Game screen is backed up at ./nogame.custom.ts

import { NOGAME_ASSETS } from "./nogame_assets.ts";

function randInt(min: number, max: number): number {
  return min + Math.floor(Math.random() * (max - min + 1));
}

function posMod(a: number, m: number): number {
  return ((a % m) + m) % m;
}

// A State maintains two x, y, angle states for a Box2D body and interpolates between them.
class State {
  t0: number;
  x0: number;
  y0: number;
  r0: number;
  t1: number;
  x1: number;
  y1: number;
  r1: number;

  constructor(body: any) {
    this.t0 = 0;
    this.x0 = body.getX();
    this.y0 = body.getY();
    this.r0 = body.getAngle();

    this.t1 = this.t0;
    this.x1 = this.x0;
    this.y1 = this.y0;
    this.r1 = this.r0;
  }

  save(body: any, t: number): void {
    this.t0 = this.t1;
    this.x0 = this.x1;
    this.y0 = this.y1;
    this.r0 = this.r1;

    this.t1 = t;
    this.x1 = body.getX();
    this.y1 = body.getY();
    this.r1 = body.getAngle();
  }

  get(t: number): [number, number, number] {
    const clamped = Math.max(this.t0, Math.min(t, this.t1));
    const denom = this.t1 - this.t0;
    const p = denom === 0 ? 0 : (clamped - this.t0) / denom;

    const x = this.x0 + p * (this.x1 - this.x0);
    const y = this.y0 + p * (this.y1 - this.y0);
    const r = this.r0 + p * (this.r1 - this.r0);

    return [x, y, r];
  }
}

// Simple class for figuring out whether the eyes of the Duckloon should be closed.
class Blink {
  closed_t = 0;
  next_blink_t = 5;

  update(dt: number): void {
    this.next_blink_t = Math.max(0, this.next_blink_t - dt);
    this.closed_t = Math.max(0, this.closed_t - dt);

    if (this.next_blink_t === 0) {
      this.next_blink_t = 5 + randInt(0, 3);
      this.closed_t = 0.1;
    }
  }

  isClosed(): boolean {
    return this.closed_t > 0;
  }
}

interface DrawableSimObject {
  step(): void;
  update(dt: number): void;
  draw(): void;
}

export function installNoGame(love: any): void {
  let g_t = 0; // The current elapsed time.
  let g_step = 0; // The current physics step.
  const STEP = 1 / 20; // 20Hz physics.

  const DEBUG = false;
  let g_frame_count = 0;
  let g_step_count = 0;

  let world: any = null;
  let duckloon: any = null;
  let chain: any = null;
  let clouds: any = null;
  let g_objs: DrawableSimObject[] = [];

  let img_duckloon_normal: any;
  let img_duckloon_blink: any;
  let img_n: any;
  let img_o: any;
  let img_g: any;
  let img_a: any;
  let img_m: any;
  let img_e: any;
  let img_square: any;
  let img_cloud_1: any;
  let img_cloud_2: any;
  let img_cloud_3: any;
  let img_cloud_4: any;
  let cloud_images: any[] = [];

  // Duckloon (TM)
  class Duckloon implements DrawableSimObject {
    body: any;
    shape: any;
    fixture: any;
    img_normal: any;
    img_blink: any;
    img: any;
    blink: Blink;
    pin: any;
    state: State;

    constructor(w: any, x: number, y: number) {
      this.body = love.physics.newBody(w, x, y, "dynamic");
      this.body.setLinearDamping(0.8);
      this.body.setAngularDamping(0.8);
      this.shape = love.physics.newPolygonShape(-55, -60, 0, 90, 55, -60);
      this.fixture = love.physics.newFixture(this.body, this.shape, 1);
      this.fixture.setRestitution(0.5);
      this.img_normal = img_duckloon_normal;
      this.img_blink = img_duckloon_blink;
      this.img = this.img_normal;
      this.blink = new Blink();
      this.pin = love.physics.newMouseJoint(this.body, x, y - 80);
      this.state = new State(this.body);
    }

    step(): void {
      this.state.save(this.body, g_step);

      if (Math.floor(g_step % 5) === 0) {
        this.body.applyForce(randInt(30, 50), 0);
      }
    }

    update(dt: number): void {
      this.blink.update(dt);
    }

    draw(): void {
      const [x, y, r] = this.state.get(g_t);

      love.graphics.setColor(1, 1, 1);

      const img = this.blink.isClosed() ? this.img_blink : this.img_normal;

      love.graphics.draw(img, x, y, r, 1, 1, img.getWidth() / 2, img.getHeight() / 2);

      if (DEBUG) {
        love.graphics.setColor(0.8, 0.3, 0.1);
        love.graphics.polygon("fill", this.body.getWorldPoints(this.shape.getPoints()));

        love.graphics.setColor(0, 1, 0);
        const [ax, ay] = this.attachmentPoint();
        love.graphics.circle("fill", ax, ay, 3);
      }
    }

    attachmentPoint(): [number, number] {
      return this.body.getWorldPoint(4, 90);
    }
  }

  interface ChainLink {
    x: number;
    y: number;
    info: { r: number; img: any };
    radius: number;
    body: any;
    shape: any;
    fixture: any;
    state: State;
    joint: any;
    join2?: any;
  }

  // The chain is built from a string containing "  n o # g a m e # ",
  // which represents what should be drawn along the chain.
  class Chain implements DrawableSimObject {
    links: ChainLink[] = [];
    str: string;

    constructor(w: any, x: number, y: number, str: string, duck: Duckloon) {
      this.str = str;

      const DRAW_INFO: Record<string, { r: number; img: any }> = {
        n: { r: 11, img: img_n },
        o: { r: 11, img: img_o },
        g: { r: 11, img: img_g },
        a: { r: 11, img: img_a },
        m: { r: 11, img: img_m },
        e: { r: 11, img: img_e },
        " ": { r: 4, img: null },
        "#": { r: 7, img: img_square },
      };

      for (let i = 1; i <= str.length; i++) {
        const prev = i >= 2 ? this.links[i - 2] : null;
        const ch = str[i - 1];
        const info = DRAW_INFO[ch];
        const radius = info.r;
        const lx = x;
        const ly = prev !== null ? prev.y + prev.radius + radius : y;

        const body = love.physics.newBody(w, lx, ly, "dynamic");
        body.setLinearDamping(0.5);
        body.setAngularDamping(0.5);
        const shape = love.physics.newCircleShape(radius);
        const fixture = love.physics.newFixture(body, shape, 0.1 / i);
        const state = new State(body);

        // Every link is also rope-attached to the Duckloon so the chain stays stable.
        let joint: any;
        let join2: any;
        if (prev !== null) {
          joint = love.physics.newRevoluteJoint(body, prev.body, lx, ly - radius / 2);
          join2 = love.physics.newRopeJoint(body, duck.body, lx, ly, x, y, ly - y);
        } else {
          joint = love.physics.newRevoluteJoint(body, duck.body, lx, ly);
        }

        this.links.push({
          x: lx,
          y: ly,
          info,
          radius,
          body,
          shape,
          fixture,
          state,
          joint,
          join2,
        });
      }
    }

    step(): void {
      for (const link of this.links) {
        link.state.save(link.body, g_step);
      }
    }

    update(_dt: number): void {}

    draw(): void {
      const rope: number[] = [];

      for (const link of this.links) {
        const [x, y] = link.state.get(g_t);
        rope.push(x, y);
      }

      love.graphics.setLineWidth(3);
      love.graphics.setColor(1, 1, 1, 0.7);
      love.graphics.line(rope);

      for (const link of this.links) {
        if (link.info.img !== null) {
          const [x, y, r] = link.state.get(g_t);
          const ox = link.info.img.getWidth() / 2;
          const oy = link.info.img.getHeight() / 2;
          love.graphics.setColor(1, 1, 1);
          love.graphics.draw(link.info.img, x, y, r, 1, 1, ox, oy);
        }
      }

      if (DEBUG) {
        for (const link of this.links) {
          love.graphics.setColor(1, 0, 1);
          const [x, y] = link.body.getPosition();
          love.graphics.circle("fill", x, y, link.shape.getRadius());
        }
      }
    }
  }

  // Draws clouds in a repeating pattern of 1, 2, 3, 4 with an offset on each track.
  class CloudTrack {
    x: number;
    y: number;
    initial_offset: number;
    h_spacing = 50;
    img: any;
    w: number;
    speed: number;
    count: number;
    initial_img: number;

    constructor(x: number, y: number, offset: number, speed: number, img: any) {
      this.x = x;
      this.y = y;
      this.initial_offset = offset;
      this.img = img;
      this.w = this.h_spacing + this.img.getWidth();
      this.speed = speed; // px/s
      this.count = Math.floor(love.graphics.getWidth() / this.w + 2);
      this.initial_img = randInt(1, 4);
    }

    draw(): void {
      const abs_offset = this.initial_offset + this.speed * g_t;
      const offset = posMod(abs_offset, this.w);
      love.graphics.setColor(1, 1, 1, 0.3);
      for (let i = 1; i <= this.count; i++) {
        const x = this.x + (i - 1) * (this.img.getWidth() + this.h_spacing) + offset - this.w;
        const y = this.y;
        const img_no = Math.floor(abs_offset / this.w);
        const idx = posMod(this.initial_img + i - img_no, 4);
        love.graphics.draw(cloud_images[idx], x, y, -0.05);
      }
    }
  }

  class Clouds {
    tracks: CloudTrack[] = [];

    constructor() {
      const layer_height = 100;
      const max = Math.floor(love.graphics.getHeight() / layer_height) + 1;
      for (let i = 1; i <= max; i++) {
        this.tracks.push(
          new CloudTrack(0, 20 + (i - 1) * layer_height, (img_cloud_1.getWidth() / 2) * i, 40, img_cloud_1)
        );
      }
    }

    draw(): void {
      for (const track of this.tracks) {
        track.draw();
      }
    }
  }

  function createWorld(): void {
    if (world && typeof world.isDestroyed === "function" && !world.isDestroyed()) {
      world.destroy();
    }
    const [wx, wy] = love.graphics.getDimensions();
    world = love.physics.newWorld(0, 9.81 * 64);
    duckloon = new Duckloon(world, wx / 2, wy / 2 - 100);
    const [ax, ay] = duckloon.attachmentPoint();
    chain = new Chain(world, ax, ay, "  n o # g a m e # ", duckloon);
    clouds = new Clouds();

    g_objs = [chain, duckloon];
  }

  function decodePng(b64: string): any {
    return love.data.decode("data", "base64", b64);
  }

  love.load = function (): void {
    love.graphics.setBackgroundColor(43 / 255, 165 / 255, 223 / 255);
    love.physics.setMeter(64);

    const dpiscale: 1 | 2 = love.window.getDPIScale() > 1 ? 2 : 1;
    const settings = { dpiscale };

    const bg = NOGAME_ASSETS.bg[dpiscale];
    const ch = NOGAME_ASSETS.chain[dpiscale];
    const dk = NOGAME_ASSETS.duckloon[dpiscale];

    img_duckloon_normal = love.graphics.newImage(decodePng(dk.normal_png), settings);
    img_duckloon_blink = love.graphics.newImage(decodePng(dk.blink_png), settings);

    img_n = love.graphics.newImage(decodePng(ch.n_png), settings);
    img_o = love.graphics.newImage(decodePng(ch.o_png), settings);
    img_g = love.graphics.newImage(decodePng(ch.g_png), settings);
    img_a = love.graphics.newImage(decodePng(ch.a_png), settings);
    img_m = love.graphics.newImage(decodePng(ch.m_png), settings);
    img_e = love.graphics.newImage(decodePng(ch.e_png), settings);
    img_square = love.graphics.newImage(decodePng(ch.square_png), settings);

    img_cloud_1 = love.graphics.newImage(decodePng(bg.cloud_1_png), settings);
    img_cloud_2 = love.graphics.newImage(decodePng(bg.cloud_2_png), settings);
    img_cloud_3 = love.graphics.newImage(decodePng(bg.cloud_3_png), settings);
    img_cloud_4 = love.graphics.newImage(decodePng(bg.cloud_4_png), settings);

    cloud_images = [img_cloud_1, img_cloud_2, img_cloud_3, img_cloud_4];

    createWorld();
  };

  love.update = function (dt: number): void {
    g_t += dt;

    while (g_t > g_step) {
      world.update(STEP);
      g_step += STEP;
      for (const obj of g_objs) {
        obj.step();
      }
      g_step_count += 1;
    }

    for (const obj of g_objs) {
      obj.update(dt);
    }
  };

  love.draw = function (): void {
    clouds.draw();

    for (const obj of g_objs) {
      obj.draw();
    }

    if (DEBUG) {
      love.graphics.setColor(0, 0, 0, 0.5);
      love.graphics.print("FPS: " + love.timer.getFPS(), 50, 50);
      love.graphics.print("Time: " + g_t, 50, 65);
      love.graphics.print("g_step: " + g_step, 50, 80);
      love.graphics.print("Frame: " + g_frame_count, 50, 95);
      love.graphics.print("Step: " + g_step_count, 50, 110);
    }

    g_frame_count += 1;
  };

  love.mousepressed = function (_x: number, _y: number, _b: number, istouch: boolean, clicks: number): void {
    // Double-tap the screen (when using a touch screen) to exit.
    if (istouch && clicks === 2) {
      if (love.window.showMessageBox("Exit No-Game Screen", "", ["OK", "Cancel"]) === 1) {
        love.event.quit();
      }
    }
  };

  love.keypressed = function (key: string): void {
    if (key === "escape") {
      love.event.quit();
    }
  };

  love.resize = function (): void {
    createWorld();
  };

  love.conf = function (t: any): void {
    t.title = `LÖVE ${love._version} (${love._version_codename})`;
    t.gammacorrect = true;
    t.modules.audio = false;
    t.modules.sound = false;
    t.modules.joystick = false;
    t.window.resizable = true;
    t.window.highdpi = true;

    if (love._os === "iOS") {
      t.window.borderless = true;
    }
  };
}
