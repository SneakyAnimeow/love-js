/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { execFileSync } from "node:child_process";
import { constants } from "node:fs";
import {
  accessSync,
  chmodSync,
  copyFileSync,
  cpSync,
  existsSync,
  mkdirSync,
  mkdtempSync,
  rmSync,
  statSync,
  writeFileSync,
} from "node:fs";
import { tmpdir } from "node:os";
import { delimiter, join, resolve } from "node:path";
import type { GeneratedIcons } from "./icons.ts";
import type { LoveJsBuildConfig, ResolvedTargetAssets, TargetBuildResult } from "./types.ts";
import {
  copyNativeAssets,
  injectSeaIntoBinary,
  resolveNativeSourceDir,
  stageLoveRuntime,
} from "./sea.ts";

// Minimal 1x1 transparent PNG used only if no icon was generated but an
// AppImage build requires one in the AppDir.
const FALLBACK_PNG = Buffer.from(
  "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII=",
  "base64"
);

function findOnPath(command: string): string | null {
  const pathEnv = process.env.PATH ?? "";
  for (const dir of pathEnv.split(delimiter)) {
    if (!dir) {
      continue;
    }
    const candidate = join(dir, command);
    try {
      const stat = statSync(candidate);
      if (!stat.isFile()) {
        continue;
      }
      accessSync(candidate, constants.X_OK);
      return candidate;
    } catch {
      // Not executable or does not exist.
    }
  }
  return null;
}

function appImageArch(assets: ResolvedTargetAssets): string {
  const raw =
    (assets as unknown as { arch?: string; architecture?: string }).arch ??
    (assets as unknown as { architecture?: string }).architecture ??
    String(assets.target);
  const lower = String(raw).toLowerCase();
  if (lower.includes("x86_64") || lower.includes("amd64") || /(^|[^a-z0-9])x64($|[^a-z0-9])/.test(lower)) {
    return "x86_64";
  }
  if (lower.includes("aarch64") || lower.includes("arm64")) {
    return "aarch64";
  }
  if (lower === "x64") {
    return "x86_64";
  }
  if (lower === "arm64") {
    return "aarch64";
  }
  return lower;
}

function desktopEntry(config: LoveJsBuildConfig): string {
  const name = config.name.replace(/[\r\n]+/g, " ");
  return [
    "[Desktop Entry]",
    "Type=Application",
    `Name=${name}`,
    `Exec=${config.executable}`,
    "Icon=icon.png",
    `Terminal=${config.console ? "true" : "false"}`,
    "Categories=Game;",
    "",
  ].join("\n");
}

export async function packageLinux(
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

  const exePath = join(targetDir, config.executable);
  copyFileSync(assets.nodeBinaryPath, exePath);
  chmodSync(exePath, 0o755);
  await injectSeaIntoBinary(exePath, seaBlob, "linux");

  const resourcesDir = join(targetDir, "resources");
  const loveDestDir = join(resourcesDir, "love");
  const nativeDestDir = join(resourcesDir, "native");
  mkdirSync(resourcesDir, { recursive: true });
  copyFileSync(gameArchivePath, join(resourcesDir, "game.love"));
  stageLoveRuntime(lovePackageDir, loveDestDir);
  copyNativeAssets(resolveNativeSourceDir(assets), nativeDestDir);

  if (icons?.png512Buffer) {
    writeFileSync(join(targetDir, "icon.png"), icons.png512Buffer);
  }

  writeFileSync(join(targetDir, `${config.executable}.desktop`), desktopEntry(config), "utf8");

  let outputPath = targetDir;

  if (config.appImage && process.platform === "linux") {
    const appimagetool = findOnPath("appimagetool");
    if (!appimagetool) {
      console.log(
        "[linux] appimagetool not found on PATH; keeping portable folder instead of building AppImage."
      );
      return {
        target: assets.target,
        outputPath: targetDir,
        executablePath: exePath,
      };
    }

    const arch = appImageArch(assets);
    const appImagePath = join(targetDir, `${config.executable}-${arch}.AppImage`);
    const appDir = mkdtempSync(join(tmpdir(), "love-js-appdir-"));

    try {
      const appDirBin = join(appDir, "usr", "bin");
      const appDirLib = join(appDir, "usr", "lib", "love-js");
      mkdirSync(appDirBin, { recursive: true });
      mkdirSync(appDirLib, { recursive: true });

      const appRunPath = join(appDir, "AppRun");
      writeFileSync(
        appRunPath,
        [
          "#!/bin/sh",
          "set -eu",
          'HERE="$(cd "$(dirname "$0")" && pwd)"',
          `exec "$HERE/usr/bin/${config.executable}" "$@"`,
          "",
        ].join("\n"),
        "utf8"
      );
      chmodSync(appRunPath, 0o755);

      writeFileSync(
        join(appDir, `${config.executable}.desktop`),
        desktopEntry(config),
        "utf8"
      );

      const iconSource = join(targetDir, "icon.png");
      if (existsSync(iconSource)) {
        copyFileSync(iconSource, join(appDir, "icon.png"));
      } else {
        writeFileSync(join(appDir, "icon.png"), FALLBACK_PNG);
      }

      const appDirExe = join(appDirBin, config.executable);
      copyFileSync(exePath, appDirExe);
      chmodSync(appDirExe, 0o755);

      copyFileSync(gameArchivePath, join(appDirLib, "game.love"));
      cpSync(loveDestDir, join(appDirLib, "love"), { recursive: true });
      cpSync(nativeDestDir, join(appDirLib, "native"), { recursive: true });

      rmSync(appImagePath, { force: true });
      const env = { ...process.env, ARCH: arch };
      try {
        execFileSync(appimagetool, [appDir, appImagePath], { env, stdio: "pipe" });
      } catch (firstError) {
        // appimagetool distributed as an AppImage may need extract-and-run when
        // FUSE is unavailable on the build host.
        rmSync(appImagePath, { force: true });
        try {
          execFileSync(
            appimagetool,
            ["--appimage-extract-and-run", appDir, appImagePath],
            { env, stdio: "pipe" }
          );
        } catch {
          throw firstError;
        }
      }

      outputPath = appImagePath;
    } finally {
      rmSync(appDir, { recursive: true, force: true });
    }
  } else if (config.appImage && process.platform !== "linux") {
    console.log(
      `[linux] Skipping AppImage build on non-Linux host (${process.platform}); keeping portable folder.`
    );
  }

  return {
    target: assets.target,
    outputPath,
    executablePath: exePath,
  };
}
