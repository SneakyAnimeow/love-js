/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { execFileSync } from "node:child_process";
import {
  chmodSync,
  copyFileSync,
  existsSync,
  mkdirSync,
  mkdtempSync,
  readFileSync,
  readdirSync,
  renameSync,
  rmSync,
  statSync,
  writeFileSync,
} from "node:fs";
import { createRequire } from "node:module";
import { homedir } from "node:os";
import { dirname, isAbsolute, join, relative, resolve, sep } from "node:path";
import { inflateRawSync } from "node:zlib";
import { getHostTarget } from "./config.ts";
import type {
  LoveJsBuildConfig,
  ResolvedTargetAssets,
  TargetPlatform,
} from "./types.ts";

const requireFromHere = createRequire(import.meta.url);

export function getCacheRoot(): string {
  const override = process.env.LOVE_JS_CACHE_DIR?.trim();
  if (override) return resolve(override);

  const xdg = process.env.XDG_CACHE_HOME?.trim();
  if (xdg) return resolve(xdg, "love-js");

  if (process.platform === "darwin") {
    return resolve(homedir(), "Library", "Caches", "love-js");
  }
  if (process.platform === "win32") {
    const localAppData =
      process.env.LOCALAPPDATA?.trim() || join(homedir(), "AppData", "Local");
    return resolve(localAppData, "love-js");
  }
  return resolve(homedir(), ".cache", "love-js");
}

function parseTarget(target: TargetPlatform): {
  os: "darwin" | "win32" | "linux";
  arch: "arm64" | "x64";
} {
  const dash = target.indexOf("-");
  const os = target.slice(0, dash);
  const arch = target.slice(dash + 1);
  if (
    (os !== "darwin" && os !== "win32" && os !== "linux") ||
    (arch !== "arm64" && arch !== "x64")
  ) {
    throw new Error(`Unsupported target platform: ${target}`);
  }
  return { os, arch };
}

function findFileByName(dir: string, fileName: string): string | null {
  let entries;
  try {
    entries = readdirSync(dir, { withFileTypes: true });
  } catch {
    return null;
  }
  for (const entry of entries) {
    const full = join(dir, entry.name);
    if (entry.isFile() && entry.name === fileName) {
      return full;
    }
    if (entry.isDirectory()) {
      const found = findFileByName(full, fileName);
      if (found) return found;
    }
  }
  return null;
}

function extractTarGz(
  archivePath: string,
  destDir: string,
  members?: string[]
): void {
  mkdirSync(destDir, { recursive: true });
  const args = ["-xzf", archivePath, "-C", destDir];
  if (members && members.length > 0) {
    args.push(...members);
  }
  execFileSync("tar", args, { stdio: "pipe" });
}

function extractZip(zipPath: string, destDir: string): void {
  const buf = readFileSync(zipPath);
  if (buf.length < 22) {
    throw new Error(`Invalid ZIP archive: ${zipPath}`);
  }

  let eocd = -1;
  const minOffset = Math.max(0, buf.length - 65557);
  for (let i = buf.length - 22; i >= minOffset; i--) {
    if (buf.readUInt32LE(i) === 0x06054b50) {
      eocd = i;
      break;
    }
  }
  if (eocd < 0) {
    throw new Error(`Invalid ZIP archive (end record not found): ${zipPath}`);
  }

  const totalEntries = buf.readUInt16LE(eocd + 10);
  const cdSize = buf.readUInt32LE(eocd + 12);
  const cdOffset = buf.readUInt32LE(eocd + 16);
  if (cdOffset + cdSize > buf.length) {
    throw new Error(`Invalid ZIP central directory in ${zipPath}`);
  }

  const root = resolve(destDir);
  mkdirSync(root, { recursive: true });

  let pos = cdOffset;
  for (let i = 0; i < totalEntries; i++) {
    if (pos + 46 > buf.length || buf.readUInt32LE(pos) !== 0x02014b50) {
      throw new Error(`Invalid ZIP central directory header in ${zipPath}`);
    }

    const method = buf.readUInt16LE(pos + 10);
    const compSize = buf.readUInt32LE(pos + 20);
    const nameLen = buf.readUInt16LE(pos + 28);
    const extraLen = buf.readUInt16LE(pos + 30);
    const commentLen = buf.readUInt16LE(pos + 32);
    const localOffset = buf.readUInt32LE(pos + 42);
    const name = buf
      .subarray(pos + 46, pos + 46 + nameLen)
      .toString("utf8");
    pos += 46 + nameLen + extraLen + commentLen;

    if (name.endsWith("/")) continue;

    if (localOffset + 30 > buf.length || buf.readUInt32LE(localOffset) !== 0x04034b50) {
      throw new Error(`Invalid ZIP local header for '${name}' in ${zipPath}`);
    }

    const localNameLen = buf.readUInt16LE(localOffset + 26);
    const localExtraLen = buf.readUInt16LE(localOffset + 28);
    const dataStart = localOffset + 30 + localNameLen + localExtraLen;
    const compressed = buf.subarray(dataStart, dataStart + compSize);

    let data: Buffer;
    if (method === 0) {
      data = Buffer.from(compressed);
    } else if (method === 8) {
      data = inflateRawSync(compressed);
    } else {
      throw new Error(
        `Unsupported ZIP compression method ${method} for '${name}'`
      );
    }

    const normalized = name.replace(/\\/g, "/").replace(/^\/+/, "");
    if (!normalized || normalized.endsWith("/")) continue;
    if (/^[A-Za-z]:/.test(normalized)) {
      throw new Error(`Unsafe path in ZIP archive: ${name}`);
    }

    const target = resolve(root, normalized);
    const rel = relative(root, target);
    if (!rel || rel.startsWith("..") || isAbsolute(rel) || rel.split(sep).includes("..")) {
      throw new Error(`Unsafe path in ZIP archive: ${name}`);
    }

    mkdirSync(dirname(target), { recursive: true });
    writeFileSync(target, data);
  }
}

