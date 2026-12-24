#!/usr/bin/env node
// Copyright (c) 2026 SneakyAnimeow — MIT License (see LICENSE-MIT)
import { execFileSync } from "node:child_process";
import { existsSync, mkdirSync, cpSync, writeFileSync, chmodSync, statSync, rmSync } from "node:fs";
import { basename, dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import love from "love";

const __dirname = dirname(fileURLToPath(import.meta.url));
const WORKSPACE_ROOT = resolve(__dirname, "../../..");

function printHelp(): void {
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

function buildBundle(gameDir: string, outDirArg?: string): string {
  const srcDir = resolve(gameDir);
  const gameName = basename(srcDir);
  const outDir = resolve(outDirArg ?? resolve(process.cwd(), "dist", gameName));

  mkdirSync(outDir, { recursive: true });
  const loveArchive = packLoveArchive(srcDir, resolve(outDir, `${gameName}.love`));

  const addonSrc = resolve(WORKSPACE_ROOT, "build/liblove_node.node");
  if (!existsSync(addonSrc)) {
    throw new Error(`Native addon not built at ${addonSrc}. Run 'npm run build' first.`);
  }
  mkdirSync(resolve(outDir, "build"), { recursive: true });
  cpSync(addonSrc, resolve(outDir, "build/liblove_node.node"));

  // Copy minimal JS/TS runtime package
  mkdirSync(resolve(outDir, "packages/love"), { recursive: true });
  cpSync(resolve(WORKSPACE_ROOT, "packages/love/src"), resolve(outDir, "packages/love/src"), {
    recursive: true,
  });
  cpSync(resolve(WORKSPACE_ROOT, "packages/love/package.json"), resolve(outDir, "packages/love/package.json"));

  const launcherPath = resolve(outDir, "run.mjs");
  writeFileSync(
    launcherPath,
    `#!/usr/bin/env node
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import love from "./packages/love/src/index.ts";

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

const args = process.argv.slice(2);

if (args.includes("--help") || args.includes("-h")) {
  printHelp();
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
  buildBundle(args[1], args[2]);
  process.exit(0);
}

const exitCode = await love.bootAndRun(args);
process.exit(exitCode);
