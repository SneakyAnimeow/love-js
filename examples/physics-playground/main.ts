/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import love from "love";
import type { World, Body, Source } from "love";

let world: World;
let ground: Body;
let balls: Body[] = [];
let bounceSound: Source;
let bounces = 0;

function makeBeepSource(): Source {
  const rate = 44100;
  const count = Math.floor(rate * 0.06);
  const sd = love.sound.newSoundData(count, rate, 16, 1);
  for (let i = 0; i < count; i++) {
    const t = i / rate;
    const env = 1 - i / count;
    sd.setSample(i, Math.sin(2 * Math.PI * 520 * t) * 0.25 * env);
  }
  return love.audio.newSource(sd);
}

function spawnBall(x: number, y: number): void {
  const b = love.physics.newBody(world, x, y, "dynamic");
  const shape = love.physics.newCircleShape(16);
  const fix = love.physics.newFixture(b, shape, 1);
  fix.setRestitution(0.75);
  fix.setUserData("ball");
  balls.push(b);
}

export function load(): void {
  love.physics.setMeter(64);
  world = love.physics.newWorld(0, 9.81 * 64, true);
  bounceSound = makeBeepSource();

  ground = love.physics.newBody(world, 320, 450, "static");
  const groundShape = love.physics.newRectangleShape(600, 30);
  const groundFix = love.physics.newFixture(ground, groundShape);
  groundFix.setUserData("ground");

  world.setCallbacks((_a, _b) => {
    bounces++;
    bounceSound.stop();
    bounceSound.play();
  });

  spawnBall(280, 100);
  spawnBall(360, 60);
}

export function update(dt: number): void {
  world.update(dt);
}

export function mousepressed(x: number, y: number, button: number): void {
  if (button === 1) {
    spawnBall(x, y);
  }
}

export function keypressed(key: string): void {
  if (key === "escape") {
    love.event.quit(0);
  }
}

export function draw(): void {
  love.graphics.clear(0.08, 0.1, 0.16, 1);

  love.graphics.setColor(0.25, 0.55, 0.9, 1);
  const [gx, gy] = ground.getPosition();
  love.graphics.rectangle("fill", gx - 300, gy - 15, 600, 30);

  love.graphics.setColor(1, 0.45, 0.55, 1);
  for (const b of balls) {
    const [bx, by] = b.getPosition();
    love.graphics.circle("fill", bx, by, 16);
  }

  love.graphics.setColor(1, 1, 1, 1);
  love.graphics.print(`love-js TypeScript Physics | Balls: ${balls.length} | Bounces: ${bounces} (Click to spawn, Esc to quit)`, 16, 16);
}
