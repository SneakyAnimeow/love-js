#!/usr/bin/env node
/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import {
  cpSync,
  existsSync,
  mkdirSync,
  readFileSync,
  readdirSync,
  rmSync,
  statSync,
  writeFileSync,
} from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const REPO_ROOT = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const DEFAULT_SCOPE = "@love-js";
const VALID_OS = new Set(["linux", "darwin", "win32"]);
const VALID_CPU = new Set(["x64", "arm64"]);
const SEMVER_RE = /^\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?$/;

function usage() {
  console.log(`Usage:
  node scripts/package-npm-native.mjs --os <linux|darwin|win32> --cpu <x64|arm64> \\
    --version <semver> --stage <staged_dir> --out <out_pkg_dir> [--scope <@love-js>]

  node scripts/package-npm-native.mjs --prepare-main [--version <semver>] [--scope <@love-js>]

Options:
  --os <os>           Target operating system (linux, darwin, win32)
  --cpu <cpu>         Target CPU architecture (x64, arm64)
  --version <semver>  Package version (e.g. 11.5.0-js)
  --stage <dir>       Staged build directory containing build/liblove_node.node
  --out <dir>         Output package directory (recreated)
  --scope <scope>     npm scope (default: @love-js)
  --prepare-main      Copy LICENSE-MIT, license.txt and readme.md into packages/love,
                      optionally rewriting its name/version for the given scope/version
  --help, -h          Show this help
`);
}

function parseArgs(argv) {
  const opts = { prepareMain: false, help: false };
  for (let i = 0; i < argv.length; i++) {
    const raw = argv[i];
    if (!raw.startsWith("--")) {
      throw new Error(`Unexpected argument: ${raw}`);
    }
    let key = raw.slice(2);
    let inlineValue;
    const eq = key.indexOf("=");
    if (eq !== -1) {
      inlineValue = key.slice(eq + 1);
      key = key.slice(0, eq);
    }
    const takeValue = () => {
      if (inlineValue !== undefined) return inlineValue;
      const next = argv[++i];
      if (next === undefined || next.startsWith("--")) {
        throw new Error(`Missing value for --${key}`);
      }
      return next;
    };
    switch (key) {
      case "os":
        opts.os = takeValue();
        break;
      case "cpu":
        opts.cpu = takeValue();
        break;
      case "version":
        opts.version = takeValue();
        break;
      case "stage":
        opts.stage = takeValue();
        break;
      case "out":
        opts.out = takeValue();
        break;
      case "scope":
        opts.scope = takeValue();
        break;
      case "prepare-main":
        opts.prepareMain = true;
        break;
      case "help":
        opts.help = true;
        break;
      default:
        throw new Error(`Unknown option: --${key}`);
    }
  }
  return opts;
}

function normalizeScope(scope) {
  if (!scope) return DEFAULT_SCOPE;
  let value = scope.trim();
  if (!value.startsWith("@")) value = `@${value}`;
  value = value.replace(/\/+$/, "");
  if (!/^@[A-Za-z0-9][A-Za-z0-9._-]*$/.test(value)) {
    throw new Error(`Invalid npm scope: ${scope}`);
  }
  return value;
}

function validateVersion(version) {
  if (!version) {
    throw new Error("Missing required --version <semver>");
  }
  if (!SEMVER_RE.test(version)) {
    throw new Error(`Invalid semver version: ${version}`);
  }
}

function prepareMain(opts) {
  const lovePkgDir = resolve(REPO_ROOT, "packages/love");
  const pkgJsonPath = resolve(lovePkgDir, "package.json");
  if (!existsSync(pkgJsonPath)) {
    throw new Error(`Missing main package manifest: ${pkgJsonPath}`);
  }

  for (const name of ["LICENSE-MIT", "license.txt", "readme.md"]) {
    const src = resolve(REPO_ROOT, name);
    if (!existsSync(src)) {
      throw new Error(`Missing repository file: ${src}`);
    }
    cpSync(src, resolve(lovePkgDir, name), { force: true });
  }

  validateVersion(opts.version);
  const scope = normalizeScope(opts.scope);
  const pkg = JSON.parse(readFileSync(pkgJsonPath, "utf8"));
  if (scope !== DEFAULT_SCOPE) {
    pkg.name = `${scope}/love`;
    if (pkg.optionalDependencies && typeof pkg.optionalDependencies === "object") {
      const rewritten = {};
      for (const [dep, depVersion] of Object.entries(pkg.optionalDependencies)) {
        const newName = dep.startsWith(`${DEFAULT_SCOPE}/`)
          ? `${scope}/${dep.slice(DEFAULT_SCOPE.length + 1)}`
          : dep;
        rewritten[newName] = opts.version ?? depVersion;
      }
      pkg.optionalDependencies = rewritten;
    }
  }
  if (opts.version) {
    pkg.version = opts.version;
    if (pkg.optionalDependencies && typeof pkg.optionalDependencies === "object") {
      for (const dep of Object.keys(pkg.optionalDependencies)) {
        pkg.optionalDependencies[dep] = opts.version;
      }
    }
  }
  writeFileSync(pkgJsonPath, `${JSON.stringify(pkg, null, 2)}\n`, "utf8");
  console.log(`Prepared ${pkg.name} staging files in ${lovePkgDir}`);
}

