/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { existsSync, readFileSync, statSync } from "node:fs";
import { basename, dirname, join, resolve } from "node:path";
import {
  SUPPORTED_TARGETS,
  type BuildCliOptions,
  type LoveJsBuildConfig,
  type TargetPlatform,
} from "./types.ts";

type JsonRecord = Record<string, unknown>;

function isRecord(value: unknown): value is JsonRecord {
  return typeof value === "object" && value !== null && !Array.isArray(value);
}

function asNonEmptyString(value: unknown): string | undefined {
  if (typeof value !== "string") return undefined;
  const trimmed = value.trim();
  return trimmed.length > 0 ? trimmed : undefined;
}

function asBoolean(value: unknown): boolean | undefined {
  return typeof value === "boolean" ? value : undefined;
}

function extractAuthor(value: unknown): string | undefined {
  const direct = asNonEmptyString(value);
  if (direct) return direct;
  if (isRecord(value)) {
    return asNonEmptyString(value.name);
  }
  return undefined;
}

function firstString(
  ...values: Array<string | undefined>
): string | undefined {
  for (const value of values) {
    const str = asNonEmptyString(value);
    if (str) return str;
  }
  return undefined;
}

function readJsonFile(filePath: string): JsonRecord {
  let raw: string;
  try {
    raw = readFileSync(filePath, "utf8");
  } catch (err) {
    throw new Error(`Failed to read ${filePath}: ${(err as Error).message}`);
  }
  let parsed: unknown;
  try {
    parsed = JSON.parse(raw);
  } catch (err) {
    throw new Error(`Failed to parse ${filePath} as JSON: ${(err as Error).message}`);
  }
  if (!isRecord(parsed)) {
    throw new Error(`Expected a JSON object in ${filePath}`);
  }
  return parsed;
}

interface LocatedJson {
  path: string;
  dir: string;
  data: JsonRecord;
}

function findNamedJson(dirs: string[], fileName: string): LocatedJson | null {
  for (const dir of dirs) {
    const filePath = join(dir, fileName);
    if (existsSync(filePath) && statSync(filePath).isFile()) {
      return { path: filePath, dir, data: readJsonFile(filePath) };
    }
  }
  return null;
}

function findPackageJson(dirs: string[]): LocatedJson | null {
  let fallback: LocatedJson | null = null;
  for (const dir of dirs) {
    const filePath = join(dir, "package.json");
    if (!existsSync(filePath) || !statSync(filePath).isFile()) continue;
    const located: LocatedJson = { path: filePath, dir, data: readJsonFile(filePath) };
    if (isRecord(located.data.lovejs)) {
      return located;
    }
    if (!fallback) fallback = located;
  }
  return fallback;
}

export function getHostTarget(): TargetPlatform {
  const key = `${process.platform}-${process.arch}`;
  if ((SUPPORTED_TARGETS as readonly string[]).includes(key)) {
    return key as TargetPlatform;
  }
  throw new Error(
    `Unsupported host platform '${key}'. Supported targets: ${SUPPORTED_TARGETS.join(", ")}`
  );
}

export function sanitizeExecutableName(name: string): string {
  const sanitized = name
    .trim()
    .toLowerCase()
    .replace(/[^a-z0-9_-]+/g, "-")
    .replace(/-+/g, "-")
    .replace(/^-+|-+$/g, "");
  return sanitized || "game";
}

function normalizeTargetList(raw: unknown): string | string[] | undefined {
  if (raw === undefined || raw === null) return undefined;
  if (typeof raw === "string") return raw;
  if (Array.isArray(raw)) {
    for (const item of raw) {
      if (typeof item !== "string") {
        throw new Error("Targets must be strings");
      }
    }
    return raw as string[];
  }
  throw new Error("Targets must be a string or an array of strings");
}

