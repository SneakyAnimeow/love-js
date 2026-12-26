/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { mkdirSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import type { GeneratedIcons } from "./icons.ts";
import type {
  BuildCliOptions,
  LoveJsBuildConfig,
  ResolvedTargetAssets,
  TargetBuildResult,
  TargetPlatform,
} from "./types.ts";
import { createZipFromDirectory } from "./zip.ts";
import { resolveBuildConfig } from "./config.ts";
import { generateIcons } from "./icons.ts";
import { resolveTargetAssets } from "./fetch.ts";
import { generateSeaBlob } from "./sea.ts";
import { packageMacOS } from "./macos.ts";
import { patchWindowsExecutable, packageWindows } from "./windows.ts";
import { packageLinux } from "./linux.ts";

export type {
  BuildCliOptions,
  LoveJsBuildConfig,
  ResolvedTargetAssets,
  TargetBuildResult,
  TargetPlatform,
} from "./types.ts";
export { SUPPORTED_TARGETS } from "./types.ts";
export type { GeneratedIcons } from "./icons.ts";
export { createZipFromDirectory } from "./zip.ts";
export { resolveBuildConfig } from "./config.ts";
export { generateIcons } from "./icons.ts";
export { resolveTargetAssets } from "./fetch.ts";
export { generateSeaBlob, injectSeaIntoBinary, stageLoveRuntime, copyNativeAssets } from "./sea.ts";
export { packageMacOS } from "./macos.ts";
export { patchWindowsExecutable, packageWindows } from "./windows.ts";
export { packageLinux } from "./linux.ts";

function targetPlatform(
  target: TargetPlatform,
  assets: ResolvedTargetAssets
): "macos" | "windows" | "linux" {
  const raw = [
    String(target),
    String(assets.target),
    String((assets as unknown as { platform?: string }).platform ?? ""),
    String((assets as unknown as { os?: string }).os ?? ""),
  ]
    .join(" ")
    .toLowerCase();

  if (raw.includes("mac") || raw.includes("darwin")) {
    return "macos";
  }
  if (raw.includes("win")) {
    return "windows";
  }
  if (raw.includes("linux")) {
    return "linux";
  }
  throw new Error(`Unsupported build target: ${String(target)}`);
}

export async function buildNativeApp(
  love: any,
  workspaceRoot: string,
  lovePackageDir: string,
  cliOpts: BuildCliOptions
): Promise<TargetBuildResult[]> {
  const config = resolveBuildConfig(process.cwd(), lovePackageDir, cliOpts);
  mkdirSync(config.outDir, { recursive: true });

  const workDir = mkdtempSync(join(tmpdir(), "love-js-native-build-"));

  try {
    const gameArchivePath = createZipFromDirectory(
      config.entry,
      join(workDir, "game.love")
    );

    const icons: GeneratedIcons | null = config.icon
      ? generateIcons(love, config.icon)
      : null;

    const seaBlob = generateSeaBlob(workDir);

    const results: TargetBuildResult[] = [];

    for (const target of config.targets) {
      const assets = await resolveTargetAssets(target, config, workspaceRoot, lovePackageDir);
      const platform = targetPlatform(target, assets);

      let result: TargetBuildResult;
      if (platform === "macos") {
        result = await packageMacOS(
          config,
          assets,
          gameArchivePath,
          seaBlob,
          icons,
          lovePackageDir
        );
      } else if (platform === "windows") {
        result = await packageWindows(
          config,
          assets,
          gameArchivePath,
          seaBlob,
          icons,
          lovePackageDir
        );
      } else {
        result = await packageLinux(
          config,
          assets,
          gameArchivePath,
          seaBlob,
          icons,
          lovePackageDir
        );
      }

      console.log(`Built ${String(result.target)}: ${result.outputPath}`);
      console.log(`  Executable: ${result.executablePath}`);
      results.push(result);
    }

    return results;
  } finally {
    rmSync(workDir, { recursive: true, force: true });
  }
}
