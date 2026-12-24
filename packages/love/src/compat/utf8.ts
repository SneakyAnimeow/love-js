/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

// Lua 5.3 / LÖVE `utf8` compatibility module for love-js.
// Note: preserves 1-based byte-offset semantics matching Lua 5.3's utf8 library!

const encoder = new TextEncoder();
const decoder = new TextDecoder("utf-8", { fatal: true });

export const charpattern = "[\\x00-\\x7F\\xC2-\\xF4][\\x80-\\xBF]*";

function resolvePos(byteLen: number, pos: number): number {
  if (pos < 0) pos = byteLen + pos + 1;
  return pos;
}

function decodeCodepointAt(bytes: Uint8Array, offset: number): [number, number] | null {
  if (offset < 0 || offset >= bytes.length) return null;
  const b0 = bytes[offset];
  if (b0 < 0x80) return [b0, 1];
  if ((b0 & 0xe0) === 0xc0) {
    if (offset + 1 >= bytes.length) return null;
    const b1 = bytes[offset + 1];
    if ((b1 & 0xc0) !== 0x80) return null;
    const cp = ((b0 & 0x1f) << 6) | (b1 & 0x3f);
    if (cp < 0x80) return null; // overlong
    return [cp, 2];
  }
  if ((b0 & 0xf0) === 0xe0) {
    if (offset + 2 >= bytes.length) return null;
    const b1 = bytes[offset + 1];
    const b2 = bytes[offset + 2];
    if ((b1 & 0xc0) !== 0x80 || (b2 & 0xc0) !== 0x80) return null;
    const cp = ((b0 & 0x0f) << 12) | ((b1 & 0x3f) << 6) | (b2 & 0x3f);
    if (cp < 0x800 || (cp >= 0xd800 && cp <= 0xdfff)) return null;
    return [cp, 3];
  }
  if ((b0 & 0xf8) === 0xf0) {
    if (offset + 3 >= bytes.length) return null;
    const b1 = bytes[offset + 1];
    const b2 = bytes[offset + 2];
    const b3 = bytes[offset + 3];
    if ((b1 & 0xc0) !== 0x80 || (b2 & 0xc0) !== 0x80 || (b3 & 0xc0) !== 0x80) return null;
    const cp = ((b0 & 0x07) << 18) | ((b1 & 0x3f) << 12) | ((b2 & 0x3f) << 6) | (b3 & 0x3f);
    if (cp < 0x10000 || cp > 0x10ffff) return null;
    return [cp, 4];
  }
  return null;
}

export function char(...codepoints: number[]): string {
  for (let i = 0; i < codepoints.length; i++) {
    const cp = codepoints[i];
    if (!Number.isInteger(cp) || cp < 0 || cp > 0x10ffff) {
      throw new RangeError(`bad argument #${i + 1} to 'utf8.char' (value out of range)`);
    }
  }
  return String.fromCodePoint(...codepoints);
}

export function* codes(s: string): IterableIterator<[number, number]> {
  const bytes = encoder.encode(s);
  let i = 0;
  while (i < bytes.length) {
    const res = decodeCodepointAt(bytes, i);
    if (!res) throw new Error(`invalid UTF-8 code at byte ${i + 1}`);
    const [cp, width] = res;
    yield [i + 1, cp];
    i += width;
  }
}

export function codepoint(s: string, i = 1, j?: number): number[] {
  const bytes = encoder.encode(s);
  const start = resolvePos(bytes.length, i);
  const end = resolvePos(bytes.length, j ?? start);
  if (start < 1) throw new RangeError("out of range");
  if (end > bytes.length) throw new RangeError("out of range");
  if (start > end) return [];

  const result: number[] = [];
  let idx = start - 1;
  while (idx <= end - 1) {
    const res = decodeCodepointAt(bytes, idx);
    if (!res) throw new Error("invalid UTF-8 code");
    result.push(res[0]);
    idx += res[1];
  }
  return result;
}

export function len(s: string, i = 1, j = -1): number | [null, number] {
  const bytes = encoder.encode(s);
  const start = resolvePos(bytes.length, i);
  const end = resolvePos(bytes.length, j);
  if (start < 1 || start > bytes.length + 1) throw new RangeError("initial position out of string");
  if (end > bytes.length) throw new RangeError("final position out of string");

  let count = 0;
  let idx = start - 1;
  while (idx < end) {
    const res = decodeCodepointAt(bytes, idx);
    if (!res) return [null, idx + 1];
    count++;
    idx += res[1];
  }
  return count;
}

export function offset(s: string, n: number, i?: number): number | null {
  const bytes = encoder.encode(s);
  const defaultI = n >= 0 ? 1 : bytes.length + 1;
  let pos = resolvePos(bytes.length, i ?? defaultI) - 1;
  if (pos < 0 || pos > bytes.length) {
    throw new RangeError("position out of range");
  }

  if (n === 0) {
    while (pos > 0 && (bytes[pos] & 0xc0) === 0x80) pos--;
    return pos + 1;
  }

  if (pos < bytes.length && (bytes[pos] & 0xc0) === 0x80) {
    throw new Error("initial position is a continuation byte");
  }

  if (n < 0) {
    while (n < 0 && pos > 0) {
      do {
        pos--;
      } while (pos > 0 && (bytes[pos] & 0xc0) === 0x80);
      n++;
    }
  } else {
    n--;
    while (n > 0 && pos < bytes.length) {
      do {
        pos++;
      } while (pos < bytes.length && (bytes[pos] & 0xc0) === 0x80);
      n--;
    }
  }

  return n === 0 ? pos + 1 : null;
}

export const utf8 = {
  char,
  charpattern,
  codes,
  codepoint,
  len,
  offset,
};

export default utf8;
