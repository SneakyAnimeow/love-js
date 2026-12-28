/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { createRequire } from "node:module";
import { existsSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";
import { initGraphicsShaders } from "./wrappers/graphicsShader.ts";
import { initGraphicsVideo } from "./wrappers/graphicsVideo.ts";
import { initThread } from "./wrappers/thread.ts";
import { createD3Module } from "./d3/index.ts";
import { bootAndRun } from "./boot.ts";
import socket from "./compat/socket.ts";
import utf8 from "./compat/utf8.ts";

const require = createRequire(import.meta.url);
const __dirname = dirname(fileURLToPath(import.meta.url));

const SUPPORTED_PLATFORMS = [
  "darwin-arm64",
  "darwin-x64",
  "linux-x64",
  "linux-arm64",
  "win32-x64",
  "win32-arm64",
] as const;

function loadNativeAddon(): any {
  // 1. Explicit override via environment variable.
  const envAddonPath = process.env.LOVE_JS_ADDON_PATH;
  if (envAddonPath) {
    const resolvedEnvPath = resolve(envAddonPath);
    if (!existsSync(resolvedEnvPath)) {
      throw new Error(
        `LOVE_JS_ADDON_PATH is set to '${envAddonPath}', but no native addon exists at ${resolvedEnvPath}.`
      );
    }
    return require(resolvedEnvPath);
  }

  // 2. Local build (monorepo / `npm run build`).
  const localBuildPath = resolve(__dirname, "../../../build/liblove_node.node");
  if (existsSync(localBuildPath)) {
    return require(localBuildPath);
  }

  // 3. Prebuilt platform package from npm (optionalDependency of @love-js/love).
  const platformTag = `${process.platform}-${process.arch}`;
  const platformPackage = `@love-js/native-${platformTag}`;
  let platformLoadError: unknown;
  try {
    return require(platformPackage);
  } catch (err) {
    platformLoadError = err;
  }

  // 4. Nothing found: give an actionable error.
  const supportedList = SUPPORTED_PLATFORMS.join(", ");
  const cause =
    platformLoadError instanceof Error ? `\nError loading ${platformPackage}: ${platformLoadError.message}` : "";
  throw new Error(
    `Unable to load the love-js native addon for '${platformTag}'.\n` +
      `Checked LOVE_JS_ADDON_PATH, local build at ${localBuildPath}, and prebuilt package ${platformPackage}.\n` +
      `Supported 64-bit platforms: ${supportedList}.\n` +
      `Install a supported build with 'npm install @love-js/love', or build from source with 'npm run build'.${cause}`
  );
}

const native: any = loadNativeAddon();

const openedModules = new Set<string>(["data"]);

export function openModule(name: string): any {
  if (name === "d3" || name === "3d") {
    if (openedModules.has("d3") && native.d3) {
      return native.d3;
    }
    const mod = createD3Module(native);
    native.d3 = mod;
    native["3d"] = mod;
    openedModules.add("d3");
    return mod;
  }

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
