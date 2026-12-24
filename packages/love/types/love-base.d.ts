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
