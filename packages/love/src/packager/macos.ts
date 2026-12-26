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
  readdirSync,
  rmSync,
  writeFileSync,
} from "node:fs";
import { join, resolve } from "node:path";
import type { GeneratedIcons } from "./icons.ts";
import type { LoveJsBuildConfig, ResolvedTargetAssets, TargetBuildResult } from "./types.ts";
import {
  copyNativeAssets,
  injectSeaIntoBinary,
  resolveNativeSourceDir,
  stageLoveRuntime,
} from "./sea.ts";

function escapeXml(value: string): string {
  return value
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;")
    .replace(/'/g, "&apos;");
}

function bundleIdentifier(config: LoveJsBuildConfig): string {
  const rawConfig = config as unknown as { identifier?: string; bundleId?: string };
  if (rawConfig.identifier) {
    return rawConfig.identifier;
  }
  if (rawConfig.bundleId) {
    return rawConfig.bundleId;
  }
  const safeName = (config.executable || config.name || "game")
    .toLowerCase()
    .replace(/[^a-z0-9.-]+/g, "-")
    .replace(/^-+|-+$/g, "");
  return `com.lovejs.${safeName || "game"}`;
}

function collectMachOBinaries(dir: string): string[] {
  const results: string[] = [];
  if (!existsSync(dir)) {
    return results;
  }
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    const fullPath = join(dir, entry.name);
    if (entry.isSymbolicLink()) {
      continue;
    }
    if (entry.isDirectory()) {
      results.push(...collectMachOBinaries(fullPath));
      continue;
    }
    if (!entry.isFile()) {
      continue;
    }
    const lower = entry.name.toLowerCase();
    if (
      entry.name === "liblove_node.node" ||
      lower.endsWith(".node") ||
      lower.endsWith(".dylib") ||
      lower.endsWith(".so")
    ) {
      results.push(fullPath);
    }
  }
  return results.sort();
}

export async function packageMacOS(
  config: LoveJsBuildConfig,
  assets: ResolvedTargetAssets,
  gameArchivePath: string,
  seaBlob: Buffer,
  icons: GeneratedIcons | null,
  lovePackageDir: string
): Promise<TargetBuildResult> {
  const bundleRoot = resolve(config.outDir, `${config.executable}-${assets.target}`);
  const appDir = resolve(bundleRoot, `${config.name}.app`);
  const contentsDir = join(appDir, "Contents");
  const macosDir = join(contentsDir, "MacOS");
  const resourcesDir = join(contentsDir, "Resources");
  const appPayloadDir = join(resourcesDir, "app");
  const loveDestDir = join(appPayloadDir, "love");
  const nativeDestDir = join(appPayloadDir, "native");

  rmSync(appDir, { recursive: true, force: true });
  mkdirSync(macosDir, { recursive: true });
  mkdirSync(resourcesDir, { recursive: true });
  mkdirSync(appPayloadDir, { recursive: true });

  const executablePath = join(macosDir, config.executable);
  copyFileSync(assets.nodeBinaryPath, executablePath);
  chmodSync(executablePath, 0o755);
  await injectSeaIntoBinary(executablePath, seaBlob, "darwin");

  copyFileSync(gameArchivePath, join(appPayloadDir, "game.love"));
  stageLoveRuntime(lovePackageDir, loveDestDir);
  copyNativeAssets(resolveNativeSourceDir(assets), nativeDestDir);

  const hasIcon = Boolean(icons?.icnsBuffer);
  if (icons?.icnsBuffer) {
    writeFileSync(join(resourcesDir, "AppIcon.icns"), icons.icnsBuffer);
  }

  const name = escapeXml(config.name);
  const identifier = escapeXml(bundleIdentifier(config));
  const executable = escapeXml(config.executable);
  const version = escapeXml(config.version);

  const plistLines = [
    '<?xml version="1.0" encoding="UTF-8"?>',
    '<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">',
    '<plist version="1.0">',
    "<dict>",
    "\t<key>CFBundleName</key>",
    `\t<string>${name}</string>`,
    "\t<key>CFBundleDisplayName</key>",
    `\t<string>${name}</string>`,
    "\t<key>CFBundleIdentifier</key>",
    `\t<string>${identifier}</string>`,
    "\t<key>CFBundleExecutable</key>",
    `\t<string>${executable}</string>`,
    "\t<key>CFBundleVersion</key>",
    `\t<string>${version}</string>`,
    "\t<key>CFBundleShortVersionString</key>",
    `\t<string>${version}</string>`,
    "\t<key>CFBundlePackageType</key>",
    "\t<string>APPL</string>",
    "\t<key>CFBundleInfoDictionaryVersion</key>",
    "\t<string>6.0</string>",
    "\t<key>LSMinimumSystemVersion</key>",
    "\t<string>15.0</string>",
    "\t<key>NSHighResolutionCapable</key>",
    "\t<true/>",
  ];
  if (hasIcon) {
    plistLines.push("\t<key>CFBundleIconFile</key>", "\t<string>AppIcon</string>");
  }
  plistLines.push("</dict>", "</plist>", "");

  writeFileSync(join(contentsDir, "Info.plist"), plistLines.join("\n"), "utf8");

  if (process.platform === "darwin") {
    const identity = config.codesignIdentity || "-";
    const nestedBinaries = collectMachOBinaries(nativeDestDir);
    for (const binary of nestedBinaries) {
      execFileSync("codesign", ["--force", "--sign", identity, binary], { stdio: "pipe" });
    }
    execFileSync("codesign", ["--force", "--sign", identity, executablePath], {
      stdio: "pipe",
    });
    execFileSync("codesign", ["--force", "--sign", identity, appDir], { stdio: "pipe" });
  } else {
    console.log(
      `[macos] Skipping codesign on non-macOS host (${process.platform}); bundle written unsigned.`
    );
  }

  return {
    target: assets.target,
    outputPath: appDir,
    executablePath,
  };
}
