/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

export interface LoveObject {
  type(): string;
  typeOf(name: string): boolean;
  release(): boolean;
}

export interface LoveData extends LoveObject {
  clone(): LoveData;
  getSize(): number;
  getString(): string;
  getBuffer(): ArrayBuffer;
  getFFIPointer?(): bigint | number;
  getPointer?(): bigint | number;
}

export type BinaryInput = string | Uint8Array | ArrayBufferView | ArrayBuffer | LoveData;
