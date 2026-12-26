/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { copyFileSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { createRequire } from "node:module";
import { join, resolve } from "node:path";
import type { GeneratedIcons } from "./icons.ts";
import type { LoveJsBuildConfig, ResolvedTargetAssets, TargetBuildResult } from "./types.ts";
import {
  copyNativeAssets,
  injectSeaIntoBinary,
  resolveNativeSourceDir,
  stageLoveRuntime,
} from "./sea.ts";

const require = createRequire(import.meta.url);

function parseVersionParts(version: string): [number, number, number] {
  const parts = String(version || "0.0.0").split(".");
  const parsePart = (part: string | undefined): number => {
    const match = /^(\d+)/.exec((part ?? "").trim());
    if (!match) {
      return 0;
    }
    const value = Number.parseInt(match[1], 10);
    return Number.isFinite(value) && value >= 0 ? value : 0;
  };
  return [parsePart(parts[0]), parsePart(parts[1]), parsePart(parts[2])];
}

export function patchWindowsExecutable(
  exePath: string,
  config: LoveJsBuildConfig,
  icoBuffer?: Buffer
): void {
  const { NtExecutable, NtExecutableResource, Resource, Data } = require("resedit");

  const exe = NtExecutable.from(readFileSync(exePath), { ignoreCert: true });
  const res = NtExecutableResource.from(exe);

  if (icoBuffer) {
    const iconFile = Data.IconFile.from(icoBuffer);
    Resource.IconGroupEntry.replaceIconsForResource(
      res.entries,
      1,
      1033,
      iconFile.icons.map((item: any) => item.data)
    );
  }

  const [major, minor, patch] = parseVersionParts(config.version);
  const viList = Resource.VersionInfo.fromEntries(res.entries);
  const vi = viList[0] ?? Resource.VersionInfo.createEmpty();
  vi.setFileVersion(major, minor, patch, 0, 1033);
  vi.setProductVersion(major, minor, patch, 0, 1033);
  vi.setStringValues(
    { lang: 1033, codepage: 1200 },
    {
      FileDescription: config.name,
      ProductName: config.name,
      CompanyName: config.author || config.name,
      FileVersion: config.version,
      ProductVersion: config.version,
      LegalCopyright: config.copyright || "",
      OriginalFilename: `${config.executable}.exe`,
      InternalName: config.executable,
    }
  );
  vi.outputToResourceEntries(res.entries);
  res.outputResource(exe);

  if (!config.console) {
    // IMAGE_SUBSYSTEM_WINDOWS_GUI
    exe.newHeader.optionalHeader.subsystem = 2;
  } else {
    // IMAGE_SUBSYSTEM_WINDOWS_CUI
    exe.newHeader.optionalHeader.subsystem = 3;
  }

  writeFileSync(exePath, Buffer.from(exe.generate()));
}

export async function packageWindows(
  config: LoveJsBuildConfig,
  assets: ResolvedTargetAssets,
  gameArchivePath: string,
  seaBlob: Buffer,
  icons: GeneratedIcons | null,
  lovePackageDir: string
): Promise<TargetBuildResult> {
  const targetDir = resolve(config.outDir, `${config.executable}-${assets.target}`);
  rmSync(targetDir, { recursive: true, force: true });
  mkdirSync(targetDir, { recursive: true });

  const exePath = join(targetDir, `${config.executable}.exe`);
  copyFileSync(assets.nodeBinaryPath, exePath);

  // Patch PE resources/header first, then inject the SEA blob into the patched exe.
  patchWindowsExecutable(exePath, config, icons?.icoBuffer);
  await injectSeaIntoBinary(exePath, seaBlob, "win32");

  const resourcesDir = join(targetDir, "resources");
  const loveDestDir = join(resourcesDir, "love");
  const nativeDestDir = join(resourcesDir, "native");
  mkdirSync(resourcesDir, { recursive: true });
  copyFileSync(gameArchivePath, join(resourcesDir, "game.love"));
  stageLoveRuntime(lovePackageDir, loveDestDir);
  copyNativeAssets(resolveNativeSourceDir(assets), nativeDestDir);

  return {
    target: assets.target,
    outputPath: targetDir,
    executablePath: exePath,
  };
}
