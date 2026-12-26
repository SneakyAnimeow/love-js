/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

export type TargetPlatform =
  | "darwin-arm64"
  | "darwin-x64"
  | "win32-x64"
  | "win32-arm64"
  | "linux-x64"
  | "linux-arm64";

export const SUPPORTED_TARGETS: readonly TargetPlatform[] = [
  "darwin-arm64",
  "darwin-x64",
  "win32-x64",
  "win32-arm64",
  "linux-x64",
  "linux-arm64",
] as const;

export interface LoveJsBuildConfig {
  name: string;
  executable: string;
  identifier: string;
  version: string;
  author: string;
  copyright: string;
  icon?: string;
  entry: string;
  outDir: string;
  console: boolean;
  targets: TargetPlatform[];
  codesignIdentity?: string;
  appImage: boolean;
  nodeVersion: string;
  npmScope: string;
  nativeVersion: string;
}

export interface BuildCliOptions {
  gameDir?: string;
  outDir?: string;
  name?: string;
  executable?: string;
  identifier?: string;
  version?: string;
  author?: string;
  copyright?: string;
  icon?: string;
  targets?: string[];
  console?: boolean;
  codesignIdentity?: string;
  appImage?: boolean;
  nodeVersion?: string;
  lite?: boolean;
}

export interface ResolvedTargetAssets {
  target: TargetPlatform;
  os: "darwin" | "win32" | "linux";
  arch: "arm64" | "x64";
  nodeBinaryPath: string;
  nativeDir: string;
}

export interface TargetBuildResult {
  target: TargetPlatform;
  outputPath: string;
  executablePath: string;
}
