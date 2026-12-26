/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { readFileSync } from "node:fs";
import { extname } from "node:path";

export interface GeneratedIcons {
  icnsBuffer?: Buffer;
  icoBuffer?: Buffer;
  png512Buffer?: Buffer;
}

export function encodeIcoFromPngs(
  pngEntries: Array<{ size: number; png: Buffer }>
): Buffer {
  const count = pngEntries.length;
  const headerSize = 6 + count * 16;
  let dataOffset = headerSize;
  const totalSize =
    headerSize + pngEntries.reduce((sum, entry) => sum + entry.png.length, 0);

  const buffer = Buffer.alloc(totalSize);
  buffer.writeUInt16LE(0, 0); // reserved
  buffer.writeUInt16LE(1, 2); // type: icon
  buffer.writeUInt16LE(count, 4);

  let entryOffset = 6;
  for (const entry of pngEntries) {
    const dimension = entry.size >= 256 ? 0 : entry.size & 0xff;
    buffer.writeUInt8(dimension, entryOffset);
    buffer.writeUInt8(dimension, entryOffset + 1);
    buffer.writeUInt8(0, entryOffset + 2); // color palette count
    buffer.writeUInt8(0, entryOffset + 3); // reserved
    buffer.writeUInt16LE(1, entryOffset + 4); // color planes
    buffer.writeUInt16LE(32, entryOffset + 6); // bits per pixel
    buffer.writeUInt32LE(entry.png.length, entryOffset + 8); // bytes in resource
    buffer.writeUInt32LE(dataOffset, entryOffset + 12); // image offset
    entryOffset += 16;

    entry.png.copy(buffer, dataOffset);
    dataOffset += entry.png.length;
  }

  return buffer;
}

const ICNS_TYPES: Record<number, string> = {
  16: "icp4",
  32: "icp5",
  64: "icp6",
  128: "ic07",
  256: "ic08",
  512: "ic09",
  1024: "ic10",
};

export function encodeIcnsFromPngs(
  pngEntries: Array<{ size: number; png: Buffer }>
): Buffer {
  const chunks: Buffer[] = [];
  let totalSize = 8;

  for (const entry of pngEntries) {
    const osType = ICNS_TYPES[entry.size];
    if (!osType) continue;

    const chunkSize = 8 + entry.png.length;
    const header = Buffer.alloc(8);
    header.write(osType, 0, 4, "ascii");
    header.writeUInt32BE(chunkSize, 4);
    chunks.push(header, entry.png);
    totalSize += chunkSize;
  }

  const result = Buffer.alloc(totalSize);
  result.write("icns", 0, 4, "ascii");
  result.writeUInt32BE(totalSize, 4);
  let offset = 8;
  for (const chunk of chunks) {
    chunk.copy(result, offset);
    offset += chunk.length;
  }
  return result;
}

function clampByte(value: number): number {
  if (value <= 0) return 0;
  if (value >= 255) return 255;
  return Math.round(value);
}

export function resizeRgbaAreaAverage(
  src: Uint8Array,
  srcW: number,
  srcH: number,
  dstW: number,
  dstH: number
): Uint8Array {
  if (srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0) {
    return new Uint8Array(0);
  }

  const out = new Uint8Array(dstW * dstH * 4);
  const scaleX = srcW / dstW;
  const scaleY = srcH / dstH;

  for (let dy = 0; dy < dstH; dy++) {
    const sy0 = dy * scaleY;
    const sy1 = (dy + 1) * scaleY;
    const iy0 = Math.max(0, Math.floor(sy0));
    const iy1 = Math.min(srcH, Math.ceil(sy1));

    for (let dx = 0; dx < dstW; dx++) {
      const sx0 = dx * scaleX;
      const sx1 = (dx + 1) * scaleX;
      const ix0 = Math.max(0, Math.floor(sx0));
      const ix1 = Math.min(srcW, Math.ceil(sx1));

      let r = 0;
      let g = 0;
      let b = 0;
      let a = 0;
      let totalWeight = 0;

      for (let iy = iy0; iy < iy1; iy++) {
        const wy = Math.min(iy + 1, sy1) - Math.max(iy, sy0);
        if (wy <= 0) continue;

        for (let ix = ix0; ix < ix1; ix++) {
          const wx = Math.min(ix + 1, sx1) - Math.max(ix, sx0);
          if (wx <= 0) continue;

          const weight = wx * wy;
          const srcIndex = (iy * srcW + ix) * 4;
          r += src[srcIndex] * weight;
          g += src[srcIndex + 1] * weight;
          b += src[srcIndex + 2] * weight;
          a += src[srcIndex + 3] * weight;
          totalWeight += weight;
        }
      }

      const dstIndex = (dy * dstW + dx) * 4;
      if (totalWeight > 0) {
        out[dstIndex] = clampByte(r / totalWeight);
        out[dstIndex + 1] = clampByte(g / totalWeight);
        out[dstIndex + 2] = clampByte(b / totalWeight);
        out[dstIndex + 3] = clampByte(a / totalWeight);
      }
    }
  }

  return out;
}