export function parseTargets(
  raw: string | string[] | undefined
): TargetPlatform[] {
  const tokens: string[] = [];

  if (raw === undefined || raw === null) {
    tokens.push("host");
  } else if (typeof raw === "string") {
    for (const part of raw.split(",")) {
      const token = part.trim().toLowerCase();
      if (token) tokens.push(token);
    }
    if (tokens.length === 0) tokens.push("host");
  } else if (Array.isArray(raw)) {
    for (const item of raw) {
      if (typeof item !== "string") {
        throw new Error("Targets must be strings");
      }
      for (const part of item.split(",")) {
        const token = part.trim().toLowerCase();
        if (token) tokens.push(token);
      }
    }
    if (tokens.length === 0) tokens.push("host");
  } else {
    throw new Error("Targets must be a comma-separated string or an array of strings");
  }

  const result: TargetPlatform[] = [];
  const add = (target: TargetPlatform): void => {
    if (!result.includes(target)) result.push(target);
  };

  for (const token of tokens) {
    if (token === "all") {
      for (const target of SUPPORTED_TARGETS) add(target);
    } else if (token === "host" || token === "current") {
      add(getHostTarget());
    } else if ((SUPPORTED_TARGETS as readonly string[]).includes(token)) {
      add(token as TargetPlatform);
    } else {
      throw new Error(
        `Unsupported target '${token}'. Supported targets: ${SUPPORTED_TARGETS.join(", ")}`
      );
    }
  }

  return result;
}

function hasMainEntry(dir: string): boolean {
  return (
    existsSync(join(dir, "main.ts")) || existsSync(join(dir, "main.js"))
  );
}

function validateEntryDir(entry: string): void {
  if (!existsSync(entry) || !statSync(entry).isDirectory()) {
    throw new Error(`Game directory not found: ${entry}`);
  }
  if (!hasMainEntry(entry)) {
    throw new Error(
      `Game directory must contain main.ts or main.js: ${entry}`
    );
  }
}

function resolveIconPath(
  raw: string | undefined,
  baseDir: string,
  label: string
): string | undefined {
  const value = asNonEmptyString(raw);
  if (!value) return undefined;
  const iconPath = resolve(baseDir, value);
  if (!existsSync(iconPath) || !statSync(iconPath).isFile()) {
    throw new Error(`${label} not found: ${iconPath}`);
  }
  return iconPath;
}

function readLovePackageVersion(lovePackageDir: string): string {
  const packagePath = resolve(lovePackageDir, "package.json");
  if (!existsSync(packagePath)) return "0.0.0";
  try {
    const data = readJsonFile(packagePath);
    return asNonEmptyString(data.version) ?? "0.0.0";
  } catch {
    return "0.0.0";
  }
}

