/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { describe, it, expect } from "vitest";
import { execFileSync } from "node:child_process";
import {
  existsSync,
  mkdirSync,
  mkdtempSync,
  readFileSync,
  rmSync,
  writeFileSync,
} from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import love from "../packages/love/src/index.ts";
import {
  SUPPORTED_TARGETS,
  createZipFromDirectory,
  generateIcons,
  resolveBuildConfig,
} from "../packages/love/src/packager/index.ts";

const WORKSPACE_ROOT = resolve(import.meta.dirname, "..");
const CLI_PATH = resolve(WORKSPACE_ROOT, "packages/cli/src/index.ts");
const LOVE_PACKAGE_DIR = resolve(WORKSPACE_ROOT, "packages/love");

const PNG_MAGIC = Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);

function writeIconPng(iconPath: string, size: number = 128): void {
  love.openModule("filesystem");
  const dataModule = love.openModule("data") ?? love.data;
  const imageModule = love.openModule("image") ?? love.image;
  const image = imageModule.newImageData(size, size);
  const rgba = new Uint8Array(image.getBuffer());

  for (let y = 0; y < size; y++) {
    for (let x = 0; x < size; x++) {
      const offset = (y * size + x) * 4;
      rgba[offset] = Math.round((x / Math.max(1, size - 1)) * 255);
      rgba[offset + 1] = Math.round((y / Math.max(1, size - 1)) * 255);
      rgba[offset + 2] = 160;
      rgba[offset + 3] = 255;
    }
  }

  const encoded = image.encode("png");
  writeFileSync(iconPath, Buffer.from(new Uint8Array(encoded.getBuffer())));
  encoded.release?.();
  image.release?.();
  void dataModule;
}

function writeMainEntry(dir: string): void {
  writeFileSync(
    join(dir, "main.ts"),
    `export function load() {}\n`,
    "utf8"
  );
}

function listZipEntryNames(zipPath: string): string[] {
  const buf = readFileSync(zipPath);
  const minOffset = Math.max(0, buf.length - 65557);
  let eocd = -1;
  for (let i = buf.length - 22; i >= minOffset; i--) {
    if (buf.readUInt32LE(i) === 0x06054b50) {
      eocd = i;
      break;
    }
  }
  if (eocd < 0) {
    throw new Error(`Invalid ZIP archive: ${zipPath}`);
  }

  const totalEntries = buf.readUInt16LE(eocd + 10);
  let pos = buf.readUInt32LE(eocd + 16);
  const names: string[] = [];

  for (let i = 0; i < totalEntries; i++) {
    if (buf.readUInt32LE(pos) !== 0x02014b50) {
      throw new Error(`Invalid ZIP central directory entry at ${pos}`);
    }
    const nameLen = buf.readUInt16LE(pos + 28);
    const extraLen = buf.readUInt16LE(pos + 30);
    const commentLen = buf.readUInt16LE(pos + 32);
    names.push(buf.subarray(pos + 46, pos + 46 + nameLen).toString("utf8"));
    pos += 46 + nameLen + extraLen + commentLen;
  }

  return names;
}

