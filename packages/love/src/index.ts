/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { createRequire } from "node:module";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";
import { initGraphicsShaders } from "./wrappers/graphicsShader.ts";
import { initGraphicsVideo } from "./wrappers/graphicsVideo.ts";
import { initThread } from "./wrappers/thread.ts";
import { bootAndRun } from "./boot.ts";
import socket from "./compat/socket.ts";
import utf8 from "./compat/utf8.ts";

const require = createRequire(import.meta.url);
const __dirname = dirname(fileURLToPath(import.meta.url));
const addonPath = resolve(__dirname, "../../../build/liblove_node.node");

const native: any = require(addonPath);

const openedModules = new Set<string>(["data"]);

export function openModule(name: string): any {
  if (openedModules.has(name) && native[name]) {
    return native[name];
  }
  const mod = native._openModule(name);
  openedModules.add(name);

  // Attach JS/TS layer conveniences matching LÖVE's embedded wrap_*.lua shims.
  if (name === "event") {
    mod.poll = function* poll(): IterableIterator<any[]> {
      let ev: any[] | null;
      while ((ev = mod.poll_i()) !== null) {
        yield ev;
      }
    };
  } else if (name === "graphics") {
    initGraphicsShaders(mod);
    initGraphicsVideo(native, mod);
  } else if (name === "thread") {
    initThread(native, mod);
  }

  return mod;
}

native.openModule = openModule;
native.bootAndRun = (argv?: string[]) => bootAndRun(native, argv);

// Expose global `love` so classic LÖVE games (`love.load = ...`) work without extra boilerplate.
(globalThis as any).love = native;

export { bootAndRun, socket, utf8 };
export default native;
