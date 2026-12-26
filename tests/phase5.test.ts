/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { describe, it, expect } from "vitest";
import { execFileSync } from "node:child_process";
import { mkdtempSync, writeFileSync, rmSync, existsSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import love from "../packages/love/src/index.ts";

const WORKSPACE_ROOT = resolve(import.meta.dirname, "..");
const CLI_PATH = resolve(WORKSPACE_ROOT, "packages/cli/src/index.ts");

describe("Phase 5: .love archives, CLI packaging, TypeScript types, GC & concurrency hardening", () => {
  it("passes strict TypeScript typecheck across all 19 module declarations and examples", () => {
    execFileSync("npx", ["tsc", "-p", "tsconfig.json"], {
      cwd: WORKSPACE_ROOT,
      encoding: "utf8",
      timeout: 20000,
    });
  });

  it("packs a multi-file TypeScript game + assets into a .love zip archive and executes it via PhysFS", () => {
    const workDir = mkdtempSync(join(tmpdir(), "lovejs-archive-test-"));
    try {
      const gameDir = join(workDir, "zipgame");
      const archivePath = join(workDir, "zipgame.love");
      execFileSync("mkdir", ["-p", gameDir]);

      writeFileSync(
        join(gameDir, "conf.ts"),
        `
        export function conf(t: any) {
          t.title = "ZipArchiveTS";
          t.window.width = 240;
          t.window.height = 160;
          t.window.vsync = 0;
        }
        `,
        "utf8"
      );

      writeFileSync(
        join(gameDir, "data.txt"),
        "HELLO_FROM_LOVE_ZIP_ARCHIVE",
        "utf8"
      );

      writeFileSync(
        join(gameDir, "mathutil.ts"),
        `export function doubleSum(a: number, b: number): number { return (a + b) * 2; }\n`,
        "utf8"
      );

      writeFileSync(
        join(gameDir, "main.ts"),
        `
        import love from "love";
        import utf8 from "utf8";
        import { doubleSum } from "./mathutil.ts";

        export function load() {
          const [txt] = love.filesystem.read("data.txt");
          const title = love.window.getTitle();
          const ulen = utf8.len("Aé🚀");
          const sum = doubleSum(10, 11);
          console.log(JSON.stringify({ ok: true, txt, title, ulen, sum }));
          love.event.quit(0);
        }
        `,
        "utf8"
      );

      // 1. Pack via CLI `love-js pack`
      execFileSync(process.execPath, [CLI_PATH, "pack", gameDir, archivePath], {
        cwd: WORKSPACE_ROOT,
        encoding: "utf8",
        timeout: 15000,
      });
      expect(existsSync(archivePath)).toBe(true);

      // 2. Run the packed .love archive via CLI
      const out = execFileSync(process.execPath, [CLI_PATH, archivePath], {
        cwd: WORKSPACE_ROOT,
        encoding: "utf8",
        timeout: 20000,
      }).trim();

      const parsed = JSON.parse(out.split("\n").pop()!);
      expect(parsed).toEqual({
        ok: true,
        txt: "HELLO_FROM_LOVE_ZIP_ARCHIVE",
        title: "ZipArchiveTS",
        ulen: 3,
        sum: 42,
      });
    } finally {
      rmSync(workDir, { recursive: true, force: true });
    }
  });

  it("builds a self-contained love-js bundle via `love-js build` and runs its launcher", () => {
    const workDir = mkdtempSync(join(tmpdir(), "lovejs-build-test-"));
    try {
      const gameDir = join(workDir, "bundled-game");
      const outDir = join(workDir, "dist-out");
      execFileSync("mkdir", ["-p", gameDir]);

      writeFileSync(
        join(gameDir, "conf.ts"),
        `export function conf(t: any) { t.window.width = 200; t.window.height = 120; t.window.vsync = 0; }\n`,
        "utf8"
      );
      writeFileSync(
        join(gameDir, "main.ts"),
        `
        import love from "love";
        export function load() {
          console.log(JSON.stringify({ bundled: true, os: love.system.getOS() }));
          love.event.quit(0);
        }
        `,
        "utf8"
      );

      execFileSync(process.execPath, [CLI_PATH, "build", gameDir, outDir, "--lite"], {
        cwd: WORKSPACE_ROOT,
        encoding: "utf8",
        timeout: 15000,
      });

      const launcher = join(outDir, "run.mjs");
      expect(existsSync(launcher)).toBe(true);
      expect(existsSync(join(outDir, "bundled-game.love"))).toBe(true);
      expect(existsSync(join(outDir, "build/liblove_node.node"))).toBe(true);

      const out = execFileSync(process.execPath, [launcher], {
        cwd: outDir,
        encoding: "utf8",
        timeout: 20000,
      }).trim();
      const parsed = JSON.parse(out.split("\n").pop()!);
      expect(parsed.bundled).toBe(true);
      expect(typeof parsed.os).toBe("string");
    } finally {
      rmSync(workDir, { recursive: true, force: true });
    }
  });

  it("handles heavy GC churn across native Objects, Box2D userData/callbacks, and Data buffers without crashes or leaks", () => {
    const out = execFileSync(
      process.execPath,
      [
        "--expose-gc",
        "--input-type=module",
        "-e",
        `
        import love from "./packages/love/src/index.ts";
        love.openModule("data");
        love.openModule("math");
        love.openModule("image");
        love.openModule("sound");
        love.openModule("physics");
        love.openModule("thread");

        global.gc();
        const rssStart = process.memoryUsage().rss;

        for (let round = 0; round < 5; round++) {
          const world = love.physics.newWorld(0, 9.8, true);
          world.setCallbacks(() => {}, () => {});

          for (let i = 0; i < 400; i++) {
            const bd = love.data.newByteData(256);
            const img = love.image.newImageData(8, 8);
            const sd = love.sound.newSoundData(64, 44100, 16, 1);
            const xf = love.math.newTransform(i, i);
            const ch = love.thread.newChannel();
            ch.push({ i, round });

            const body = love.physics.newBody(world, i, 0, "dynamic");
            const shape = love.physics.newCircleShape(5);
            const fix = love.physics.newFixture(body, shape, 1);
            body.setUserData({ idx: i, tag: "stress" });
            fix.setUserData("fix-" + i);
            // Explicitly release half, let GC finalize the other half
            if (i % 2 === 0) {
              bd.release();
              img.release();
              sd.release();
              xf.release();
            }
          }

          world.update(1 / 60);
          world.destroy();
          global.gc();
        }

        global.gc();
        const rssEnd = process.memoryUsage().rss;
        const deltaMB = (rssEnd - rssStart) / (1024 * 1024);
        console.log(JSON.stringify({ ok: true, deltaMB: Number(deltaMB.toFixed(2)) }));
        `,
      ],
      { cwd: WORKSPACE_ROOT, encoding: "utf8", timeout: 20000 }
    ).trim();

    const parsed = JSON.parse(out.split("\n").pop()!);
    expect(parsed.ok).toBe(true);
    // Bounded memory growth (< 100 MB after 2,000+ native object churn cycles)
    expect(parsed.deltaMB).toBeLessThan(100);
  });

  it("maintains exact atomic consistency across 4 concurrent worker_threads hammering a shared Channel", () => {
    love.openModule("data");
    love.openModule("thread");

    const counterChan = love.thread.getChannel("phase5_atomic_counter");
    const doneChan = love.thread.getChannel("phase5_worker_done");
    counterChan.clear();
    doneChan.clear();
    counterChan.push(0);

    const workerCode = `
      const [workerId, iters] = globalThis.__loveThreadArgs;
      const counter = love.thread.getChannel("phase5_atomic_counter");
      const done = love.thread.getChannel("phase5_worker_done");
      for (let i = 0; i < iters; i++) {
        counter.performAtomic((c) => {
          const cur = c.pop();
          c.push(cur + 1);
        });
      }
      done.push(love.data.newByteData("worker-" + workerId));
    `;

    const workers = Array.from({ length: 4 }, () => love.thread.newThread(workerCode));
    workers.forEach((w, idx) => w.start(idx + 1, 50));
    workers.forEach((w) => w.wait());

    for (const w of workers) {
      expect(w.isRunning()).toBe(false);
      expect(w.getError()).toBeNull();
    }

    expect(counterChan.pop()).toBe(200);

    const finishedNames: string[] = [];
    while (doneChan.getCount() > 0) {
      finishedNames.push(doneChan.pop().getString());
    }
    expect(finishedNames.sort()).toEqual(["worker-1", "worker-2", "worker-3", "worker-4"]);
  });

  it("boots examples/physics-playground cleanly via CLI", () => {
    const out = execFileSync(
      process.execPath,
      [
        "--input-type=module",
        "-e",
        `
        import love from "./packages/love/src/index.ts";
        setTimeout(() => love.event.quit(0), 250);
        const code = await love.bootAndRun(["./examples/physics-playground"]);
        console.log(JSON.stringify({ code, title: love.window.getTitle() }));
        process.exit(code);
        `,
      ],
      { cwd: WORKSPACE_ROOT, encoding: "utf8", timeout: 15000 }
    ).trim();

    const parsed = JSON.parse(out.split("\n").pop()!);
    expect(parsed.code).toBe(0);
    expect(parsed.title).toBe("love-js Physics Playground");
  });
});
