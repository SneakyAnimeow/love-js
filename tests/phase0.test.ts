/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { describe, it, expect } from "vitest";
import { Worker } from "node:worker_threads";
import { resolve } from "node:path";
import love from "../packages/love/src/index.ts";

describe("Phase 0: Lua-free love_core + context-aware Node-API addon", () => {
  it("loads liblove_node.node and returns LÖVE version tuple", () => {
    const [major, minor, rev, codename] = love.getVersion();
    expect(major).toBe(11);
    expect(minor).toBeGreaterThanOrEqual(5);
    expect(typeof rev).toBe("number");
    expect(codename).toBe("Mysterious Mysteries");
    expect(love._version).toBe(`${major}.${minor}-js`);
  });

  it("loads cleanly inside a worker_thread (context-aware N-API)", async () => {
    const addonPath = resolve("build/liblove_node.node");
    const result = await new Promise<[number, number, number, string]>((res, rej) => {
      const worker = new Worker(
        `
        const { parentPort, workerData } = require("node:worker_threads");
        const addon = require(workerData.addonPath);
        parentPort.postMessage(addon.getVersion());
        `,
        { eval: true, workerData: { addonPath } }
      );
      worker.once("message", res);
      worker.once("error", rej);
    });

    expect(result[0]).toBe(11);
    expect(result[3]).toBe("Mysterious Mysteries");
  });
});
