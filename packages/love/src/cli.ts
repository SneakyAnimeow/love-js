/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { execFileSync } from "node:child_process";
import { existsSync, mkdirSync, cpSync, readdirSync, writeFileSync, chmodSync, statSync, rmSync } from "node:fs";
import { createRequire } from "node:module";
import { basename, dirname, resolve } from "node:path";

const require = createRequire(import.meta.url);

function printHelp(love: any): void {
  const [, , , codename] = love.getVersion();
  console.log(`love-js — LÖVE ${love._version} (${codename}) on Node.js ${process.version}

Usage:
  love-js [path/to/game | game.love] [-- fused/game args...]
  love-js pack <gameDir> [output.love]      Package a JS/TS game folder into a .love zip archive
  love-js build <gameDir> [outDir]          Create a distributable love-js bundle (archive + native addon + launcher)
  love-js --version                         Show version information
  love-js --help                            Show this help message
`);
}

function packLoveArchive(gameDir: string, outPath?: string): string {
  const srcDir = resolve(gameDir);
  if (!existsSync(srcDir) || !statSync(srcDir).isDirectory()) {
    throw new Error(`Game directory not found: ${srcDir}`);
  }
  const hasEntry =
    existsSync(resolve(srcDir, "main.ts")) ||
    existsSync(resolve(srcDir, "main.js"));
  if (!hasEntry) {
    throw new Error(`Game directory must contain main.ts or main.js: ${srcDir}`);
  }

  const dest = resolve(outPath ?? `${basename(srcDir)}.love`);
  mkdirSync(dirname(dest), { recursive: true });
  if (existsSync(dest)) {
    rmSync(dest);
  }

  execFileSync(
    "zip",
    [
      "-r",
      "-q",
      dest,
      ".",
      "-x",
      "node_modules/*",
      ".git/*",
      "*.DS_Store",
      "*.love",
    ],
    { cwd: srcDir }
  );

  return dest;
}

function resolveAddonSource(workspaceRoot: string): string {
  const candidates: string[] = [resolve(workspaceRoot, "build/liblove_node.node")];
  if (process.env.LOVE_JS_ADDON_PATH) {
    candidates.push(resolve(process.env.LOVE_JS_ADDON_PATH));
  }
  try {
    const platformPkg = `@love-js/native-${process.platform}-${process.arch}`;
    candidates.push(resolve(dirname(require.resolve(platformPkg)), "liblove_node.node"));
  } catch {
    // Platform package not installed; keep the local-build candidates.
  }
  for (const candidate of candidates) {
    if (existsSync(candidate)) {
      return candidate;
    }
  }
  throw new Error(
    `Native addon not built at ${candidates[0]}. Run 'npm run build' first.`
  );
}

function buildBundle(lovePackageDir: string, workspaceRoot: string, gameDir: string, outDirArg?: string): string {
  const srcDir = resolve(gameDir);
  const gameName = basename(srcDir);
  const outDir = resolve(outDirArg ?? resolve(process.cwd(), "dist", gameName));

  mkdirSync(outDir, { recursive: true });
  const loveArchive = packLoveArchive(srcDir, resolve(outDir, `${gameName}.love`));

  const addonSrc = resolveAddonSource(workspaceRoot);
  const addonSrcDir = dirname(addonSrc);
  mkdirSync(resolve(outDir, "build"), { recursive: true });
  cpSync(addonSrc, resolve(outDir, "build/liblove_node.node"));
  if (existsSync(resolve(addonSrcDir, "libs"))) {
    cpSync(resolve(addonSrcDir, "libs"), resolve(outDir, "build/libs"), {
      recursive: true,
    });
  }
  for (const entry of readdirSync(addonSrcDir)) {
    if (entry.toLowerCase().endsWith(".dll")) {
      cpSync(resolve(addonSrcDir, entry), resolve(outDir, "build", entry));
    }
  }

  // Copy minimal JS/TS runtime package (prefer compiled dist/ when installed from npm)
  const useDist = existsSync(resolve(lovePackageDir, "dist/index.js"));
  const runtimeDir = useDist ? "dist" : "src";
  const runtimeExt = useDist ? "js" : "ts";
  mkdirSync(resolve(outDir, "packages/love"), { recursive: true });
  cpSync(resolve(lovePackageDir, runtimeDir), resolve(outDir, "packages/love", runtimeDir), {
    recursive: true,
  });
  cpSync(resolve(lovePackageDir, "package.json"), resolve(outDir, "packages/love/package.json"));

  const launcherPath = resolve(outDir, "run.mjs");
  writeFileSync(
    launcherPath,
    `#!/usr/bin/env node
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import love from "./packages/love/${runtimeDir}/index.${runtimeExt}";

const __dirname = dirname(fileURLToPath(import.meta.url));
const archive = resolve(__dirname, ${JSON.stringify(`${gameName}.love`)});
const exitCode = await love.bootAndRun([archive, ...process.argv.slice(2)]);
process.exit(exitCode);
`,
    "utf8"
  );
  chmodSync(launcherPath, 0o755);

  console.log(`Built love-js bundle in ${outDir}`);
  console.log(`  Archive:  ${loveArchive}`);
  console.log(`  Launcher: node ${launcherPath}`);
  return outDir;
}

export async function runCli(love: any, workspaceRoot: string, lovePackageDir: string): Promise<void> {
  const args = process.argv.slice(2);

  if (args.includes("--help") || args.includes("-h")) {
    printHelp(love);
    process.exit(0);
  }

  if (args.includes("--version") || args.includes("-v")) {
    const [, , , codename] = love.getVersion();
    console.log(`love-js ${love._version} (${codename}) [Node.js ${process.version}]`);
    process.exit(0);
  }

  if (args[0] === "pack") {
    if (!args[1]) {
      console.error("Usage: love-js pack <gameDir> [output.love]");
      process.exit(1);
    }
    const archive = packLoveArchive(args[1], args[2]);
    console.log(`Packed ${archive}`);
    process.exit(0);
  }

  if (args[0] === "build") {
    if (!args[1]) {
      console.error("Usage: love-js build <gameDir> [outDir]");
      process.exit(1);
    }
    buildBundle(lovePackageDir, workspaceRoot, args[1], args[2]);
    process.exit(0);
  }

  const exitCode = await love.bootAndRun(args);
  process.exit(exitCode);
}
