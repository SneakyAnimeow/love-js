// Copyright (c) 2026 SneakyAnimeow — MIT License (see LICENSE-MIT)

import { describe, it, expect, beforeAll } from "vitest";
import { execFileSync } from "node:child_process";
import love from "../packages/love/src/index.ts";

describe("Phase 2: math, image, font, full graphics, and nogame", () => {
  beforeAll(() => {
    love.openModule("filesystem");
    love.openModule("math");
    love.openModule("image");
    love.openModule("font");
    love.filesystem.init(process.execPath);
  });

  describe("love.math", () => {
    it("supports deterministic RandomGenerator, state round-trip, and module RNG", () => {
      const rng = love.math.newRandomGenerator(12345, 67890);
      expect(rng.type()).toBe("RandomGenerator");
      expect(rng.getSeed()).toEqual([12345, 67890]);

      const state = rng.getState();
      const seq1 = [rng.random(), rng.random(1, 100), rng.randomNormal(1, 0)];
      rng.setState(state);
      const seq2 = [rng.random(), rng.random(1, 100), rng.randomNormal(1, 0)];
      expect(seq2).toEqual(seq1);

      love.math.setRandomSeed(42);
      const a = love.math.random(1, 1000);
      love.math.setRandomSeed(42);
      expect(love.math.random(1, 1000)).toBe(a);
      rng.release();
    });

    it("supports Transform matrix math, inverse, and point transformations", () => {
      const t = love.math.newTransform(10, 20, 0, 2, 3);
      expect(t.type()).toBe("Transform");
      expect(t.isAffine2DTransform()).toBe(true);

      const [wx, wy] = t.transformPoint(5, 4);
      expect(wx).toBeCloseTo(20, 5);
      expect(wy).toBeCloseTo(32, 5);

      const [lx, ly] = t.inverseTransformPoint(wx, wy);
      expect(lx).toBeCloseTo(5, 5);
      expect(ly).toBeCloseTo(4, 5);

      const inv = t.inverse();
      const [ix, iy] = inv.transformPoint(wx, wy);
      expect(ix).toBeCloseTo(5, 5);
      expect(iy).toBeCloseTo(4, 5);

      expect(t.getMatrix()).toHaveLength(16);
      t.release();
      inv.release();
    });

    it("supports BezierCurve, noise, triangulate, isConvex, and color conversions", () => {
      const curve = love.math.newBezierCurve(0, 0, 50, 100, 100, 0);
      expect(curve.getDegree()).toBe(2);
      expect(curve.getControlPointCount()).toBe(3);
      expect(curve.getControlPoint(2)).toEqual([50, 100]);

      const [mx, my] = curve.evaluate(0.5);
      expect(mx).toBeCloseTo(50, 4);
      expect(my).toBeCloseTo(50, 4);
      expect(curve.render(3).length).toBeGreaterThanOrEqual(6);
      curve.release();

      for (const n of [
        love.math.noise(0.5),
        love.math.noise(0.5, 1.2),
        love.math.noise(0.5, 1.2, 2.3),
        love.math.noise(0.5, 1.2, 2.3, 3.4),
      ]) {
        expect(n).toBeGreaterThanOrEqual(0);
        expect(n).toBeLessThanOrEqual(1);
      }

      const square = [0, 0, 10, 0, 10, 10, 0, 10];
      expect(love.math.isConvex(square)).toBe(true);
      const tris = love.math.triangulate(square);
      expect(tris).toHaveLength(2);

      expect(love.math.colorToBytes(1, 0.5, 0, 1)).toEqual([255, 128, 0, 255]);
      const [r, g, b] = love.math.colorFromBytes(255, 0, 255);
      expect(r).toBeCloseTo(1, 5);
      expect(g).toBeCloseTo(0, 5);
      expect(b).toBeCloseTo(1, 5);

      const lin = love.math.gammaToLinear(0.5);
      expect(love.math.linearToGamma(lin)).toBeCloseTo(0.5, 4);
    });
  });

  describe("love.image", () => {
    it("supports ImageData pixels, atomic mapPixel (safe on throw), paste, getBuffer, and PNG round-trip", () => {
      const img = love.image.newImageData(8, 8);
      expect(img.type()).toBe("ImageData");
      expect(img.typeOf("Data")).toBe(true);
      expect(img.getDimensions()).toEqual([8, 8]);
      expect(img.getFormat()).toBe("rgba8");

      img.setPixel(2, 3, 1, 0.5, 0.25, 1);
      const [r, g, b, a] = img.getPixel(2, 3);
      expect(r).toBeCloseTo(1, 2);
      expect(g).toBeCloseTo(0.5, 2);
      expect(b).toBeCloseTo(0.25, 2);
      expect(a).toBeCloseTo(1, 2);

      // Zero-copy buffer reflects the pixel write at offset (3*8 + 2)*4
      const bytes = new Uint8Array(img.getBuffer());
      expect(bytes[(3 * 8 + 2) * 4]).toBe(255);

      // mapPixel transforms all pixels
      img.mapPixel((x: number, y: number) => [x / 7, y / 7, 0.5, 1]);
      const [mr, mg, mb, ma] = img.getPixel(7, 0);
      expect(mr).toBeCloseTo(1, 2);
      expect(mg).toBeCloseTo(0, 2);
      expect(mb).toBeCloseTo(0.5, 2);
      expect(ma).toBeCloseTo(1, 2);

      // Throwing inside mapPixel must unlock mutex (no deadlock on subsequent getPixel)
      expect(() =>
        img.mapPixel(() => {
          throw new Error("boom");
        })
      ).toThrow("boom");
      expect(img.getPixel(0, 0)[3]).toBeCloseTo(1, 2);

      // Paste into a destination ImageData
      const dst = love.image.newImageData(8, 8);
      dst.paste(img, 0, 0, 0, 0, 8, 8);
      expect(dst.getPixel(7, 0)[0]).toBeCloseTo(1, 2);

      // PNG encode -> decode round-trip
      const pngData = img.encode("png");
      expect(pngData.type()).toBe("FileData");
      expect(pngData.getSize()).toBeGreaterThan(20);
      const decoded = love.image.newImageData(pngData);
      expect(decoded.getDimensions()).toEqual([8, 8]);
      expect(decoded.getPixel(7, 0)[0]).toBeCloseTo(1, 2);

      decoded.release();
      pngData.release();
      dst.release();
      img.release();
    });
  });

  describe("love.font", () => {
    it("creates TrueType Rasterizer and GlyphData with valid metrics", () => {
      const rast = love.font.newTrueTypeRasterizer(18);
      expect(rast.type()).toBe("Rasterizer");
      expect(rast.getHeight()).toBeGreaterThan(0);
      expect(rast.hasGlyphs("A", "z")).toBe(true);

      const glyph = rast.getGlyphData("A");
      expect(glyph.type()).toBe("GlyphData");
      expect(glyph.typeOf("Data")).toBe(true);
      expect(glyph.getGlyphString()).toBe("A");
      expect(glyph.getAdvance()).toBeGreaterThan(0);
      const [gw, gh] = glyph.getDimensions();
      expect(gw).toBeGreaterThan(0);
      expect(gh).toBeGreaterThan(0);

      glyph.release();
      rast.release();
    });
  });

  describe("Live OpenGL Graphics (GPU-verified Canvas, Shader, SpriteBatch, Mesh, ParticleSystem, Text, NoGame)", () => {
    it("renders to Canvas, applies custom Shader, exercises all Phase 2 drawables, and reads back exact GPU pixels", () => {
      const out = execFileSync(
        process.execPath,
        [
          "--input-type=module",
          "-e",
          `
          import love from "./packages/love/src/index.ts";

          let results = {};

          love.conf = (t) => {
            t.title = "Phase 2 GPU Verify";
            t.window.width = 320;
            t.window.height = 240;
            t.window.vsync = 0;
          };

          love.load = () => {
            // 1. Window icon via ImageData
            const iconImg = love.image.newImageData(16, 16);
            iconImg.mapPixel(() => [0.2, 0.6, 1, 1]);
            const iconOk = love.window.setIcon(iconImg);

            // 2. Canvas renderTo + GPU pixel readback
            const canvas = love.graphics.newCanvas(64, 64);
            canvas.renderTo(() => {
              love.graphics.clear(1, 0, 0, 1);
              love.graphics.setColor(0, 1, 0, 1);
              love.graphics.rectangle("fill", 10, 10, 20, 20);
            });
            const readback = canvas.newImageData();
            const bgPixel = readback.getPixel(2, 2);
            const rectPixel = readback.getPixel(15, 15);

            // 3. Custom GLSL Shader with uniform send -> Canvas pixel readback
            const shader = love.graphics.newShader(\`
              extern vec4 tint;
              vec4 effect(vec4 color, Image tex, vec2 tc, vec2 sc) {
                return tint;
              }
            \`);
            const hasTint = shader.hasUniform("tint");
            shader.send("tint", [0.2, 0.4, 0.8, 1.0]);

            const shaderCanvas = love.graphics.newCanvas(32, 32);
            shaderCanvas.renderTo(() => {
              love.graphics.setShader(shader);
              love.graphics.setColor(1, 1, 1, 1);
              love.graphics.rectangle("fill", 0, 0, 32, 32);
              love.graphics.setShader();
            });
            const shaderReadback = shaderCanvas.newImageData();
            const shaderPixel = shaderReadback.getPixel(16, 16);

            // 4. Image, Quad, SpriteBatch, Mesh, ParticleSystem, Text, Font, Transform
            const tex = love.graphics.newImage(iconImg);
            const quad = love.graphics.newQuad(0, 0, 8, 8, tex);
            const sb = love.graphics.newSpriteBatch(tex, 16);
            const sbIdx = sb.add(quad, 10, 10);

            const mesh = love.graphics.newMesh([
              [0, 0, 0, 0, 1, 0, 0, 1],
              [30, 0, 1, 0, 0, 1, 0, 1],
              [15, 30, 0.5, 1, 0, 0, 1, 1],
            ], "triangles");

            const ps = love.graphics.newParticleSystem(tex, 32);
            ps.setParticleLifetime(1, 2);
            ps.emit(5);
            ps.update(0.016);

            const font = love.graphics.newFont(16);
            const [wrapW, wrapLines] = font.getWrap("Hello Phase 2 World", 60);
            const textObj = love.graphics.newText(font, "Phase 2 OK");

            const xform = love.math.newTransform(100, 50);
            love.graphics.push();
            love.graphics.applyTransform(xform);
            const transformed = love.graphics.transformPoint(10, 5);
            love.graphics.pop();

            // Draw all objects once
            love.graphics.draw(tex, quad, 0, 0);
            love.graphics.draw(sb, 0, 0);
            love.graphics.draw(mesh, 40, 40);
            love.graphics.draw(ps, 100, 100);
            love.graphics.draw(textObj, 10, 180);

            const stats = love.graphics.getStats();
            const limits = love.graphics.getSystemLimits();

            results = {
              iconOk,
              bgPixel,
              rectPixel,
              hasTint,
              shaderPixel,
              sbIdx,
              sbCount: sb.getCount(),
              meshVerts: mesh.getVertexCount(),
              psCount: ps.getCount(),
              wrapW,
              wrapLinesCount: wrapLines.length,
              textW: textObj.getWidth(),
              transformed,
              maxTexSize: limits.texturesize,
              imagesCount: stats.images,
            };

            love.event.quit(0);
          };

          const code = await love.bootAndRun([]);
          console.log(JSON.stringify({ code, results }));
          process.exit(code);
          `,
        ],
        { encoding: "utf8", timeout: 20000 }
      ).trim();

      const parsed = JSON.parse(out.split("\n").pop()!);
      expect(parsed.code).toBe(0);
      const r = parsed.results;
      expect(r.iconOk).toBe(true);
      expect(r.bgPixel[0]).toBeCloseTo(1, 1);
      expect(r.bgPixel[1]).toBeCloseTo(0, 1);
      expect(r.rectPixel[0]).toBeCloseTo(0, 1);
      expect(r.rectPixel[1]).toBeCloseTo(1, 1);
      expect(r.hasTint).toBe(true);
      expect(r.shaderPixel[0]).toBeCloseTo(0.2, 1);
      expect(r.shaderPixel[1]).toBeCloseTo(0.4, 1);
      expect(r.shaderPixel[2]).toBeCloseTo(0.8, 1);
      expect(r.sbIdx).toBe(1);
      expect(r.sbCount).toBe(1);
      expect(r.meshVerts).toBe(3);
      expect(r.psCount).toBe(5);
      expect(r.wrapLinesCount).toBeGreaterThanOrEqual(2);
      expect(r.textW).toBeGreaterThan(0);
      expect(r.transformed[0]).toBeCloseTo(110, 3);
      expect(r.transformed[1]).toBeCloseTo(55, 3);
      expect(r.maxTexSize).toBeGreaterThanOrEqual(2048);
    });

    it("boots the No Game screen cleanly when launched without a game path", () => {
      const out = execFileSync(
        process.execPath,
        [
          "--input-type=module",
          "-e",
          `
          import love from "./packages/love/src/index.ts";
          let title = "";
          setTimeout(() => {
            title = love.window.getTitle();
            love.event.quit(0);
          }, 250);
          const code = await love.bootAndRun([]);
          console.log(JSON.stringify({ code, title }));
          process.exit(code);
          `,
        ],
        { encoding: "utf8", timeout: 15000 }
      ).trim();

      const parsed = JSON.parse(out.split("\n").pop()!);
      expect(parsed.code).toBe(0);
      expect(parsed.title).toMatch(/LÖVE 11\.5-js/i);
    });
  });
});
