// Copyright (c) 2026 SneakyAnimeow — MIT License (see LICENSE-MIT)

import { describe, it, expect, beforeAll } from "vitest";
import { resolve } from "node:path";
import { execFileSync } from "node:child_process";
import love from "../packages/love/src/index.ts";
import { shaderCodeToGLSL, transformGLSLErrorMessages } from "../packages/love/src/wrappers/graphicsShader.ts";

describe("Phase 1: Runtime Bridge & Tier 1 Modules", () => {
  beforeAll(() => {
    love.openModule("filesystem");
    love.openModule("timer");
    love.openModule("system");
    love.openModule("event");
    love.filesystem.init(process.execPath);
  });

  describe("Versioning (11.6)", () => {
    it("reports 11.6 and is compatible with 11.6, 11.5, and 11.4", () => {
      expect(love._version).toBe("11.6");
      expect(love.isVersionCompatible("11.6")).toBe(true);
      expect(love.isVersionCompatible("11.5")).toBe(true);
      expect(love.isVersionCompatible("11.4")).toBe(true);
    });
  });

  describe("love.data & Object lifecycle", () => {
    it("creates ByteData, supports zero-copy ArrayBuffer view, typeOf inheritance, and explicit release", () => {
      const bd = love.data.newByteData("hello");
      expect(bd.type()).toBe("ByteData");
      expect(bd.typeOf("ByteData")).toBe(true);
      expect(bd.typeOf("Data")).toBe(true);
      expect(bd.typeOf("Object")).toBe(true);
      expect(bd.typeOf("File")).toBe(false);
      expect(bd.getSize()).toBe(5);
      expect(bd.getString()).toBe("hello");

      // Zero-copy mutation via external ArrayBuffer
      const view = new Uint8Array(bd.getBuffer());
      view[0] = "H".charCodeAt(0);
      expect(bd.getString()).toBe("Hello");

      // DataView slice
      const slice = love.data.newDataView(bd, 1, 4);
      expect(slice.type()).toBe("DataView");
      expect(slice.getString()).toBe("ello");

      // Clone
      const cloned = bd.clone();
      expect(cloned).not.toBe(bd);
      expect(cloned.getString()).toBe("Hello");

      // Explicit release invalidates further use
      expect(bd.release()).toBe(true);
      expect(bd.release()).toBe(false);
      expect(() => bd.getSize()).toThrow(/released/i);
      slice.release();
      cloned.release();
    });

    it("supports compress/decompress, encode/decode, and hash", () => {
      const input = "LÖVE JS on Node.js! ".repeat(20);
      const compressed = love.data.compress("data", "zlib", input);
      expect(compressed.type()).toBe("CompressedData");
      expect(compressed.getFormat()).toBe("zlib");
      expect(compressed.getSize()).toBeLessThan(input.length);
      expect(love.data.decompress("string", compressed)).toBe(input);

      const b64 = love.data.encode("string", "base64", "hello world");
      expect(b64).toBe("aGVsbG8gd29ybGQ=");
      expect(love.data.decode("string", "base64", b64)).toBe("hello world");

      const sha = love.data.hash("sha256", "abc");
      expect(Buffer.from(sha).toString("hex")).toBe(
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
      );
      compressed.release();
    });

    it("implements Lua 5.3 compatible love.data.pack / unpack / getPackedSize", () => {
      expect(love.data.getPackedSize("<I2f")).toBe(6);

      const packed = love.data.pack("data", "<I2b>I4fdz", 0x1234, -42, 0xdeadbeef, 1.5, 3.25, "lovejs");
      expect(packed.type()).toBe("ByteData");

      const unpacked = love.data.unpack("<I2b>I4fdz", packed);
      expect(unpacked[0]).toBe(0x1234);
      expect(unpacked[1]).toBe(-42);
      expect(unpacked[2]).toBe(0xdeadbeef);
      expect(unpacked[3]).toBeCloseTo(1.5, 5);
      expect(unpacked[4]).toBeCloseTo(3.25, 10);
      expect(unpacked[5]).toBe("lovejs");
      expect(unpacked[6]).toBe(packed.getSize() + 1); // 1-based next position
      packed.release();
    });
  });

  describe("love.event & weak === object identity cache", () => {
    it("preserves exact JS wrapper identity (===) across C++ Variant round-trips", () => {
      love.event.clear();
      const bd = love.data.newByteData("identity-test");
      love.event.push("custom", 42, "abc", bd, { ok: true, list: [1, 2, 3] });

      const events = [...love.event.poll()];
      expect(events.length).toBe(1);
      const [name, num, str, poppedObj, table] = events[0];
      expect(name).toBe("custom");
      expect(num).toBe(42);
      expect(str).toBe("abc");
      expect(poppedObj).toBe(bd); // exact === identity!
      expect(table).toEqual({ ok: true, list: [1, 2, 3] });
      bd.release();
    });
  });

  describe("love.timer & love.system", () => {
    it("measures monotonic time and returns system info tuples", () => {
      const t0 = love.timer.getTime();
      love.timer.sleep(0.01);
      const t1 = love.timer.getTime();
      expect(t1).toBeGreaterThan(t0);

      const expectedOS =
        process.platform === "darwin"
          ? "OS X"
          : process.platform === "win32"
            ? "Windows"
            : "Linux";
      expect(love.system.getOS()).toBe(expectedOS);
      expect(love.system.getProcessorCount()).toBeGreaterThan(0);
      const [state] = love.system.getPowerInfo();
      expect(typeof state).toBe("string");
    });
  });

  describe("love.filesystem & PhysFS TypeScript module loader", () => {
    it("mounts examples/hello-ts via PhysFS and imports TypeScript modules via Node module.registerHooks", () => {
      const exampleDir = resolve("examples/hello-ts");
      love.filesystem.setSource(exampleDir);

      const info = love.filesystem.getInfo("main.ts");
      expect(info?.type).toBe("file");
      const items = love.filesystem.getDirectoryItems("");
      expect(items).toContain("main.ts");
      expect(items).toContain("helper.ts");

      // Exercise the real Node 22 module.registerHooks() PhysFS loader in a clean Node process.
      const out = execFileSync(
        process.execPath,
        [
          "--input-type=module",
          "-e",
          `
          import love from "./packages/love/src/index.ts";
          import { installPhysfsModuleHooks, importFromPhysfs } from "./packages/love/src/loader.ts";
          love.openModule("filesystem");
          love.filesystem.init(process.execPath);
          love.filesystem.setSource(${JSON.stringify(exampleDir)});
          installPhysfsModuleHooks(love);
          const helper = await importFromPhysfs(love, "helper");
          console.log(helper.greeting("PhysFS"));
          `,
        ],
        { encoding: "utf8" }
      ).trim();

      expect(out).toBe("Hello from LÖVE running on PhysFS!");
    });
  });

  describe("End-to-end SDL2/OpenGL window + libuv async smoke test", () => {
    it("boots a TypeScript game, opens a window, renders frames, fires libuv timer, and quits cleanly", () => {
      const out = execFileSync(
        process.execPath,
        [
          "--input-type=module",
          "-e",
          `
          import love from "./packages/love/src/index.ts";

          let frames = 0;
          let timerFired = false;
          let rendererInfo = null;

          love.conf = (t) => {
            t.title = "Phase 1 Smoke Test";
            t.window.width = 320;
            t.window.height = 240;
            t.window.vsync = 0;
          };

          love.load = async () => {
            rendererInfo = love.graphics.getRendererInfo();
            love.graphics.setBackgroundColor(0.1, 0.2, 0.3, 1);
            love.graphics.setNewFont(14);
            setTimeout(() => { timerFired = true; }, 20);
          };

          love.update = () => {
            frames++;
            if (frames >= 5 && timerFired) {
              love.event.quit(0);
            }
          };

          love.draw = () => {
            love.graphics.setColor(1, 0.5, 0.2, 1);
            love.graphics.rectangle("fill", 20, 20, 80, 60);
            love.graphics.circle("line", 160, 120, 40);
            love.graphics.setColor(1, 1, 1, 1);
            love.graphics.print("Smoke OK", 10, 10);
          };

          const code = await love.bootAndRun([]);
          console.log(JSON.stringify({ code, frames, timerFired, renderer: rendererInfo?.[0] }));
          process.exit(code);
          `,
        ],
        { encoding: "utf8", timeout: 15000 }
      ).trim();

      const result = JSON.parse(out.split("\n").pop()!);
      expect(result.code).toBe(0);
      expect(result.frames).toBeGreaterThanOrEqual(5);
      expect(result.timerFired).toBe(true);
      expect(result.renderer).toMatch(/OpenGL/i);
    });

    it("boots examples/hello-ts end-to-end (conf.ts + main.ts + ./helper.ts + import love)", () => {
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
          const code = await love.bootAndRun(["examples/hello-ts"]);
          console.log(JSON.stringify({ code, title }));
          process.exit(code);
          `,
        ],
        { encoding: "utf8", timeout: 15000 }
      ).trim();

      const result = JSON.parse(out.split("\n").pop()!);
      expect(result.code).toBe(0);
      expect(result.title).toBe("LÖVE JS — Hello TypeScript!");
    });
  });

  describe("GLSL shader wrapper port", () => {
    it("transpiles LÖVE pixel/vertex shader snippets and formats compiler errors", () => {
      const mockGfx = { getSupported: () => ({ glsl3: true }), isGammaCorrect: () => false };
      const [vert, pix] = shaderCodeToGLSL(
        mockGfx,
        false,
        `vec4 effect(vec4 c, Image tex, vec2 tc, vec2 pc) { return Texel(tex, tc) * c; }`
      );
      expect(vert).toBeNull();
      expect(pix).toContain("#version 330 core");
      expect(pix).toContain("#define LOVE_GLSL1_ON_GLSL3 1");
      expect(pix).toContain("vec4 effect(");

      const formatted = transformGLSLErrorMessages(
        "Cannot compile pixel shader code:\nERROR: 0:12: undeclared identifier 'foo'"
      );
      expect(formatted).toContain("Line 12: ERROR: undeclared identifier 'foo'");
    });
  });
});
