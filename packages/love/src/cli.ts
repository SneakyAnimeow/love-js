/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import {
  chmodSync,
  cpSync,
  existsSync,
  mkdirSync,
  readdirSync,
  rmSync,
  statSync,
  writeFileSync,
} from "node:fs";
import { createRequire } from "node:module";
import { basename, dirname, resolve } from "node:path";
import {
  buildNativeApp,
  createZipFromDirectory,
  type BuildCliOptions,
} from "./packager/index.ts";

const require = createRequire(import.meta.url);

function buildOptionsHelp(): string {
  return `Build options:
  -t, --target <targets>      Target platforms (repeatable or comma-separated):
                              darwin-arm64, darwin-x64, win32-x64, win32-arm64,
                              linux-x64, linux-arm64, host, all  [default: host]
  --name <name>               Application display name
  --executable <name>         Executable file name
  --identifier <bundleId>     macOS bundle identifier / application id
  --version <semver>          Application version
  --author <author>           Author metadata
  --copyright <text>          Copyright metadata
  --icon <path>               Source icon (.png, .jpg, .icns, .ico)
  --console                   Keep a console window (Windows)
  --no-console                Hide the console window (Windows default)
  --codesign-identity <id>    macOS codesign identity (default: ad-hoc "-")
  --appimage                  Build an AppImage on Linux hosts (requires appimagetool)
  --node-version <version>    Node.js runtime version to embed/download [default: current]
  -o, --out <dir>             Output directory [default: dist/<executable>]
  --lite                      Build the lightweight bundle (archive + addon + run.mjs)
  -h, --help                  Show this build help`;
}

function printHelp(love: any): void {
  const [, , , codename] = love.getVersion();
  console.log(`love-js — LÖVE ${love._version} (${codename}) on Node.js ${process.version}

Usage:
  love-js [path/to/game | game.love] [-- fused/game args...]
  love-js pack <gameDir> [output.love]        Package a JS/TS game folder into a .love zip archive
  love-js build [gameDir] [outDir] [options]  Build a self-contained native app (Node.js SEA)
  love-js build <gameDir> [outDir] --lite     Build a lightweight JS bundle (archive + addon + launcher)
  love-js --version                           Show version information
  love-js --help                              Show this help message

${buildOptionsHelp()}
`);
}

function printBuildHelp(love: any): void {
  const [, , , codename] = love.getVersion();
  console.log(`love-js build — self-contained native packaging (LÖVE ${love._version}, ${codename})

Usage:
  love-js build [gameDir] [outDir] [options]

If gameDir is omitted, it is resolved from love-js.config.json, package.json
"lovejs" config, src/, or the current directory.

${buildOptionsHelp()}
`);
}

function parseBooleanFlag(
  flag: string,
  inline: string | undefined,
  defaultValue: boolean
): boolean {
  if (inline === undefined) return defaultValue;
  const normalized = inline.trim().toLowerCase();
  if (["1", "true", "yes", "on"].includes(normalized)) return true;
  if (["0", "false", "no", "off"].includes(normalized)) return false;
  throw new Error(`Invalid boolean value for ${flag}: ${inline}`);
}

interface ParsedBuildArgs {
  options: BuildCliOptions;
  help: boolean;
}

