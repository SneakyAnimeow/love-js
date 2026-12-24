/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import love from "love";
import { greeting } from "./helper.ts";

let angle = 0;
let asyncStatus = "Waiting for Node.js async timer...";
let lastKey = "(none)";
let frameCount = 0;

love.load = async () => {
  love.graphics.setBackgroundColor(0.11, 0.14, 0.2, 1);
  love.graphics.setNewFont(18);

  // Demonstrate Node.js libuv async timers working concurrently with the 60fps render loop.
  setTimeout(() => {
    const nodeVer = (globalThis as { process?: { version?: string } }).process?.version ?? "Node";
    asyncStatus = `Node ${nodeVer} libuv timer fired cleanly while rendering!`;
  }, 300);
};

love.update = (dt: number) => {
  angle += dt * 1.5;
  frameCount++;
};

love.keypressed = (key: string) => {
  lastKey = key;
  if (key === "escape") {
    love.event.quit(0);
  }
};

love.draw = () => {
  const [w, h] = love.graphics.getDimensions();

  love.graphics.push();
  love.graphics.translate(w / 2, h / 2);
  love.graphics.rotate(angle);
  love.graphics.setColor(0.25, 0.78, 0.96, 1);
  love.graphics.rectangle("fill", -90, -90, 180, 180, 18, 18);
  love.graphics.setColor(1, 0.85, 0.3, 1);
  love.graphics.circle("line", 0, 0, 120);
  love.graphics.pop();

  love.graphics.setColor(1, 1, 1, 1);
  love.graphics.print(greeting("TypeScript + Node.js"), 24, 24);
  love.graphics.print(`FPS: ${love.timer.getFPS()} | Frames: ${frameCount}`, 24, 54);
  love.graphics.print(`Async status: ${asyncStatus}`, 24, 84);
  love.graphics.print(`Last key: ${lastKey} (Press Esc to quit)`, 24, 114);
};