function packageNative(opts) {
  const { os, cpu, version, stage, out } = opts;
  if (!os || !cpu || !version || !stage || !out) {
    usage();
    throw new Error("--os, --cpu, --version, --stage and --out are required");
  }
  if (!VALID_OS.has(os)) {
    throw new Error(`Invalid --os '${os}' (expected linux, darwin or win32)`);
  }
  if (!VALID_CPU.has(cpu)) {
    throw new Error(`Invalid --cpu '${cpu}' (expected x64 or arm64)`);
  }
  validateVersion(version);
  const scope = normalizeScope(opts.scope);

  const stageDir = resolve(stage);
  const stageBuild = resolve(stageDir, "build");
  const stageAddon = resolve(stageBuild, "liblove_node.node");
  if (!existsSync(stageAddon) || !statSync(stageAddon).isFile()) {
    throw new Error(`Missing staged native addon: ${stageAddon}`);
  }

  const outDir = resolve(out);
  if (outDir === REPO_ROOT || outDir === resolve(REPO_ROOT, "packages")) {
    throw new Error(`Refusing to use protected directory as --out: ${outDir}`);
  }
  if (outDir === stageDir) {
    throw new Error(`--out must differ from --stage (${outDir})`);
  }
  if (existsSync(outDir)) {
    rmSync(outDir, { recursive: true, force: true });
  }
  mkdirSync(outDir, { recursive: true });

  const pkgName = `${scope}/native-${os}-${cpu}`;
  const libsSrc = resolve(stageBuild, "libs");
  const dlls = readdirSync(stageBuild).filter((name) => name.toLowerCase().endsWith(".dll"));

  cpSync(stageAddon, resolve(outDir, "liblove_node.node"));
  if (existsSync(libsSrc) && statSync(libsSrc).isDirectory()) {
    cpSync(libsSrc, resolve(outDir, "libs"), { recursive: true, dereference: true });
  }
  for (const dll of dlls) {
    cpSync(resolve(stageBuild, dll), resolve(outDir, dll));
  }

  writeFileSync(
    resolve(outDir, "index.cjs"),
    'module.exports = require("./liblove_node.node");\n',
    "utf8"
  );

  for (const name of ["LICENSE-MIT", "license.txt"]) {
    const src = resolve(REPO_ROOT, name);
    if (!existsSync(src)) {
      throw new Error(`Missing repository file: ${src}`);
    }
    cpSync(src, resolve(outDir, name));
  }

  const manifest = {
    name: pkgName,
    version,
    description: `Prebuilt love-js native addon for ${os}-${cpu}`,
    license: "MIT AND Zlib",
    os: [os],
    cpu: [cpu],
    main: "./index.cjs",
    files: ["index.cjs", "liblove_node.node", "libs", "*.dll", "LICENSE-MIT", "license.txt"],
    repository: {
      type: "git",
      url: "https://github.com/SneakyAnimeow/love-js.git",
    },
    homepage: "https://github.com/SneakyAnimeow/love-js#readme",
    bugs: {
      url: "https://github.com/SneakyAnimeow/love-js/issues",
    },
  };
  writeFileSync(resolve(outDir, "package.json"), `${JSON.stringify(manifest, null, 2)}\n`, "utf8");

  const extras = [];
  if (existsSync(resolve(outDir, "libs"))) extras.push("libs/");
  if (dlls.length > 0) extras.push(`${dlls.length} DLL(s)`);
  console.log(
    `Packaged ${pkgName}@${version} -> ${outDir}${extras.length ? ` (${extras.join(", ")})` : ""}`
  );
}

async function main() {
  const opts = parseArgs(process.argv.slice(2));
  if (opts.help) {
    usage();
    return;
  }
  if (opts.prepareMain) {
    prepareMain(opts);
  }
  const hasPackageArgs = Boolean(opts.os || opts.cpu || opts.stage || opts.out);
  if (hasPackageArgs) {
    packageNative(opts);
  } else if (!opts.prepareMain) {
    usage();
    throw new Error("Nothing to do: pass packaging options or --prepare-main");
  }
}

main().catch((err) => {
  console.error(`Error: ${err instanceof Error ? err.message : String(err)}`);
  process.exit(1);
});
