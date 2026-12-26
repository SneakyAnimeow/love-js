/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { execFileSync } from "node:child_process";
import {
  copyFileSync,
  cpSync,
  existsSync,
  mkdirSync,
  readdirSync,
  readFileSync,
  statSync,
  writeFileSync,
} from "node:fs";
import { createRequire } from "node:module";
import { dirname, resolve } from "node:path";

const require = createRequire(import.meta.url);

export const NODE_SEA_FUSE = "NODE_SEA_FUSE_fce680ab2cc467b6e072b8b5df1996b2";

export function generateSeaBlob(workDir: string): Buffer {
  mkdirSync(workDir, { recursive: true });

  const bootstrapPath = resolve(workDir, "sea-bootstrap.cjs");
  const blobPath = resolve(workDir, "sea-prep.blob");
  const seaConfigPath = resolve(workDir, "sea-config.json");

  const bootstrapSource = `"use strict";
const fs = require("node:fs");
const path = require("node:path");
const { pathToFileURL } = require("node:url");

function findAppDir() {
  const exeDir = path.dirname(process.execPath);
  const candidates = [
    path.resolve(exeDir, "../Resources/app"),
    path.resolve(exeDir, "resources"),
    path.resolve(exeDir, "../lib/love-js"),
  ];
  for (const candidate of candidates) {
    try {
      if (fs.existsSync(path.join(candidate, "game.love"))) {
        return candidate;
      }
    } catch {
      // Ignore unreadable candidates and keep searching.
    }
  }
  return candidates[0];
}

(async () => {
  try {
    const appDir = findAppDir();
    process.env.LOVE_JS_ADDON_PATH = path.join(appDir, "native", "liblove_node.node");

    const distEntry = path.join(appDir, "love", "dist", "index.js");
    const loveEntry = fs.existsSync(distEntry)
      ? distEntry
      : path.join(appDir, "love", "src", "index.ts");

    const mod = await import(pathToFileURL(loveEntry).href);
    const love = mod.default ?? mod;
    const exitCode = await love.bootAndRun([
      "--fused",
      path.join(appDir, "game.love"),
      ...process.argv.slice(2),
    ]);
    process.exit(exitCode);
  } catch (err) {
    console.error(err && err.stack ? err.stack : err);
    process.exit(1);
  }
})();
`;

  writeFileSync(bootstrapPath, bootstrapSource, "utf8");

  writeFileSync(
    seaConfigPath,
    JSON.stringify(
      {
        main: bootstrapPath,
        output: blobPath,
        disableExperimentalSEAWarning: true,
        useCodeCache: false,
      },
      null,
      2
    ),
    "utf8"
  );

  execFileSync(process.execPath, ["--experimental-sea-config", seaConfigPath], {
    stdio: "pipe",
  });

  return readFileSync(blobPath);
}

export async function injectSeaIntoBinary(
  binaryPath: string,
  seaBlob: Buffer,
  targetOs: "darwin" | "win32" | "linux"
): Promise<void> {
  if (targetOs === "darwin" && process.platform === "darwin") {
    try {
      execFileSync("codesign", ["--remove-signature", binaryPath], { stdio: "pipe" });
    } catch {
      // Binary was unsigned; nothing to remove.
    }
  }

  const { inject } = require("postject");
  await inject(binaryPath, "NODE_SEA_BLOB", seaBlob, {
    sentinelFuse: NODE_SEA_FUSE,
    machoSegmentName: "NODE_SEA",
    overwrite: true,
  });
}

export function stageLoveRuntime(lovePackageDir: string, destLoveDir: string): void {
  mkdirSync(destLoveDir, { recursive: true });

  const distDir = resolve(lovePackageDir, "dist");
  const srcDir = resolve(lovePackageDir, "src");

  if (existsSync(resolve(distDir, "index.js"))) {
    cpSync(distDir, resolve(destLoveDir, "dist"), { recursive: true });
  } else {
    cpSync(srcDir, resolve(destLoveDir, "src"), { recursive: true });
  }

  const packageJsonPath = resolve(lovePackageDir, "package.json");
  if (existsSync(packageJsonPath)) {
    copyFileSync(packageJsonPath, resolve(destLoveDir, "package.json"));
  }
}

export function copyNativeAssets(nativeDir: string, destNativeDir: string): void {
  mkdirSync(destNativeDir, { recursive: true });

  const addonPath = resolve(nativeDir, "liblove_node.node");
  if (existsSync(addonPath)) {
    copyFileSync(addonPath, resolve(destNativeDir, "liblove_node.node"));
  }

  const libsDir = resolve(nativeDir, "libs");
  if (existsSync(libsDir) && statSync(libsDir).isDirectory()) {
    cpSync(libsDir, resolve(destNativeDir, "libs"), { recursive: true });
  }

  if (!existsSync(nativeDir)) {
    return;
  }

  for (const entry of readdirSync(nativeDir)) {
    const fullPath = resolve(nativeDir, entry);
    let isFile = false;
    try {
      isFile = statSync(fullPath).isFile();
    } catch {
      isFile = false;
    }
    if (!isFile || entry === "liblove_node.node") {
      continue;
    }

    const lower = entry.toLowerCase();
    const isSharedLib =
      lower.endsWith(".dll") ||
      lower.endsWith(".dylib") ||
      lower.endsWith(".so") ||
      lower.includes(".so.");

    if (isSharedLib) {
      copyFileSync(fullPath, resolve(destNativeDir, entry));
    }
  }
}

export function resolveNativeSourceDir(assets: { nodeBinaryPath: string; nativeDir?: string }): string {
  const candidate = (assets as { nativeDir?: string }).nativeDir;
  if (typeof candidate === "string" && candidate.length > 0 && existsSync(candidate)) {
    return candidate;
  }
  return dirname(resolve(assets.nodeBinaryPath));
}