export function resolveBuildConfig(
  cwd: string,
  lovePackageDir: string,
  cliOpts: BuildCliOptions
): LoveJsBuildConfig {
  const cwdAbs = resolve(cwd);
  const cliGameDir = asNonEmptyString(cliOpts.gameDir);
  const cliGameDirAbs = cliGameDir ? resolve(cwdAbs, cliGameDir) : undefined;

  const searchDirs: string[] = [cwdAbs];
  if (cliGameDirAbs) {
    const parentDir = dirname(cliGameDirAbs);
    if (!searchDirs.includes(parentDir)) {
      searchDirs.push(parentDir);
    }
  }

  const configLoc = findNamedJson(searchDirs, "love-js.config.json");
  const pkgLoc = findPackageJson(searchDirs);

  const configData = configLoc?.data ?? {};
  const configDir = configLoc?.dir ?? cwdAbs;
  const pkgData = pkgLoc?.data ?? {};
  const pkgDir = pkgLoc?.dir ?? cwdAbs;
  const pkgLovejs = isRecord(pkgData.lovejs) ? pkgData.lovejs : {};

  // Resolve game entry directory.
  let entry: string;
  const cliEntry = cliGameDirAbs;
  const configEntry = asNonEmptyString(configData.entry);
  const pkgEntry = asNonEmptyString(pkgLovejs.entry);

  if (cliEntry) {
    entry = cliEntry;
  } else if (configEntry) {
    entry = resolve(configDir, configEntry);
  } else if (pkgEntry) {
    entry = resolve(pkgDir, pkgEntry);
  } else {
    const srcCandidate = resolve(cwdAbs, "src");
    entry = hasMainEntry(srcCandidate) ? srcCandidate : cwdAbs;
  }
  validateEntryDir(entry);

  const fallbackName =
    basename(entry) === "src"
      ? basename(dirname(entry))
      : basename(entry);

  const name =
    firstString(
      cliOpts.name,
      asNonEmptyString(configData.name),
      asNonEmptyString(pkgLovejs.name),
      asNonEmptyString(pkgData.name)
    ) ?? (fallbackName || "My Game");

  const executable = sanitizeExecutableName(
    firstString(
      cliOpts.executable,
      asNonEmptyString(configData.executable),
      asNonEmptyString(pkgLovejs.executable)
    ) ?? name
  );

  const identifier =
    firstString(
      cliOpts.identifier,
      asNonEmptyString(configData.identifier),
      asNonEmptyString(pkgLovejs.identifier)
    ) ?? `com.lovejs.${executable}`;

  const version =
    firstString(
      cliOpts.version,
      asNonEmptyString(configData.version),
      asNonEmptyString(pkgLovejs.version),
      asNonEmptyString(pkgData.version)
    ) ?? "1.0.0";

  const author =
    firstString(
      cliOpts.author,
      asNonEmptyString(configData.author),
      asNonEmptyString(pkgLovejs.author),
      extractAuthor(pkgData.author)
    ) ?? "Unknown";

  const copyright =
    firstString(
      cliOpts.copyright,
      asNonEmptyString(configData.copyright),
      asNonEmptyString(pkgLovejs.copyright)
    ) ?? `Copyright (c) ${new Date().getFullYear()} ${author}`;

  // Resolve icon path relative to the file that declared it.
  let icon: string | undefined;
  if (asNonEmptyString(cliOpts.icon)) {
    icon = resolveIconPath(cliOpts.icon, cwdAbs, "Icon file");
  } else if (asNonEmptyString(configData.icon)) {
    icon = resolveIconPath(asNonEmptyString(configData.icon), configDir, "Icon file");
  } else if (asNonEmptyString(pkgLovejs.icon)) {
    icon = resolveIconPath(asNonEmptyString(pkgLovejs.icon), pkgDir, "Icon file");
  }

  let outDir: string;
  if (asNonEmptyString(cliOpts.outDir)) {
    outDir = resolve(cwdAbs, asNonEmptyString(cliOpts.outDir) as string);
  } else if (asNonEmptyString(configData.outDir)) {
    outDir = resolve(configDir, asNonEmptyString(configData.outDir) as string);
  } else if (asNonEmptyString(pkgLovejs.outDir)) {
    outDir = resolve(pkgDir, asNonEmptyString(pkgLovejs.outDir) as string);
  } else {
    outDir = resolve(cwdAbs, "dist", executable);
  }

  const consoleEnabled =
    cliOpts.console ??
    asBoolean(configData.console) ??
    asBoolean(pkgLovejs.console) ??
    false;

  let targets: TargetPlatform[];
  if (cliOpts.targets !== undefined) {
    targets = parseTargets(cliOpts.targets);
  } else if (configData.targets !== undefined) {
    targets = parseTargets(normalizeTargetList(configData.targets));
  } else if (pkgLovejs.targets !== undefined) {
    targets = parseTargets(normalizeTargetList(pkgLovejs.targets));
  } else {
    targets = [getHostTarget()];
  }

  const codesignIdentity = firstString(
    cliOpts.codesignIdentity,
    asNonEmptyString(configData.codesignIdentity),
    asNonEmptyString(pkgLovejs.codesignIdentity)
  );

  const appImage =
    cliOpts.appImage ??
    asBoolean(configData.appImage) ??
    asBoolean(pkgLovejs.appImage) ??
    false;

  const nodeVersion =
    firstString(
      cliOpts.nodeVersion,
      asNonEmptyString(configData.nodeVersion),
      asNonEmptyString(pkgLovejs.nodeVersion)
    ) ?? process.version;

  const npmScope =
    firstString(
      asNonEmptyString(configData.npmScope),
      asNonEmptyString(pkgLovejs.npmScope)
    )?.replace(/\/+$/, "") ?? "@love-js";

  const nativeVersion = readLovePackageVersion(lovePackageDir);

  return {
    name,
    executable,
    identifier,
    version,
    author,
    copyright,
    icon,
    entry,
    outDir,
    console: consoleEnabled,
    targets,
    codesignIdentity,
    appImage,
    nodeVersion,
    npmScope,
    nativeVersion,
  };
}
