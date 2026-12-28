/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { describe, it, expect } from "vitest";
import { execFileSync } from "node:child_process";
import { resolve } from "node:path";

const WORKSPACE_ROOT = resolve(import.meta.dirname, "..");

describe("Phase 7 (3D Phase 1): love.d3 Math, Camera, Pass, PBR, Billboards, Cubemaps & Depth Occlusion", () => {
  it("renders lit 3D PBR primitives with hardware depth occlusion, billboard, cubemap skybox, and 2D HUD overlay", () => {
    const out = execFileSync(
      process.execPath,
      [
        "--input-type=module",
        "-e",
        `
        import love from "./packages/love/src/index.ts";

        let results = {};

        love.conf = (t) => {
          t.title = "love.d3 Phase 1 GPU Verify";
          t.window.width = 256;
          t.window.height = 256;
          t.window.vsync = 0;
        };

        love.load = () => {
          // Verify opt-out default + alias
          const hasD3 = Boolean(love.d3);
          const aliasMatches = love["3d"] === love.d3;

          // 1. Render to offscreen 3D Canvas with depth buffer:
          // Draw BLUE box far (z = -6) AFTER RED box near (z = -3).
          // Because hardware depth testing is ON, center pixel MUST stay RED!
          const canvas3d = love.d3.newRenderTarget(128, 128);
          love.d3.render({ target: canvas3d, clearColor: [0, 0, 0, 1] }, (pass) => {
            pass.setColor(1, 0, 0, 1);
            pass.box(0, 0, -3, 1.5, 1.5, 1.5); // near red box

            pass.setColor(0, 0, 1, 1);
            pass.box(0, 0, -6, 10, 10, 1);     // huge far blue wall drawn AFTER red box
          });

          const img = canvas3d.newImageData();
          const centerPx = img.getPixel(64, 64); // must be red-dominant (depth occlusion!)
          const cornerPx = img.getPixel(8, 8);   // outside red box, inside far blue wall -> blue-dominant!

          // 2. Test 2D billboard inside 3D + procedural skybox + custom camera + cubemap
          const spriteImgData = love.image.newImageData(16, 16);
          spriteImgData.mapPixel(() => [0, 1, 0, 1]);
          const greenTex = love.graphics.newImage(spriteImgData);

          const faceImgs = Array.from({ length: 6 }, () => {
            const fd = love.image.newImageData(8, 8);
            fd.mapPixel(() => [0.2, 0.4, 0.9, 1]);
            return fd;
          });
          const cubeImg = love.d3.newCubeImage(faceImgs);

          const canvas2 = love.d3.newRenderTarget(128, 128);
          const cam = love.d3.newCamera({ fov: 67, position: [0, 0, 0] });
          love.d3.render(cam, { target: canvas2, clearColor: [0, 0, 0, 1] }, (pass) => {
            pass.skybox(cubeImg);
            pass.setColor(1, 1, 1, 1);
            pass.billboard(greenTex, 0, 0, -2.5, 1.2, 1.2);
            pass.sphere(2, 0, -4, 0.5);
            pass.cylinder(-2, 0, -4, 0.4, 1.0);
            pass.capsule(0, 2, -5, 0.25, 0.6);
            pass.cone(2, 2, -5, 0.4, 0.8);
            pass.torus(-2, 2, -5, 0.35, 0.12);
            pass.grid(6, 6, -1.5);
          });

          const img2 = canvas2.newImageData();
          const billboardCenter = img2.getPixel(64, 64); // green billboard!
          const skyCorner = img2.getPixel(4, 4);         // blue cubemap skybox!

          // 3. Verify 2D LÖVE Canvas drawing right after 3D pass works cleanly (state restored!)
          love.graphics.setCanvas(canvas2);
          love.graphics.setColor(1, 1, 0, 1);
          love.graphics.rectangle("fill", 0, 0, 16, 16);
          love.graphics.setCanvas();
          const hudPx = canvas2.newImageData().getPixel(4, 4); // yellow 2D HUD overlay!

          // 4. Camera screenToWorldRay + audio listener sync
          const ray = cam.screenToWorldRay(64, 64, 128, 128);
          cam.syncAudioListener(love);

          results = {
            hasD3,
            aliasMatches,
            centerPx,
            cornerPx,
            billboardCenter,
            skyCorner,
            hudPx,
            rayDir: ray.direction.toArray(),
          };
          love.event.quit(0);
        };

        const code = await love.bootAndRun([]);
        console.log(JSON.stringify({ code, results }));
        process.exit(code);
        `,
      ],
      { cwd: WORKSPACE_ROOT, encoding: "utf8", timeout: 25000 }
    ).trim();

    const parsed = JSON.parse(out.split("\n").pop()!);
    expect(parsed.code).toBe(0);
    const r = parsed.results;
    expect(r.hasD3).toBe(true);
    expect(r.aliasMatches).toBe(true);

    // Depth occlusion: near red box beats far blue wall drawn after it
    expect(r.centerPx[0]).toBeGreaterThan(0.3);
    expect(r.centerPx[0]).toBeGreaterThan(r.centerPx[2] * 2);

    // Far blue wall visible around the red box
    expect(r.cornerPx[2]).toBeGreaterThan(0.3);
    expect(r.cornerPx[2]).toBeGreaterThan(r.cornerPx[0] * 2);

    // 2D green billboard inside 3D pass
    expect(r.billboardCenter[1]).toBeGreaterThan(0.5);
    expect(r.billboardCenter[1]).toBeGreaterThan(r.billboardCenter[0] * 2);

    // Cubemap skybox visible in corner
    expect(r.skyCorner[2]).toBeGreaterThan(0.5);

    // 2D yellow HUD overlay painted cleanly after 3D pass restored GL state
    expect(r.hudPx[0]).toBeGreaterThan(0.9);
    expect(r.hudPx[1]).toBeGreaterThan(0.9);
    expect(r.hudPx[2]).toBeLessThan(0.1);

    // Center ray points straight down -Z
    expect(r.rayDir[0]).toBeCloseTo(0, 3);
    expect(r.rayDir[1]).toBeCloseTo(0, 3);
    expect(r.rayDir[2]).toBeCloseTo(-1, 3);
  });

  it("supports opting out cleanly via t.modules.d3 = false without affecting 2D games", () => {
    const out = execFileSync(
      process.execPath,
      [
        "--input-type=module",
        "-e",
        `
        import love from "./packages/love/src/index.ts";
        love.conf = (t) => {
          t.modules.d3 = false;
          t.window.width = 160;
          t.window.height = 120;
          t.window.vsync = 0;
        };
        love.load = () => {
          console.log(JSON.stringify({ d3Undefined: love.d3 === undefined, hasGraphics: Boolean(love.graphics) }));
          love.event.quit(0);
        };
        const code = await love.bootAndRun([]);
        process.exit(code);
        `,
      ],
      { cwd: WORKSPACE_ROOT, encoding: "utf8", timeout: 20000 }
    ).trim();

    const parsed = JSON.parse(out.split("\n").pop()!);
    expect(parsed).toEqual({ d3Undefined: true, hasGraphics: true });
  });
});
