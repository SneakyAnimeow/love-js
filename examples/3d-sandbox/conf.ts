/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

export function conf(t: any) {
  t.title = "love-js 3D Sandbox (love.d3 + JoltPhysics)";
  t.window.width = 1280;
  t.window.height = 720;
  t.window.resizable = true;
  t.window.vsync = 1;
  t.window.msaa = 4;
  t.window.depth = 24;
}
