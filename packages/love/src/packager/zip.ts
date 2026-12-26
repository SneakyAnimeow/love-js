/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import {
  existsSync,
  mkdirSync,
  readFileSync,
  readdirSync,
  statSync,
  writeFileSync,
} from "node:fs";
import { dirname, join, relative, resolve, sep } from "node:path";
import { deflateRawSync } from "node:zlib";

const DEFAULT_EXCLUDES = new Set(["node_modules", ".git", ".DS_Store", "dist"]);

const CRC32_TABLE = new Uint32Array(256);
for (let n = 0; n < 256; n++) {
  let c = n;
  for (let k = 0; k < 8; k++) {
    c = (c & 1) !== 0 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
  }
  CRC32_TABLE[n] = c >>> 0;
}

function crc32(data: Buffer): number {
  let crc = 0xffffffff;
  for (let i = 0; i < data.length; i++) {
    crc = CRC32_TABLE[(crc ^ data[i]) & 0xff] ^ (crc >>> 8);
  }
  return (crc ^ 0xffffffff) >>> 0;
}

function normalizeExcludePrefix(raw: string): string {
  return raw
    .replace(/\\/g, "/")
    .replace(/^\.?\//, "")
    .replace(/\/+$/, "");
}

function isExcluded(
  relPosix: string,
  name: string,
  isDirectory: boolean,
  extraPrefixes: string[]
): boolean {
  if (DEFAULT_EXCLUDES.has(name)) {
    return true;
  }
  if (!isDirectory && name.toLowerCase().endsWith(".love")) {
    return true;
  }
  for (const extra of extraPrefixes) {
    const prefix = normalizeExcludePrefix(extra);
    if (!prefix) continue;
    if (name === prefix) return true;
    if (relPosix === prefix || relPosix.startsWith(prefix + "/")) {
      return true;
    }
  }
  return false;
}

interface FileEntry {
  abs: string;
  rel: string;
}

function collectFiles(srcDir: string, extraPrefixes: string[]): FileEntry[] {
  const files: FileEntry[] = [];

  const visit = (dir: string): void => {
    const entries = readdirSync(dir, { withFileTypes: true }).sort((a, b) =>
      a.name < b.name ? -1 : a.name > b.name ? 1 : 0
    );
    for (const entry of entries) {
      const abs = join(dir, entry.name);
      const rel = relative(srcDir, abs).split(sep).join("/");
      const isDirectory = entry.isDirectory();
      if (isExcluded(rel, entry.name, isDirectory, extraPrefixes)) {
        continue;
      }
      if (isDirectory) {
        visit(abs);
      } else if (entry.isFile()) {
        files.push({ abs, rel });
      }
    }
  };

  visit(srcDir);
  files.sort((a, b) => (a.rel < b.rel ? -1 : a.rel > b.rel ? 1 : 0));
  return files;
}

function toDosDateTime(date: Date): { dosTime: number; dosDate: number } {
  let year = date.getFullYear();
  let month = date.getMonth() + 1;
  let day = date.getDate();
  let hours = date.getHours();
  let minutes = date.getMinutes();
  let seconds = date.getSeconds();

  if (year < 1980) {
    year = 1980;
    month = 1;
    day = 1;
    hours = 0;
    minutes = 0;
    seconds = 0;
  }

  const dosTime = (hours << 11) | (minutes << 5) | (seconds >> 1);
  const dosDate = ((year - 1980) << 9) | (month << 5) | day;
  return { dosTime: dosTime & 0xffff, dosDate: dosDate & 0xffff };
}

export function createZipFromDirectory(
  srcDir: string,
  outZipPath: string,
  excludePrefixes: string[] = []
): string {
  const source = resolve(srcDir);
  if (!existsSync(source) || !statSync(source).isDirectory()) {
    throw new Error(`Source directory not found: ${source}`);
  }

  const files = collectFiles(source, excludePrefixes);

  const localParts: Buffer[] = [];
  const centralParts: Buffer[] = [];
  let offset = 0;

  for (const file of files) {
    const data = readFileSync(file.abs);
    const nameBytes = Buffer.from(file.rel, "utf8");
    const checksum = crc32(data);

    let method = 0;
    let payload = data;
    if (data.length > 0) {
      const compressed = deflateRawSync(data);
      if (compressed.length < data.length) {
        method = 8;
        payload = compressed;
      }
    }

    const { dosTime, dosDate } = toDosDateTime(statSync(file.abs).mtime);

    const localHeader = Buffer.alloc(30 + nameBytes.length);
    localHeader.writeUInt32LE(0x04034b50, 0);
    localHeader.writeUInt16LE(20, 4);
    localHeader.writeUInt16LE(0x0800, 6);
    localHeader.writeUInt16LE(method, 8);
    localHeader.writeUInt16LE(dosTime, 10);
    localHeader.writeUInt16LE(dosDate, 12);
    localHeader.writeUInt32LE(checksum, 14);
    localHeader.writeUInt32LE(payload.length, 18);
    localHeader.writeUInt32LE(data.length, 22);
    localHeader.writeUInt16LE(nameBytes.length, 26);
    localHeader.writeUInt16LE(0, 28);
    nameBytes.copy(localHeader, 30);

    localParts.push(localHeader, payload);

    const centralHeader = Buffer.alloc(46 + nameBytes.length);
    centralHeader.writeUInt32LE(0x02014b50, 0);
    centralHeader.writeUInt16LE(20, 4);
    centralHeader.writeUInt16LE(20, 6);
    centralHeader.writeUInt16LE(0x0800, 8);
    centralHeader.writeUInt16LE(method, 10);
    centralHeader.writeUInt16LE(dosTime, 12);
    centralHeader.writeUInt16LE(dosDate, 14);
    centralHeader.writeUInt32LE(checksum, 16);
    centralHeader.writeUInt32LE(payload.length, 20);
    centralHeader.writeUInt32LE(data.length, 24);
    centralHeader.writeUInt16LE(nameBytes.length, 28);
    centralHeader.writeUInt16LE(0, 30);
    centralHeader.writeUInt16LE(0, 32);
    centralHeader.writeUInt16LE(0, 34);
    centralHeader.writeUInt16LE(0, 36);
    centralHeader.writeUInt32LE(0, 38);
    centralHeader.writeUInt32LE(offset, 42);
    nameBytes.copy(centralHeader, 46);

    centralParts.push(centralHeader);
    offset += localHeader.length + payload.length;
  }

  if (files.length > 0xffff) {
    throw new Error(
      `Too many files to archive without ZIP64 support: ${files.length}`
    );
  }

  const centralDirectory = Buffer.concat(centralParts);
  const eocd = Buffer.alloc(22);
  eocd.writeUInt32LE(0x06054b50, 0);
  eocd.writeUInt16LE(0, 4);
  eocd.writeUInt16LE(0, 6);
  eocd.writeUInt16LE(files.length, 8);
  eocd.writeUInt16LE(files.length, 10);
  eocd.writeUInt32LE(centralDirectory.length, 12);
  eocd.writeUInt32LE(offset, 16);
  eocd.writeUInt16LE(0, 20);

  const destination = resolve(outZipPath);
  mkdirSync(dirname(destination), { recursive: true });
  writeFileSync(
    destination,
    Buffer.concat([...localParts, centralDirectory, eocd])
  );
  return destination;
}