describe("Phase 6: Native / self-contained builds", () => {
  it("packs a multi-file TS game with the pure-JS ZIP archiver, excludes ignored paths, and runs via PhysFS + CLI", () => {
    const workDir = mkdtempSync(join(tmpdir(), "lovejs-zip-phase6-"));
    try {
      const gameDir = join(workDir, "zipgame");
      mkdirSync(join(gameDir, "assets"), { recursive: true });
      mkdirSync(join(gameDir, "node_modules", "dep"), { recursive: true });
      mkdirSync(join(gameDir, ".git"), { recursive: true });
      mkdirSync(join(gameDir, "dist"), { recursive: true });

      writeFileSync(
        join(gameDir, "conf.ts"),
        `
        export function conf(t: any) {
          t.title = "ZipArchiverTS";
          t.window.width = 240;
          t.window.height = 160;
          t.window.vsync = 0;
        }
        `,
        "utf8"
      );

      writeFileSync(
        join(gameDir, "mathutil.ts"),
        `export function doubleSum(a: number, b: number): number { return (a + b) * 2; }\n`,
        "utf8"
      );

      writeFileSync(
        join(gameDir, "assets", "message.txt"),
        "HELLO_FROM_PURE_JS_ZIP",
        "utf8"
      );

      writeFileSync(
        join(gameDir, "main.ts"),
        `
        import love from "love";
        import { doubleSum } from "./mathutil.ts";

        export function load() {
          const [txt] = love.filesystem.read("assets/message.txt");
          const title = love.window.getTitle();
          const sum = doubleSum(20, 22);
          console.log(JSON.stringify({ ok: true, txt, title, sum }));
          love.event.quit(0);
        }
        `,
        "utf8"
      );

      // These must never end up inside the archive.
      writeFileSync(
        join(gameDir, "node_modules", "dep", "index.js"),
        "module.exports = 1;\n",
        "utf8"
      );
      writeFileSync(join(gameDir, ".git", "config"), "[core]\n", "utf8");
      writeFileSync(join(gameDir, "old.love"), "not-a-real-archive", "utf8");
      writeFileSync(join(gameDir, "dist", "stale.txt"), "stale", "utf8");

      const archivePath = join(workDir, "packed.love");
      const result = createZipFromDirectory(gameDir, archivePath);
      expect(result).toBe(resolve(archivePath));
      expect(existsSync(archivePath)).toBe(true);

      const names = listZipEntryNames(archivePath);
      expect(names).toEqual(
        expect.arrayContaining([
          "conf.ts",
          "main.ts",
          "mathutil.ts",
          "assets/message.txt",
        ])
      );
      expect(
        names.some((name) => name === "node_modules" || name.startsWith("node_modules/"))
      ).toBe(false);
      expect(
        names.some((name) => name === ".git" || name.startsWith(".git/"))
      ).toBe(false);
      expect(names.some((name) => name.toLowerCase().endsWith(".love"))).toBe(false);
      expect(names.some((name) => name === "dist" || name.startsWith("dist/"))).toBe(false);

      const out = execFileSync(process.execPath, [CLI_PATH, archivePath], {
        cwd: WORKSPACE_ROOT,
        encoding: "utf8",
        timeout: 20000,
      }).trim();
      const parsed = JSON.parse(out.split("\n").pop()!);
      expect(parsed).toEqual({
        ok: true,
        txt: "HELLO_FROM_PURE_JS_ZIP",
        title: "ZipArchiverTS",
        sum: 84,
      });
    } finally {
      rmSync(workDir, { recursive: true, force: true });
    }
  });

  it("generates macOS ICNS, Windows ICO, and 512px PNG icons from a 128x128 PNG", () => {
    const workDir = mkdtempSync(join(tmpdir(), "lovejs-icons-phase6-"));
    try {
      const iconPath = join(workDir, "icon.png");
      writeIconPng(iconPath, 128);

      const sourceBytes = readFileSync(iconPath);
      expect(sourceBytes.subarray(0, 8)).toEqual(PNG_MAGIC);

      const icons = generateIcons(love, iconPath);

      // ICNS container
      expect(icons.icnsBuffer).toBeDefined();
      const icns = icons.icnsBuffer as Buffer;
      expect(icns.subarray(0, 4).toString("ascii")).toBe("icns");
      expect(icns.readUInt32BE(4)).toBe(icns.length);
      const chunkTypes: string[] = [];
      let chunkOffset = 8;
      while (chunkOffset + 8 <= icns.length) {
        const osType = icns.subarray(chunkOffset, chunkOffset + 4).toString("ascii");
        const chunkSize = icns.readUInt32BE(chunkOffset + 4);
        expect(chunkSize).toBeGreaterThanOrEqual(8);
        chunkTypes.push(osType);
        chunkOffset += chunkSize;
      }
      expect(chunkOffset).toBe(icns.length);
      expect(chunkTypes).toEqual(
        expect.arrayContaining(["ic07", "ic08", "ic09", "ic10"])
      );

      // ICO container
      expect(icons.icoBuffer).toBeDefined();
      const ico = icons.icoBuffer as Buffer;
      expect(ico.subarray(0, 2)).toEqual(Buffer.from([0, 0]));
      expect(ico.readUInt16LE(2)).toBe(1);
      const icoCount = ico.readUInt16LE(4);
      expect(icoCount).toBeGreaterThanOrEqual(5);
      for (let i = 0; i < icoCount; i++) {
        const entryOffset = 6 + i * 16;
        const byteLength = ico.readUInt32LE(entryOffset + 8);
        const imageOffset = ico.readUInt32LE(entryOffset + 12);
        expect(imageOffset + byteLength).toBeLessThanOrEqual(ico.length);
        expect(ico.subarray(imageOffset, imageOffset + 4)).toEqual(
          PNG_MAGIC.subarray(0, 4)
        );
        expect(ico.subarray(imageOffset, imageOffset + 8)).toEqual(PNG_MAGIC);
      }

      // 512x512 PNG asset
      expect(icons.png512Buffer).toBeDefined();
      const png512 = icons.png512Buffer as Buffer;
      expect(png512.subarray(0, 8)).toEqual(PNG_MAGIC);

      const dataModule = love.openModule("data") ?? love.data;
      const imageModule = love.openModule("image") ?? love.image;
      const decoded = imageModule.newImageData(dataModule.newByteData(png512));
      expect(decoded.getDimensions()).toEqual([512, 512]);
      decoded.release?.();
    } finally {
      rmSync(workDir, { recursive: true, force: true });
    }
  });

  it("resolves build config precedence, target parsing, and executable sanitization", () => {
    const workDir = mkdtempSync(join(tmpdir(), "lovejs-config-phase6-"));
    try {
      const hostTarget = `${process.platform}-${process.arch}`;
      const year = new Date().getFullYear();

      // Defaults (folder name drives name/executable/identifier)
      const defaultDir = join(workDir, "My Game");
      mkdirSync(defaultDir, { recursive: true });
      writeMainEntry(defaultDir);

      const defaults = resolveBuildConfig(defaultDir, LOVE_PACKAGE_DIR, {});
      expect(defaults).toMatchObject({
        name: "My Game",
        executable: "my-game",
        identifier: "com.lovejs.my-game",
        version: "1.0.0",
        author: "Unknown",
        entry: resolve(defaultDir),
        outDir: resolve(defaultDir, "dist", "my-game"),
        console: false,
        targets: [hostTarget],
        appImage: false,
        nodeVersion: process.version,
        npmScope: "@love-js",
      });
      expect(defaults.icon).toBeUndefined();
      expect(defaults.copyright).toContain("Unknown");

      // package.json top-level fields override defaults
      const pkgTopDir = join(workDir, "pkg-top");
      mkdirSync(pkgTopDir, { recursive: true });
      writeMainEntry(pkgTopDir);
      writeFileSync(
        join(pkgTopDir, "package.json"),
        JSON.stringify(
          {
            name: "Package Top Game",
            version: "0.5.0",
            author: { name: "Top Author" },
          },
          null,
          2
        ),
        "utf8"
      );

      const pkgTop = resolveBuildConfig(pkgTopDir, LOVE_PACKAGE_DIR, {});
      expect(pkgTop.name).toBe("Package Top Game");
      expect(pkgTop.executable).toBe("package-top-game");
      expect(pkgTop.identifier).toBe("com.lovejs.package-top-game");
      expect(pkgTop.version).toBe("0.5.0");
      expect(pkgTop.author).toBe("Top Author");
      expect(pkgTop.copyright).toBe(`Copyright (c) ${year} Top Author`);

      // package.json "lovejs" overrides top-level package fields
      const pkgLoveDir = join(workDir, "pkg-lovejs");
      mkdirSync(pkgLoveDir, { recursive: true });
      writeMainEntry(pkgLoveDir);
      writeFileSync(
        join(pkgLoveDir, "package.json"),
        JSON.stringify(
          {
            name: "Top Package Name",
            version: "0.9.0",
            author: "Top Author",
            lovejs: {
              name: "LoveJS Config Game",
              executable: "LoveJS Exe!",
              identifier: "com.example.lovejs",
              version: "2.0.0",
              author: "LoveJS Author",
              copyright: "Copyright 2026 LoveJS",
              console: true,
              targets: ["linux-x64"],
              outDir: "pkg-out",
              appImage: true,
              codesignIdentity: "Pkg Identity",
              nodeVersion: "21.0.0",
            },
          },
          null,
          2
        ),
        "utf8"
      );

      const pkgLove = resolveBuildConfig(pkgLoveDir, LOVE_PACKAGE_DIR, {});
      expect(pkgLove.name).toBe("LoveJS Config Game");
      expect(pkgLove.executable).toBe("lovejs-exe");
      expect(pkgLove.identifier).toBe("com.example.lovejs");
      expect(pkgLove.version).toBe("2.0.0");
      expect(pkgLove.author).toBe("LoveJS Author");
      expect(pkgLove.copyright).toBe("Copyright 2026 LoveJS");
      expect(pkgLove.console).toBe(true);
      expect(pkgLove.targets).toEqual(["linux-x64"]);
      expect(pkgLove.outDir).toBe(resolve(pkgLoveDir, "pkg-out"));
      expect(pkgLove.appImage).toBe(true);
      expect(pkgLove.codesignIdentity).toBe("Pkg Identity");
      expect(pkgLove.nodeVersion).toBe("21.0.0");

      // love-js.config.json overrides package.json "lovejs"
      const configDir = join(workDir, "config-file");
      mkdirSync(configDir, { recursive: true });
      writeMainEntry(configDir);
      writeFileSync(
        join(configDir, "love-js.config.json"),
        JSON.stringify(
          {
            name: "Config File Game",
            executable: "Config Exe",
            identifier: "com.config.game",
            version: "3.0.0",
            author: "Config Author",
            copyright: "Copyright 2026 Config",
            console: false,
            targets: "darwin-x64, linux-arm64",
            outDir: "config-out",
            appImage: true,
            codesignIdentity: "Config Identity",
            nodeVersion: "20.11.1",
          },
          null,
          2
        ),
        "utf8"
      );
      writeFileSync(
        join(configDir, "package.json"),
        JSON.stringify(
          {
            name: "Ignored Package",
            version: "0.1.0",
            lovejs: {
              name: "Ignored LoveJS Name",
              executable: "ignored-exe",
              version: "0.2.0",
              targets: ["linux-x64"],
              console: true,
            },
          },
          null,
          2
        ),
        "utf8"
      );

      const fromConfig = resolveBuildConfig(configDir, LOVE_PACKAGE_DIR, {});
      expect(fromConfig.name).toBe("Config File Game");
      expect(fromConfig.executable).toBe("config-exe");
      expect(fromConfig.identifier).toBe("com.config.game");
      expect(fromConfig.version).toBe("3.0.0");
      expect(fromConfig.author).toBe("Config Author");
      expect(fromConfig.copyright).toBe("Copyright 2026 Config");
      expect(fromConfig.console).toBe(false);
      expect(fromConfig.targets).toEqual(["darwin-x64", "linux-arm64"]);
      expect(fromConfig.outDir).toBe(resolve(configDir, "config-out"));
      expect(fromConfig.appImage).toBe(true);
      expect(fromConfig.codesignIdentity).toBe("Config Identity");
      expect(fromConfig.nodeVersion).toBe("20.11.1");

      // CLI flags override config files
      const iconPath = join(configDir, "icon.png");
      writeFileSync(iconPath, Buffer.from([1, 2, 3, 4]));
      const fromCli = resolveBuildConfig(configDir, LOVE_PACKAGE_DIR, {
        name: "CLI Game",
        executable: "  My Cool Game!!  ",
        identifier: "com.cli.game",
        version: "4.0.0",
        author: "CLI Author",
        copyright: "Copyright 2026 CLI",
        icon: "icon.png",
        console: true,
        targets: ["win32-x64", "linux-x64, darwin-arm64"],
        outDir: "cli-out",
        codesignIdentity: "CLI Identity",
        appImage: false,
        nodeVersion: "22.0.0",
      });
      expect(fromCli.name).toBe("CLI Game");
      expect(fromCli.executable).toBe("my-cool-game");
      expect(fromCli.identifier).toBe("com.cli.game");
      expect(fromCli.version).toBe("4.0.0");
      expect(fromCli.author).toBe("CLI Author");
      expect(fromCli.copyright).toBe("Copyright 2026 CLI");
      expect(fromCli.icon).toBe(iconPath);
      expect(fromCli.console).toBe(true);
      expect(fromCli.targets).toEqual(["win32-x64", "linux-x64", "darwin-arm64"]);
      expect(fromCli.outDir).toBe(resolve(configDir, "cli-out"));
      expect(fromCli.codesignIdentity).toBe("CLI Identity");
      expect(fromCli.appImage).toBe(false);
      expect(fromCli.nodeVersion).toBe("22.0.0");

      // Target parsing: host, all, comma-separated, repeated entries, invalid
      const targetDir = join(workDir, "targets");
      mkdirSync(targetDir, { recursive: true });
      writeMainEntry(targetDir);

      expect(
        resolveBuildConfig(targetDir, LOVE_PACKAGE_DIR, { targets: ["host"] }).targets
      ).toEqual([hostTarget]);
      expect(
        resolveBuildConfig(targetDir, LOVE_PACKAGE_DIR, { targets: ["all"] }).targets
      ).toEqual([...SUPPORTED_TARGETS]);
      expect(
        resolveBuildConfig(targetDir, LOVE_PACKAGE_DIR, {
          targets: ["linux-x64, win32-arm64"],
        }).targets
      ).toEqual(["linux-x64", "win32-arm64"]);
      expect(
        resolveBuildConfig(targetDir, LOVE_PACKAGE_DIR, {
          targets: ["darwin-x64", "linux-x64,win32-x64", "linux-x64"],
        }).targets
      ).toEqual(["darwin-x64", "linux-x64", "win32-x64"]);
      expect(() =>
        resolveBuildConfig(targetDir, LOVE_PACKAGE_DIR, { targets: ["plan9-x64"] })
      ).toThrow(/Unsupported target/);

      // Executable name sanitization
      expect(
        resolveBuildConfig(targetDir, LOVE_PACKAGE_DIR, {
          executable: "  My Cool Game!!  ",
        }).executable
      ).toBe("my-cool-game");
      expect(
        resolveBuildConfig(targetDir, LOVE_PACKAGE_DIR, {
          executable: "My_Game 2.0",
        }).executable
      ).toBe("my_game-2-0");
      expect(
        resolveBuildConfig(targetDir, LOVE_PACKAGE_DIR, { executable: "!!!" })
          .executable
      ).toBe("game");
      expect(
        resolveBuildConfig(targetDir, LOVE_PACKAGE_DIR, { name: "Super Game" })
          .executable
      ).toBe("super-game");
    } finally {
      rmSync(workDir, { recursive: true, force: true });
    }
  });

  it(
    "builds a real native SEA executable and runs it directly",
    () => {
      const workDir = mkdtempSync(join(tmpdir(), "lovejs-native-phase6-"));
      try {
        const gameDir = join(workDir, "native-game");
        const outDir = join(workDir, "dist-out");
        const iconPath = join(workDir, "icon.png");
        mkdirSync(gameDir, { recursive: true });

        writeFileSync(
          join(gameDir, "conf.ts"),
          `
          export function conf(t: any) {
            t.title = "NativeSeaTitle";
            t.window.width = 200;
            t.window.height = 120;
            t.window.vsync = 0;
          }
          `,
          "utf8"
        );
        writeFileSync(
          join(gameDir, "main.ts"),
          `
          import love from "love";

          export function load() {
            console.log(JSON.stringify({
              ok: true,
              fused: love.filesystem.isFused(),
              title: love.window.getTitle(),
            }));
            love.event.quit(0);
          }
          `,
          "utf8"
        );

        writeIconPng(iconPath, 128);

        execFileSync(
          process.execPath,
          [
            CLI_PATH,
            "build",
            gameDir,
            outDir,
            "--name",
            "Native Sea Test",
            "--executable",
            "native-sea-test",
            "--identifier",
            "com.lovejs.test",
            "--version",
            "2.3.4",
            "--icon",
            iconPath,
          ],
          {
            cwd: WORKSPACE_ROOT,
            encoding: "utf8",
            timeout: 60000,
          }
        );

        const target = `${process.platform}-${process.arch}`;
        const bundleDir = join(outDir, `native-sea-test-${target}`);
        let executablePath: string;

        if (process.platform === "darwin") {
          const appDir = join(bundleDir, "Native Sea Test.app");
          expect(existsSync(appDir)).toBe(true);

          const plist = readFileSync(
            join(appDir, "Contents", "Info.plist"),
            "utf8"
          );
          expect(plist).toContain("CFBundleName");
          expect(plist).toContain("Native Sea Test");
          expect(plist).toContain("com.lovejs.test");
          expect(plist).toContain("2.3.4");
          expect(plist).toContain("AppIcon");

          expect(existsSync(join(appDir, "Contents", "Resources", "AppIcon.icns"))).toBe(true);
          expect(
            existsSync(join(appDir, "Contents", "Resources", "app", "game.love"))
          ).toBe(true);
          executablePath = join(appDir, "Contents", "MacOS", "native-sea-test");
          expect(existsSync(executablePath)).toBe(true);
        } else if (process.platform === "linux") {
          executablePath = join(bundleDir, "native-sea-test");
          expect(existsSync(executablePath)).toBe(true);
          expect(existsSync(join(bundleDir, "native-sea-test.desktop"))).toBe(true);
          expect(existsSync(join(bundleDir, "icon.png"))).toBe(true);
          expect(existsSync(join(bundleDir, "resources", "game.love"))).toBe(true);
        } else if (process.platform === "win32") {
          executablePath = join(bundleDir, "native-sea-test.exe");
          expect(existsSync(executablePath)).toBe(true);
          expect(existsSync(join(bundleDir, "resources", "game.love"))).toBe(true);
        } else {
          throw new Error(`Unsupported test platform: ${process.platform}`);
        }

        const out = execFileSync(executablePath, [], {
          env: { ...process.env, ALSOFT_DRIVERS: "null" },
          encoding: "utf8",
          timeout: 20000,
        });
        const parsed = JSON.parse(out.trim().split("\n").pop()!);
        expect(parsed).toEqual({
          ok: true,
          fused: true,
          title: "NativeSeaTitle",
        });
      } finally {
        rmSync(workDir, { recursive: true, force: true });
      }
    },
    60000
  );
});