async function downloadToBuffer(url: string): Promise<Buffer> {
  const res = await fetch(url, {
    headers: { "user-agent": "love-js-packager" },
  });
  if (!res.ok) {
    throw new Error(
      `Failed to download ${url}: HTTP ${res.status} ${res.statusText}`
    );
  }
  return Buffer.from(await res.arrayBuffer());
}

function normalizeNodeVersion(version: string): string {
  const trimmed = version.trim();
  return trimmed.startsWith("v") ? trimmed : `v${trimmed}`;
}

async function resolveNodeBinary(
  target: TargetPlatform,
  os: "darwin" | "win32" | "linux",
  arch: "arm64" | "x64",
  config: LoveJsBuildConfig
): Promise<string> {
  const nodeVersion = normalizeNodeVersion(config.nodeVersion);
  const host = getHostTarget();

  if (target === host && nodeVersion === process.version) {
    return process.execPath;
  }

  const cacheRoot = getCacheRoot();
  const nodeFile = os === "win32" ? "node.exe" : "node";
  const cacheDir = join(cacheRoot, "node", nodeVersion, target);
  const cachedBinary = join(cacheDir, nodeFile);

  if (existsSync(cachedBinary)) {
    if (process.platform !== "win32") {
      try {
        chmodSync(cachedBinary, 0o755);
      } catch {
        // Ignore permission update failures on read-only caches.
      }
    }
    return cachedBinary;
  }

  const distTag = os === "win32" ? `win-${arch}` : `${os}-${arch}`;
  const extension = os === "win32" ? "zip" : "tar.gz";
  const archiveName = `node-${nodeVersion}-${distTag}.${extension}`;
  const url = `https://nodejs.org/dist/${nodeVersion}/${archiveName}`;
  const rootName = `node-${nodeVersion}-${distTag}`;

  const tmpRoot = join(cacheRoot, "tmp");
  mkdirSync(tmpRoot, { recursive: true });
  const workDir = mkdtempSync(join(tmpRoot, "node-"));

  try {
    const archivePath = join(workDir, archiveName);
    writeFileSync(archivePath, await downloadToBuffer(url));

    const extractDir = join(workDir, "extract");
    mkdirSync(extractDir, { recursive: true });

    if (os === "win32") {
      extractZip(archivePath, extractDir);
    } else {
      const member = `${rootName}/bin/node`;
      try {
        extractTarGz(archivePath, extractDir, [member]);
      } catch {
        extractTarGz(archivePath, extractDir);
      }
    }

    let sourceBinary =
      os === "win32"
        ? join(extractDir, rootName, "node.exe")
        : join(extractDir, rootName, "bin", "node");

    if (!existsSync(sourceBinary)) {
      const found = findFileByName(extractDir, nodeFile);
      if (!found) {
        throw new Error(
          `Could not find '${nodeFile}' in downloaded Node.js archive ${archiveName}`
        );
      }
      sourceBinary = found;
    }

    mkdirSync(cacheDir, { recursive: true });
    copyFileSync(sourceBinary, cachedBinary);
    if (process.platform !== "win32") {
      chmodSync(cachedBinary, 0o755);
    }
    return cachedBinary;
  } finally {
    rmSync(workDir, { recursive: true, force: true });
  }
}

function hasNativeAddon(dir: string): boolean {
  return existsSync(join(dir, "liblove_node.node"));
}

function tryResolvePackageDir(requireFn: any, packageName: string): string | null {
  try {
    const packageJsonPath = requireFn.resolve(`${packageName}/package.json`);
    return dirname(packageJsonPath);
  } catch {
    // Package may restrict package.json via exports; try the package entry.
  }
  try {
    const entryPath = requireFn.resolve(packageName);
    let dir = dirname(entryPath);
    for (let i = 0; i < 4; i++) {
      if (hasNativeAddon(dir)) return dir;
      const parent = dirname(dir);
      if (parent === dir) break;
      dir = parent;
    }
    return dirname(entryPath);
  } catch {
    return null;
  }
}