function parseBuildArgs(args: string[]): ParsedBuildArgs {
  const options: BuildCliOptions = {};
  const targets: string[] = [];
  let hasTargets = false;
  let gameDir: string | undefined;
  let positionalOutDir: string | undefined;
  let help = false;

  const setPositional = (value: string): void => {
    if (gameDir === undefined) {
      gameDir = value;
    } else if (positionalOutDir === undefined) {
      positionalOutDir = value;
    } else {
      throw new Error(`Unexpected positional argument: ${value}`);
    }
  };

  for (let i = 0; i < args.length; i++) {
    const token = args[i];

    if (token === "--") {
      for (let j = i + 1; j < args.length; j++) {
        setPositional(args[j]);
      }
      break;
    }

    if (!token.startsWith("-") || token === "-") {
      setPositional(token);
      continue;
    }

    let flag = token;
    let inline: string | undefined;
    const eq = token.indexOf("=");
    if (eq > 0) {
      flag = token.slice(0, eq);
      inline = token.slice(eq + 1);
    }

    const takeValue = (): string => {
      if (inline !== undefined) return inline;
      i++;
      if (i >= args.length) {
        throw new Error(`Missing value for ${flag}`);
      }
      return args[i];
    };

    switch (flag) {
      case "--help":
      case "-h":
        help = true;
        break;
      case "--target":
      case "-t": {
        const raw = takeValue();
        for (const part of raw.split(",")) {
          const trimmed = part.trim();
          if (trimmed) targets.push(trimmed);
        }
        hasTargets = true;
        break;
      }
      case "--name":
        options.name = takeValue();
        break;
      case "--executable":
        options.executable = takeValue();
        break;
      case "--identifier":
        options.identifier = takeValue();
        break;
      case "--version":
        options.version = takeValue();
        break;
      case "--author":
        options.author = takeValue();
        break;
      case "--copyright":
        options.copyright = takeValue();
        break;
      case "--icon":
        options.icon = takeValue();
        break;
      case "--console":
        options.console = parseBooleanFlag(flag, inline, true);
        break;
      case "--no-console":
        options.console =
          inline === undefined ? false : !parseBooleanFlag(flag, inline, true);
        break;
      case "--codesign-identity":
        options.codesignIdentity = takeValue();
        break;
      case "--appimage":
        options.appImage = parseBooleanFlag(flag, inline, true);
        break;
      case "--node-version":
        options.nodeVersion = takeValue();
        break;
      case "--out":
      case "-o":
        options.outDir = takeValue();
        break;
      case "--lite":
        options.lite = parseBooleanFlag(flag, inline, true);
        break;
      default:
        throw new Error(`Unknown build option: ${flag}`);
    }
  }

  if (gameDir !== undefined) {
    options.gameDir = gameDir;
  }
  if (positionalOutDir !== undefined && options.outDir === undefined) {
    options.outDir = positionalOutDir;
  }
  if (hasTargets) {
    options.targets = targets;
  }

  return { options, help };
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

  createZipFromDirectory(srcDir, dest);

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

function buildLiteBundle(
  lovePackageDir: string,
  workspaceRoot: string,
  gameDir: string,
  outDirArg?: string
): string {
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
  const topLevelCommand = args[0];

  // Subcommands own their flag parsing, so 'love-js build --version 1.2.3'
  // sets the app version instead of printing love-js's version.
  if (topLevelCommand !== "build" && topLevelCommand !== "pack") {
    if (args.includes("--help") || args.includes("-h")) {
      printHelp(love);
      process.exit(0);
    }

    if (args.includes("--version") || args.includes("-v")) {
      const [, , , codename] = love.getVersion();
      console.log(`love-js ${love._version} (${codename}) [Node.js ${process.version}]`);
      process.exit(0);
    }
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
    let parsed: ParsedBuildArgs;
    try {
      parsed = parseBuildArgs(args.slice(1));
    } catch (error) {
      console.error(`Error: ${(error as Error).message}`);
      console.error("Usage: love-js build [gameDir] [outDir] [options]");
      console.error("Run 'love-js build --help' for all options.");
      process.exit(1);
    }

    if (parsed.help) {
      printBuildHelp(love);
      process.exit(0);
    }

    const buildOptions = parsed.options;
    if (buildOptions.lite) {
      let gameDir = buildOptions.gameDir;
      if (!gameDir) {
        const srcCandidate = resolve(process.cwd(), "src");
        const hasSrcEntry =
          existsSync(resolve(srcCandidate, "main.ts")) ||
          existsSync(resolve(srcCandidate, "main.js"));
        gameDir = hasSrcEntry ? srcCandidate : ".";
      }
      buildLiteBundle(lovePackageDir, workspaceRoot, gameDir, buildOptions.outDir);
    } else {
      // Ensure filesystem/FileData types are registered before icon encoding.
      love.openModule("filesystem");
      await buildNativeApp(love, workspaceRoot, lovePackageDir, buildOptions);
    }
    process.exit(0);
  }

  const exitCode = await love.bootAndRun(args);
  process.exit(exitCode);
}