function asUint8Array(value: ArrayBuffer | ArrayBufferView): Uint8Array {
  if (value instanceof ArrayBuffer) {
    return new Uint8Array(value);
  }
  return new Uint8Array(value.buffer, value.byteOffset, value.byteLength);
}

function readImageRgba(
  imgData: any
): { width: number; height: number; rgba: Uint8Array } {
  let width = 0;
  let height = 0;

  if (typeof imgData.getDimensions === "function") {
    const dims = imgData.getDimensions();
    width = dims[0];
    height = dims[1];
  } else {
    width = imgData.getWidth();
    height = imgData.getHeight();
  }

  if (typeof imgData.getBuffer === "function") {
    const buffer = imgData.getBuffer();
    if (buffer) {
      const view = asUint8Array(buffer);
      if (view.length === width * height * 4) {
        return { width, height, rgba: new Uint8Array(view) };
      }
    }
  }

  // Fallback for implementations where getBuffer() is unavailable:
  // LÖVE's getPixel returns normalized 0..1 color components.
  const rgba = new Uint8Array(width * height * 4);
  for (let y = 0; y < height; y++) {
    for (let x = 0; x < width; x++) {
      const pixel = imgData.getPixel(x, y);
      const maxChannel = Math.max(pixel[0], pixel[1], pixel[2], pixel[3]);
      const scale = maxChannel <= 1 ? 255 : 1;
      const index = (y * width + x) * 4;
      rgba[index] = clampByte(pixel[0] * scale);
      rgba[index + 1] = clampByte(pixel[1] * scale);
      rgba[index + 2] = clampByte(pixel[2] * scale);
      rgba[index + 3] = clampByte(pixel[3] * scale);
    }
  }
  return { width, height, rgba };
}

const ICON_SIZES = [16, 32, 48, 64, 128, 256, 512, 1024];

export function generateIcons(love: any, iconPath: string): GeneratedIcons {
  const ext = extname(iconPath).toLowerCase();

  if (ext === ".icns") {
    return { icnsBuffer: readFileSync(iconPath) };
  }
  if (ext === ".ico") {
    return { icoBuffer: readFileSync(iconPath) };
  }

  const dataModule = love.openModule("data") ?? love.data;
  const imageModule = love.openModule("image") ?? love.image;
  if (!dataModule || !imageModule) {
    throw new Error(
      "love.data and love.image modules are required to convert icon images"
    );
  }

  const fileBytes = readFileSync(iconPath);
  const byteData = dataModule.newByteData(fileBytes);
  const sourceImage = imageModule.newImageData(byteData);
  const { width, height, rgba } = readImageRgba(sourceImage);

  if (width <= 0 || height <= 0) {
    throw new Error(`Invalid icon image dimensions in ${iconPath}`);
  }

  const pngs = new Map<number, Buffer>();

  for (const size of ICON_SIZES) {
    const resizedRgba = resizeRgbaAreaAverage(rgba, width, height, size, size);
    const resizedImage = imageModule.newImageData(size, size);
    const target = asUint8Array(resizedImage.getBuffer());
    if (target.length < resizedRgba.length) {
      throw new Error(
        `Unexpected ImageData buffer size for ${size}x${size} icon`
      );
    }
    target.set(resizedRgba);

    const encoded = resizedImage.encode("png");
    const encodedView = asUint8Array(encoded.getBuffer());
    pngs.set(size, Buffer.from(encodedView));
  }

  const entries = ICON_SIZES.map((size) => ({
    size,
    png: pngs.get(size) as Buffer,
  }));
  const icoEntries = entries.filter((entry) => entry.size <= 256);

  return {
    icnsBuffer: encodeIcnsFromPngs(entries),
    icoBuffer: encodeIcoFromPngs(icoEntries),
    png512Buffer: pngs.get(512),
  };
}
