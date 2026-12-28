/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { registerHooks } from "node:module";
import { posix, resolve as pathResolve } from "node:path";
import { pathToFileURL } from "node:url";

const SCHEME = "lovefs:///";
const EXTENSIONS = ["", ".ts", ".mts", ".js", ".mjs", ".cjs", ".json", "/index.ts", "/index.js"];
const SELF_EXT = import.meta.url.endsWith(".ts") ? ".ts" : ".js";
const LOVE_ENTRY_URL = new URL(`./index${SELF_EXT}`, import.meta.url).href;
const LOVE_ENET_URL = new URL(`./enet${SELF_EXT}`, import.meta.url).href;
const LOVE_SOCKET_URL = new URL(`./compat/socket${SELF_EXT}`, import.meta.url).href;
const LOVE_UTF8_URL = new URL(`./compat/utf8${SELF_EXT}`, import.meta.url).href;
const LOVE_D3_URL = new URL(`./d3_entry${SELF_EXT}`, import.meta.url).href;

let hooksInstalled = false;

function normalizePhysfsPath(raw: string): string {
  return posix.normalize(raw).replace(/^\/+/, "");
}

function resolveInPhysfs(fs: any, candidate: string): string | null {
  const base = normalizePhysfsPath(candidate);
  for (const ext of EXTENSIONS) {
    const full = base + ext;
    const info = fs.getInfo(full);
    if (info && info.type === "file") {
      return full;
    }
  }
  return null;
}

function formatForPath(filepath: string): string {
  if (filepath.endsWith(".ts") || filepath.endsWith(".mts")) return "module-typescript";
  if (filepath.endsWith(".cjs")) return "commonjs";
  if (filepath.endsWith(".json")) return "json";
  return "module";
}

export function installPhysfsModuleHooks(love: any): void {
  if (hooksInstalled) return;
  hooksInstalled = true;

  registerHooks({
    resolve(specifier, context, nextResolve) {
      if (specifier.startsWith(SCHEME)) {
        const resolved = resolveInPhysfs(love.filesystem, specifier.slice(SCHEME.length));
        if (resolved) {
          return { url: `${SCHEME}${resolved}`, shortCircuit: true };
        }
      }

      const parentURL = context.parentURL ?? "";
      if (parentURL.startsWith(SCHEME)) {
        if (specifier === "love" || specifier === "@love-js/love") {
          return { url: LOVE_ENTRY_URL, shortCircuit: true };
        }
        if (specifier === "love/enet" || specifier === "enet" || specifier === "@love-js/love/enet") {
          return { url: LOVE_ENET_URL, shortCircuit: true };
        }
        if (specifier === "love/socket" || specifier === "socket" || specifier === "@love-js/love/socket") {
          return { url: LOVE_SOCKET_URL, shortCircuit: true };
        }
        if (specifier === "love/utf8" || specifier === "utf8" || specifier === "@love-js/love/utf8") {
          return { url: LOVE_UTF8_URL, shortCircuit: true };
        }
        if (specifier === "love/d3" || specifier === "d3" || specifier === "@love-js/love/d3") {
          return { url: LOVE_D3_URL, shortCircuit: true };
        }

        if (specifier.startsWith("./") || specifier.startsWith("../") || specifier.startsWith("/")) {
          const parentPath = parentURL.slice(SCHEME.length);
          const baseDir = specifier.startsWith("/") ? "" : posix.dirname(parentPath);
          const joined = baseDir === "." || baseDir === "" ? specifier : posix.join(baseDir, specifier);
          const resolved = resolveInPhysfs(love.filesystem, joined);
          if (resolved) {
            return { url: `${SCHEME}${resolved}`, shortCircuit: true };
          }
        }

        // Bare specifiers (npm packages / node:* builtins) need a real file:// parentURL for Node's packageResolve.
        const sourceDir = love.filesystem.getSource() || process.cwd();
        const fallbackParent = pathToFileURL(pathResolve(sourceDir, "_lovefs_virtual_.js")).href;
        return nextResolve(specifier, { ...context, parentURL: fallbackParent });
      }

      return nextResolve(specifier, context);
    },

    load(url, context, nextLoad) {
      if (url.startsWith(SCHEME)) {
        const filepath = url.slice(SCHEME.length);
        const [contents, errOrSize] = love.filesystem.read(filepath);
        if (contents === null) {
          throw new Error(`Failed to read '${filepath}' from love.filesystem: ${errOrSize}`);
        }
        return {
          format: formatForPath(filepath),
          source: contents,
          shortCircuit: true,
        };
      }
      return nextLoad(url, context);
    },
  });
}

export async function importFromPhysfs(love: any, moduleBaseName: string): Promise<any> {
  const resolved = resolveInPhysfs(love.filesystem, moduleBaseName);
  if (!resolved) return null;
  return import(`${SCHEME}${resolved}`);
}
