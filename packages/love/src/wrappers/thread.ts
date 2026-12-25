/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

// Node.js worker_threads implementation of love.thread.Thread
// Shares the same C++ love::thread::Channel registry and love::Object Variant transfers
// across the main thread and all worker threads via the context-aware liblove_node.node addon.

import { Worker, MessageChannel, receiveMessageOnPort } from "node:worker_threads";
import { fileURLToPath, pathToFileURL } from "node:url";
import { dirname, resolve } from "node:path";

const __dirname = dirname(fileURLToPath(import.meta.url));
const SELF_EXT = import.meta.url.endsWith(".ts") ? ".ts" : ".js";
const LOVE_INDEX_URL = pathToFileURL(resolve(__dirname, `../index${SELF_EXT}`)).href;

let nextThreadId = 1;

export interface LoveThread {
  type(): string;
  typeOf(name: string): boolean;
  start(...args: any[]): void;
  wait(): void;
  waitAsync(): Promise<void>;
  getError(): string | null;
  isRunning(): boolean;
  release(): boolean;
}

const WORKER_BOOTSTRAP = `
import { workerData, parentPort } from "node:worker_threads";
import { pathToFileURL } from "node:url";
import love from ${JSON.stringify(LOVE_INDEX_URL)};

const { code, filename, argsChannelName, doneSab, syncPort, sourceDir, isFused } = workerData;
const doneFlag = new Int32Array(doneSab);

let errMsg = null;

try {
  // Open thread-safe modules available inside worker threads
  love.openModule("data");
  love.openModule("thread");
  love.openModule("timer");
  love.openModule("math");
  love.openModule("system");
  love.openModule("filesystem");
  try { love.openModule("image"); } catch {}
  try { love.openModule("sound"); } catch {}

  // Retrieve start(...args) transferred via C++ love.thread.Channel (supports love::Object + primitives/objects)
  const argsChan = love.thread.getChannel(argsChannelName);
  const argCount = argsChan.pop() ?? 0;
  const startArgs = [];
  for (let i = 0; i < argCount; i++) {
    startArgs.push(argsChan.pop());
  }
  argsChan.clear();

  globalThis.love = love;
  globalThis.__loveThreadArgs = startArgs;

  // Execute worker code as an ES module via data: URL (supports TypeScript & ESM imports)
  const wrappedCode = code;
  const encoded = Buffer.from(wrappedCode, "utf8").toString("base64");
  const mod = await import("data:text/javascript;base64," + encoded);
  if (typeof mod.default === "function") {
    await mod.default(...startArgs);
  } else if (typeof mod.main === "function") {
    await mod.main(...startArgs);
  }
} catch (err) {
  errMsg = err instanceof Error ? (err.stack || err.message) : String(err);
} finally {
  syncPort.postMessage({ error: errMsg });
  syncPort.close();
  if (errMsg && parentPort) {
    parentPort.postMessage({ type: "error", error: errMsg });
  }
  Atomics.store(doneFlag, 0, 1);
  Atomics.notify(doneFlag, 0);
}
`;

export function initThread(love: any, threadMod: any): void {
  threadMod.newThread = function newThread(source: any): LoveThread {
    let code = "";
    let filename = "<thread>";

    if (typeof source === "string") {
      // LÖVE behavior: if string contains newline or isn't an existing PhysFS file, treat as code string
      const looksLikeCode = source.includes("\n") || source.includes(";");
      if (!looksLikeCode && love.filesystem && love.filesystem.getInfo?.(source)) {
        code = love.filesystem.read(source);
        filename = source;
      } else {
        code = source;
      }
    } else if (source && typeof source.getString === "function") {
      // FileData / ByteData / Data
      code = source.getString();
      if (typeof source.getFilename === "function") {
        filename = source.getFilename();
      }
    } else if (source && typeof source.read === "function") {
      // File
      code = source.read();
      if (typeof source.getFilename === "function") {
        filename = source.getFilename();
      }
    } else {
      throw new TypeError(
        "bad argument #1 to newThread (expected filename, FileData, File, or code string)"
      );
    }

    let worker: Worker | null = null;
    let running = false;
    let lastError: string | null = null;
    let doneSab: SharedArrayBuffer | null = null;
    let mainSyncPort: MessageChannel["port1"] | null = null;
    let exitPromise: Promise<void> | null = null;

    const finalizeFromSyncPort = () => {
      if (mainSyncPort) {
        const msg = receiveMessageOnPort(mainSyncPort);
        if (msg && msg.message && msg.message.error) {
          lastError = msg.message.error;
        }
        mainSyncPort.close();
        mainSyncPort = null;
      }
      running = false;
    };

    const threadObj: LoveThread = {
      type: () => "Thread",
      typeOf: (name: string) => name === "Thread" || name === "Object",

      start(...args: any[]): void {
        if (running) return;
        lastError = null;
        running = true;

        const id = nextThreadId++;
        const argsChannelName = `__lovejs_thread_args_${process.pid}_${id}_${Date.now()}`;
        const argsChan = threadMod.getChannel(argsChannelName);
        argsChan.clear();
        argsChan.push(args.length);
        for (const a of args) {
          argsChan.push(a);
        }

        doneSab = new SharedArrayBuffer(4);
        const { port1, port2 } = new MessageChannel();
        mainSyncPort = port1;

        const w = new Worker(WORKER_BOOTSTRAP, {
          eval: true,
          workerData: {
            code,
            filename,
            argsChannelName,
            doneSab,
            syncPort: port2,
          },
          transferList: [port2],
        });
        worker = w;

        w.on("message", (msg: any) => {
          if (msg && msg.type === "error") {
            lastError = msg.error;
            if (love.event && typeof love.event.push === "function") {
              try {
                love.event.push("threaderror", filename, msg.error);
              } catch {
                // ignore if event queue unavailable
              }
            }
          }
        });

        exitPromise = new Promise<void>((resolveExit) => {
          w.on("error", (err) => {
            lastError = err instanceof Error ? (err.stack || err.message) : String(err);
            running = false;
          });
          w.on("exit", () => {
            finalizeFromSyncPort();
            worker = null;
            resolveExit();
          });
        });
      },

      wait(): void {
        if (!running && !doneSab) return;
        if (doneSab) {
          const view = new Int32Array(doneSab);
          while (Atomics.load(view, 0) === 0) {
            Atomics.wait(view, 0, 0, 100);
          }
          finalizeFromSyncPort();
        }
      },

      async waitAsync(): Promise<void> {
        if (exitPromise) {
          await exitPromise;
        }
      },

      getError(): string | null {
        if (doneSab) {
          const view = new Int32Array(doneSab);
          if (Atomics.load(view, 0) === 1 && mainSyncPort) {
            finalizeFromSyncPort();
          }
        }
        return lastError;
      },

      isRunning(): boolean {
        if (doneSab) {
          const view = new Int32Array(doneSab);
          if (Atomics.load(view, 0) === 1) {
            finalizeFromSyncPort();
          }
        }
        return running;
      },

      release(): boolean {
        if (worker) {
          worker.terminate().catch(() => {});
          worker = null;
          running = false;
          return true;
        }
        return false;
      },
    };

    return threadObj;
  };
}
