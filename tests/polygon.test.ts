/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { describe, it, expect } from "vitest";
import { execFileSync } from "node:child_process";

describe("love.graphics.polygon loop closing & validation", () => {
  it("closes fill & line polygons (including left edge / 3-vertex triangle) and rejects < 3 vertices", () => {
    const out = execFileSync(
      process.execPath,
      [
        "--input-type=module",
        "-e",
        `
        import love from "./packages/love/src/index.ts";

        let results = {};

        love.conf = (t) => {
          t.title = "Polygon Regression Test";
          t.window.width = 128;
          t.window.height = 128;
          t.window.vsync = 0;
        };

        function checkError(fn) {
          try {
            fn();
            return null;
          } catch (err) {
            return err instanceof Error ? err.message : String(err);
          }
        }

        love.load = () => {
          // 1. Validation: < 3 vertices must throw matching upstream LÖVE
          results.err2Varargs = checkError(() => love.graphics.polygon("fill", 10, 10, 50, 10));
          results.err1Array = checkError(() => love.graphics.polygon("fill", [10, 10]));
          results.err0Array = checkError(() => love.graphics.polygon("line", []));

          // 2. 3-vertex triangle fill (previously dropped 3rd vertex -> nothing rendered)
          const triCanvas = love.graphics.newCanvas(64, 64);
          triCanvas.renderTo(() => {
            love.graphics.clear(1, 0, 0, 1);
            love.graphics.setColor(0, 1, 0, 1);
            love.graphics.polygon("fill", 10, 10, 50, 10, 10, 50);
          });
          results.triInside = triCanvas.newImageData().getPixel(20, 20);

          // 3. 4-vertex filled square (array form): verify all quadrants incl. bottom-left
          const sqCanvas = love.graphics.newCanvas(64, 64);
          sqCanvas.renderTo(() => {
            love.graphics.clear(1, 0, 0, 1);
            love.graphics.setColor(0, 1, 0, 1);
            love.graphics.polygon("fill", [10, 10, 50, 10, 50, 50, 10, 50]);
          });
          const sqImg = sqCanvas.newImageData();
          results.sqTopRight = sqImg.getPixel(40, 20);
          results.sqBottomLeft = sqImg.getPixel(18, 42);
          results.sqLeftEdge = sqImg.getPixel(12, 30);

          // 4. Rounded-rect perimeter fill matching Balatro draw_pixellated_rect fan layout
          // (previously had swallowtail cutout on left edge from center to last vertex)
          const rectCanvas = love.graphics.newCanvas(64, 64);
          rectCanvas.renderTo(() => {
            love.graphics.clear(1, 0, 0, 1);
            love.graphics.setColor(0, 1, 0, 1);
            const verts = [
              10, 15,  15, 10,
              45, 10,  50, 15,
              50, 45,  45, 50,
              15, 50,  10, 45,
            ];
            love.graphics.polygon("fill", verts);
          });
          const rectImg = rectCanvas.newImageData();
          results.rectTop = rectImg.getPixel(30, 14);
          results.rectRight = rectImg.getPixel(46, 30);
          results.rectBottom = rectImg.getPixel(30, 46);
          results.rectLeft = rectImg.getPixel(14, 30);

          // 5. Line polygon closes the final segment back to vertex 0 (left edge at x=10)
          const lineCanvas = love.graphics.newCanvas(64, 64);
          lineCanvas.renderTo(() => {
            love.graphics.clear(1, 0, 0, 1);
            love.graphics.setColor(0, 1, 0, 1);
            love.graphics.setLineWidth(3);
            love.graphics.polygon("line", 10, 10, 50, 10, 50, 50, 10, 50);
          });
          const lineImg = lineCanvas.newImageData();
          results.lineTop = lineImg.getPixel(30, 10);
          results.lineRight = lineImg.getPixel(50, 30);
          results.lineBottom = lineImg.getPixel(30, 50);
          results.lineLeft = lineImg.getPixel(10, 30);
          results.lineCenter = lineImg.getPixel(30, 30);

          love.event.quit(0);
        };

        love.draw = () => {};

        await love.bootAndRun([]);
        console.log("POLYGON_JSON:" + JSON.stringify(results));
        `,
      ],
      { cwd: process.cwd(), encoding: "utf8", timeout: 20000 }
    );

    const line = out.split("\n").find((l) => l.startsWith("POLYGON_JSON:"));
    expect(line).toBeTruthy();
    const r = JSON.parse(line!.slice("POLYGON_JSON:".length));

    expect(r.err2Varargs).toMatch(/Need at least three vertices/i);
    expect(r.err1Array).toMatch(/Need at least three vertices/i);
    expect(r.err0Array).toMatch(/Need at least three vertices/i);

    // Filled triangle
    expect(r.triInside[1]).toBeGreaterThan(0.9);
    expect(r.triInside[0]).toBeLessThan(0.1);

    // Filled square
    for (const p of [r.sqTopRight, r.sqBottomLeft, r.sqLeftEdge]) {
      expect(p[1]).toBeGreaterThan(0.9);
      expect(p[0]).toBeLessThan(0.1);
    }

    // Rounded-rect perimeter (left edge must be filled, no swallowtail cutout)
    for (const p of [r.rectTop, r.rectRight, r.rectBottom, r.rectLeft]) {
      expect(p[1]).toBeGreaterThan(0.9);
      expect(p[0]).toBeLessThan(0.1);
    }

    // Outlined square (left edge must be closed; center remains background red)
    for (const p of [r.lineTop, r.lineRight, r.lineBottom, r.lineLeft]) {
      expect(p[1]).toBeGreaterThan(0.9);
      expect(p[0]).toBeLessThan(0.1);
    }
    expect(r.lineCenter[0]).toBeGreaterThan(0.9);
    expect(r.lineCenter[1]).toBeLessThan(0.1);
  });
});