function findLocalNativeDir(
  target: TargetPlatform,
  config: LoveJsBuildConfig,
  workspaceRoot: string,
  lovePackageDir: string
): string | null {
  const envPath = process.env.LOVE_JS_ADDON_PATH?.trim();
  if (envPath) {
    const resolved = resolve(envPath);
    if (existsSync(resolved)) {
      try {
        const st = statSync(resolved);
        if (st.isDirectory()) return resolved;
        if (st.isFile()) return dirname(resolved);
      } catch {
        // Ignore unreadable LOVE_JS_ADDON_PATH and try the other candidates.
      }
    }
  }

  const builtAddon = resolve(workspaceRoot, "build", "liblove_node.node");
  if (existsSync(builtAddon)) {
    return dirname(builtAddon);
  }

  const packageName = `${config.npmScope.replace(/\/+$/, "")}/native-${target}`;
  const anchors: any[] = [];
  try {
    anchors.push(createRequire(resolve(workspaceRoot, "package.json")));
  } catch {
    // Ignore invalid workspace anchor.
  }
  try {
    anchors.push(createRequire(resolve(lovePackageDir, "package.json")));
  } catch {
    // Ignore invalid package anchor.
  }
  anchors.push(requireFromHere);

  for (const requireFn of anchors) {
    const dir = tryResolvePackageDir(requireFn, packageName);
    if (dir) return dir;
  }
  return null;
}

async function fetchNpmVersionMetadata(
  packagePath: string,
  version: string
): Promise<any | null> {
  const url = `https://registry.npmjs.org/${packagePath}/${encodeURIComponent(version)}`;
  const res = await fetch(url, {
    headers: {
      accept: "application/json",
      "user-agent": "love-js-packager",
    },
  });
  if (res.status === 404) {
    return null;
  }
  if (!res.ok) {
    throw new Error(
      `Failed to fetch npm registry metadata from ${url}: HTTP ${res.status} ${res.statusText}`
    );
  }
  return await res.json();
}

async function ensureCachedNative(
  target: TargetPlatform,
  config: LoveJsBuildConfig
): Promise<string> {
  const cacheRoot = getCacheRoot();
  const cacheDir = join(cacheRoot, "native", config.nativeVersion, target);
  const cacheMarker = join(cacheDir, "liblove_node.node");
  if (existsSync(cacheMarker)) {
    return cacheDir;
  }

  const scope = config.npmScope.replace(/\/+$/, "");
  const encodedScope = encodeURIComponent(scope);
  const packagePath = `${encodedScope}%2Fnative-${target}`;

  let metadata = await fetchNpmVersionMetadata(packagePath, config.nativeVersion);
  if (!metadata) {
    metadata = await fetchNpmVersionMetadata(packagePath, "latest");
  }
  if (!metadata || typeof metadata !== "object") {
    throw new Error(
      `Could not resolve npm package ${scope}/native-${target}@${config.nativeVersion}`
    );
  }

  const tarballUrl = metadata?.dist?.tarball;
  if (typeof tarballUrl !== "string" || tarballUrl.length === 0) {
    throw new Error(
      `No tarball URL in npm metadata for ${scope}/native-${target}`
    );
  }

  const tmpRoot = join(cacheRoot, "tmp");
  mkdirSync(tmpRoot, { recursive: true });
  const workDir = mkdtempSync(join(tmpRoot, "native-"));

  try {
    const archivePath = join(workDir, `${target}.tgz`);
    writeFileSync(archivePath, await downloadToBuffer(tarballUrl));

    const extractDir = join(workDir, "extract");
    extractTarGz(archivePath, extractDir);

    let sourceDir = join(extractDir, "package");
    if (!existsSync(sourceDir)) {
      sourceDir = extractDir;
    }
    if (!hasNativeAddon(sourceDir)) {
      const found = findFileByName(extractDir, "liblove_node.node");
      if (found) {
        sourceDir = dirname(found);
      }
    }
    if (!hasNativeAddon(sourceDir)) {
      throw new Error(
        `Downloaded npm package ${scope}/native-${target} does not contain liblove_node.node`
      );
    }

    mkdirSync(dirname(cacheDir), { recursive: true });
    rmSync(cacheDir, { recursive: true, force: true });
    renameSync(sourceDir, cacheDir);

    if (!existsSync(cacheMarker)) {
      throw new Error(
        `Failed to install native addon cache at ${cacheDir}`
      );
    }
    return cacheDir;
  } finally {
    rmSync(workDir, { recursive: true, force: true });
  }
}

export async function resolveTargetAssets(
  target: TargetPlatform,
  config: LoveJsBuildConfig,
  workspaceRoot: string,
  lovePackageDir: string
): Promise<ResolvedTargetAssets> {
  const { os, arch } = parseTarget(target);
  const host = getHostTarget();

  const nodeBinaryPath = await resolveNodeBinary(target, os, arch, config);

  let nativeDir: string | null = null;
  if (target === host) {
    nativeDir = findLocalNativeDir(
      target,
      config,
      workspaceRoot,
      lovePackageDir
    );
  }
  if (!nativeDir) {
    nativeDir = await ensureCachedNative(target, config);
  }

  return { target, os, arch, nodeBinaryPath, nativeDir };
}
