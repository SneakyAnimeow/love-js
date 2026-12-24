/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

/// <reference lib="es2020" />

import type { BinaryInput, LoveData, LoveObject } from "./love-base.js";
import type { File, FileData, Source, VideoStream } from "./love-core-extra.js";

// ---------------------------------------------------------------------------
// Shared helper types
// ---------------------------------------------------------------------------

/** A 2D point / vector returned as a tuple. */
export type Vector2 = [number, number];

/** A 3-component color. */
export type RGB = [number, number, number];

/** A 4-component color. */
export type RGBA = [number, number, number, number];

/** Explicit 4x4 matrix tuple (16 numbers). */
export type Matrix4 = [
  number, number, number, number,
  number, number, number, number,
  number, number, number, number,
  number, number, number, number
];

/** Color accepted by graphics/math APIs (RGB or RGBA table). */
export type ColorInput =
  | readonly [number, number, number]
  | readonly [number, number, number, number];

/** Alternating [color, string, color, string, ...] input or a plain string. */
export type ColoredString = readonly [color: ColorInput, text: string];
export type ColoredStringInput = string | ReadonlyArray<ColorInput | readonly number[] | string>;

/** Flat or nested vertex coordinate input. */
export type VerticesInput = readonly number[] | Float32Array;

/** Binary data input that is not a love::Data object (string excluded). */
export type BinaryDataInput = ArrayBuffer | ArrayBufferView | LoveData;

/** Generic triangle returned by love.math.triangulate. */
export type Triangle = [number, number, number, number, number, number];

// ---------------------------------------------------------------------------
// love.data
// ---------------------------------------------------------------------------

export type ContainerType = "data" | "string";
export type CompressFormat = "lz4" | "zlib" | "gzip" | "deflate";
export type EncodeFormat = "base64" | "hex";
export type HashFunction = "md5" | "sha1" | "sha224" | "sha256" | "sha384" | "sha512";

/** Base class for all love::Data wrappers (see LoveData in love-base.d.ts). */

export interface ByteData extends LoveData {
  clone(): ByteData;
}

/** A view into another love::Data object. */
export interface DataView extends LoveData {
  clone(): DataView;
}

export interface CompressedData extends LoveData {
  getFormat(): CompressFormat;
  clone(): CompressedData;
}

export interface LoveDataModule {
  // Constructors
  newByteData(size: number): ByteData;
  newByteData(data: LoveData, offset?: number, size?: number): ByteData;
  newByteData(data: Exclude<BinaryInput, LoveData>): ByteData;

  newDataView(data: LoveData, offset: number, size: number): DataView;

  // Compression
  compress(container: "data", format: CompressFormat, data: BinaryInput, level?: number): ByteData;
  compress(container: "string", format: CompressFormat, data: BinaryInput, level?: number): string;
  compress(container: ContainerType, format: CompressFormat, data: BinaryInput, level?: number): ByteData | string;

  decompress(container: "data", compressed: CompressedData): ByteData;
  decompress(container: "string", compressed: CompressedData): string;
  decompress(container: "data", format: CompressFormat, data: BinaryInput): ByteData;
  decompress(container: "string", format: CompressFormat, data: BinaryInput): string;
  decompress(container: ContainerType, compressed: CompressedData): ByteData | string;
  decompress(container: ContainerType, format: CompressFormat, data: BinaryInput): ByteData | string;

  // Encoding / decoding
  encode(container: "data", format: EncodeFormat, data: BinaryInput, linelength?: number): ByteData;
  encode(container: "string", format: EncodeFormat, data: BinaryInput, linelength?: number): string;
  encode(container: ContainerType, format: EncodeFormat, data: BinaryInput, linelength?: number): ByteData | string;

  decode(container: "data", format: EncodeFormat, data: BinaryInput): ByteData;
  decode(container: "string", format: EncodeFormat, data: BinaryInput): string;
  decode(container: ContainerType, format: EncodeFormat, data: BinaryInput): ByteData | string;

  // Hashing (returns raw bytes; in Node this is a Buffer, which extends Uint8Array)
  hash(hashfunction: HashFunction, data: BinaryInput): Uint8Array;

  // Packing
  pack(container: "data", format: string, ...values: Array<number | string>): ByteData;
  pack(container: "string", format: string, ...values: Array<number | string>): string;
  pack(container: ContainerType, format: string, ...values: Array<number | string>): ByteData | string;

  /** Returns unpacked values followed by the next 1-based position. */
  unpack(format: string, data: BinaryInput, pos?: number): Array<number | string>;
  getPackedSize(format: string): number;
}

// ---------------------------------------------------------------------------
// love.math
// ---------------------------------------------------------------------------

export type MatrixLayout = "row" | "column";

export type Matrix4Input =
  | Matrix4
  | readonly number[]
  | ReadonlyArray<ReadonlyArray<number>>;

export interface RandomGenerator extends LoveObject {
  random(): number;
  random(max: number): number;
  random(min: number, max: number): number;
  randomNormal(stddev?: number, mean?: number): number;
  setSeed(seed: number): void;
  setSeed(low: number, high: number): void;
  getSeed(): [number, number];
  setState(state: string): void;
  getState(): string;
}

export interface BezierCurve extends LoveObject {
  getDegree(): number;
  getDerivative(): BezierCurve;
  getControlPoint(index: number): Vector2;
  setControlPoint(index: number, x: number, y: number): void;
  insertControlPoint(x: number, y: number, index?: number): void;
  removeControlPoint(index: number): void;
  getControlPointCount(): number;
  translate(dx: number, dy: number): void;
  rotate(phi: number, ox?: number, oy?: number): void;
  scale(s: number, ox?: number, oy?: number): void;
  evaluate(t: number): Vector2;
  getSegment(t1: number, t2: number): BezierCurve;
  /** Returns a flat array [x1, y1, x2, y2, ...]. */
  render(accuracy?: number): number[];
  /** Returns a flat array [x1, y1, x2, y2, ...]. */
  renderSegment(start: number, end: number, accuracy?: number): number[];
}

export interface Transform extends LoveObject {
  clone(): Transform;
  inverse(): Transform;
  apply(other: Transform): this;
  isAffine2DTransform(): boolean;
  getMatrix(): Matrix4;
  setMatrix(matrix: Matrix4Input): this;
  setMatrix(layout: MatrixLayout, matrix: Matrix4Input): this;
  setMatrix(...elements: Matrix4): this;
  setMatrix(layout: MatrixLayout, ...elements: Matrix4): this;
  setTransformation(
    x?: number,
    y?: number,
    a?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): this;
  reset(): this;
  translate(dx: number, dy: number): this;
  rotate(angle: number): this;
  scale(sx: number, sy?: number): this;
  shear(kx: number, ky: number): this;
  transformPoint(x: number, y: number): Vector2;
  inverseTransformPoint(x: number, y: number): Vector2;
}

export type BezierVertices = readonly number[] | ReadonlyArray<readonly number[]>;

export type GammaColor1 = readonly [number];
export type GammaColor2 = readonly [number, number];
export type GammaColor3 = readonly [number, number, number];
export type GammaColor4 = readonly [number, number, number, number];

export interface LoveMathModule {
  newRandomGenerator(): RandomGenerator;
  newRandomGenerator(seed: number): RandomGenerator;
  newRandomGenerator(low: number, high: number): RandomGenerator;

  newBezierCurve(vertices: BezierVertices): BezierCurve;
  newBezierCurve(...coordinates: number[]): BezierCurve;

  newTransform(): Transform;
  newTransform(
    x: number,
    y: number,
    a?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): Transform;

  random(): number;
  random(max: number): number;
  random(min: number, max: number): number;
  randomNormal(stddev?: number, mean?: number): number;

  setRandomSeed(seed: number): void;
  setRandomSeed(low: number, high: number): void;
  getRandomSeed(): [number, number];
  setRandomState(state: string): void;
  getRandomState(): string;

  noise(x: number): number;
  noise(x: number, y: number): number;
  noise(x: number, y: number, z: number): number;
  noise(x: number, y: number, z: number, w: number): number;

  triangulate(vertices: BezierVertices): Triangle[];
  triangulate(...coordinates: number[]): Triangle[];

  isConvex(vertices: BezierVertices): boolean;
  isConvex(...coordinates: number[]): boolean;

  // Gamma conversion (component count determines return shape)
  gammaToLinear(color: GammaColor1): number;
  gammaToLinear(r: number): number;
  gammaToLinear(color: GammaColor2): [number, number];
  gammaToLinear(r: number, g: number): [number, number];
  gammaToLinear(color: GammaColor3): [number, number, number];
  gammaToLinear(r: number, g: number, b: number): [number, number, number];
  gammaToLinear(color: GammaColor4): [number, number, number, number];
  gammaToLinear(r: number, g: number, b: number, a: number): [number, number, number, number];
  gammaToLinear(color: readonly number[]): number | [number, number] | [number, number, number] | [number, number, number, number];

  linearToGamma(color: GammaColor1): number;
  linearToGamma(r: number): number;
  linearToGamma(color: GammaColor2): [number, number];
  linearToGamma(r: number, g: number): [number, number];
  linearToGamma(color: GammaColor3): [number, number, number];
  linearToGamma(r: number, g: number, b: number): [number, number, number];
  linearToGamma(color: GammaColor4): [number, number, number, number];
  linearToGamma(r: number, g: number, b: number, a: number): [number, number, number, number];
  linearToGamma(color: readonly number[]): number | [number, number] | [number, number, number] | [number, number, number, number];

  // Color byte conversion
  colorToBytes(r: number, g: number, b: number): [number, number, number];
  colorToBytes(r: number, g: number, b: number, a: number): [number, number, number, number];
  colorToBytes(rgb: readonly [number, number, number]): [number, number, number];
  colorToBytes(rgba: readonly [number, number, number, number]): [number, number, number, number];
  colorToBytes(color: readonly number[]): [number, number, number] | [number, number, number, number];

  colorFromBytes(r: number, g: number, b: number): [number, number, number];
  colorFromBytes(r: number, g: number, b: number, a: number): [number, number, number, number];
  colorFromBytes(rgb: readonly [number, number, number]): [number, number, number];
  colorFromBytes(rgba: readonly [number, number, number, number]): [number, number, number, number];
  colorFromBytes(color: readonly number[]): [number, number, number] | [number, number, number, number];
}

// ---------------------------------------------------------------------------
// Pixel formats and love.image
// ---------------------------------------------------------------------------

export type PixelFormat =
  | "unknown"
  | "normal"
  | "hdr"
  | "r8"
  | "rg8"
  | "rgba8"
  | "srgba8"
  | "r16"
  | "rg16"
  | "rgba16"
  | "r16f"
  | "rg16f"
  | "rgba16f"
  | "r32f"
  | "rg32f"
  | "rgba32f"
  | "la8"
  | "rgba4"
  | "rgb5a1"
  | "rgb565"
  | "rgb10a2"
  | "rg11b10f"
  | "stencil8"
  | "depth16"
  | "depth24"
  | "depth32f"
  | "depth24stencil8"
  | "depth32fstencil8"
  | "DXT1"
  | "DXT3"
  | "DXT5"
  | "BC4"
  | "BC4s"
  | "BC5"
  | "BC5s"
  | "BC6h"
  | "BC6hs"
  | "BC7"
  | "PVR1rgb2"
  | "PVR1rgb4"
  | "PVR1rgba2"
  | "PVR1rgba4"
  | "ETC1"
  | "ETC2rgb"
  | "ETC2rgba"
  | "ETC2rgba1"
  | "EACr"
  | "EACrs"
  | "EACrg"
  | "EACrgs"
  | "ASTC4x4"
  | "ASTC5x4"
  | "ASTC5x5"
  | "ASTC6x5"
  | "ASTC6x6"
  | "ASTC8x5"
  | "ASTC8x6"
  | "ASTC8x8"
  | "ASTC10x5"
  | "ASTC10x6"
  | "ASTC10x8"
  | "ASTC10x10"
  | "ASTC12x10"
  | "ASTC12x12";

export type EncodedImageFormat = "tga" | "png";

export interface ImageData extends LoveData {
  clone(): ImageData;
  getWidth(): number;
  getHeight(): number;
  getDimensions(): [number, number];
  getFormat(): PixelFormat;
  getPixel(x: number, y: number): [number, number, number, number];
  setPixel(x: number, y: number, color: readonly number[]): void;
  setPixel(x: number, y: number, r: number, ...components: number[]): void;
  mapPixel(
    callback: (x: number, y: number, r: number, g: number, b: number, a: number) => readonly number[],
    ix?: number,
    iy?: number,
    iw?: number,
    ih?: number
  ): void;
  paste(source: ImageData, dx: number, dy: number, sx?: number, sy?: number, sw?: number, sh?: number): void;
  encode(format: EncodedImageFormat, filename?: string): FileData;
}

export interface CompressedImageData extends LoveData {
  clone(): CompressedImageData;
  /** Mipmap levels are 1-based. */
  getWidth(miplevel?: number): number;
  /** Mipmap levels are 1-based. */
  getHeight(miplevel?: number): number;
  /** Mipmap levels are 1-based. */
  getDimensions(miplevel?: number): [number, number];
  getMipmapCount(): number;
  getFormat(): PixelFormat;
}

export interface LoveImageModule {
  newImageData(data: string | LoveData): ImageData;
  newImageData(width: number, height: number, format?: PixelFormat, rawData?: BinaryInput): ImageData;
  newCompressedData(data: string | LoveData): CompressedImageData;
  isCompressed(data: string | LoveData): boolean;
}

// ---------------------------------------------------------------------------
// love.font
// ---------------------------------------------------------------------------

export type Hinting = "normal" | "light" | "mono" | "none";

export interface GlyphData extends LoveData {
  clone(): GlyphData;
  getWidth(): number;
  getHeight(): number;
  getDimensions(): [number, number];
  getGlyph(): number;
  getGlyphString(): string;
  getAdvance(): number;
  getBearing(): [number, number];
  getBoundingBox(): [number, number, number, number];
  getFormat(): PixelFormat;
}

export interface Rasterizer extends LoveObject {
  getHeight(): number;
  getAdvance(): number;
  getAscent(): number;
  getDescent(): number;
  getLineHeight(): number;
  getGlyphData(glyph: string | number): GlyphData;
  getGlyphCount(): number;
  hasGlyphs(glyph: string | number, ...glyphs: Array<string | number>): boolean;
  getKerning(left: string, right: string): number;
  getKerning(left: number, right: number): number;
  getDPIScale(): number;
}

export interface LoveFontModule {
  newRasterizer(size?: number, hinting?: Hinting): Rasterizer;
  newRasterizer(data: string | LoveData, size?: number, hinting?: Hinting, dpiscale?: number): Rasterizer;

  newTrueTypeRasterizer(size?: number, hinting?: Hinting, dpiscale?: number): Rasterizer;
  newTrueTypeRasterizer(data: string | LoveData, size?: number, hinting?: Hinting, dpiscale?: number): Rasterizer;

  newBMFontRasterizer(
    data: string | LoveData,
    images?: string | LoveData | ReadonlyArray<string | LoveData>,
    dpiscale?: number
  ): Rasterizer;

  newImageRasterizer(image: string | LoveData, glyphs: string, extraspacing?: number, dpiscale?: number): Rasterizer;

  newGlyphData(rasterizer: Rasterizer, glyph: string | number): GlyphData;
}

// ---------------------------------------------------------------------------
// love.window
// ---------------------------------------------------------------------------

export type FullscreenType = "exclusive" | "desktop";
export type MessageBoxType = "info" | "warning" | "error";

export interface WindowSettings {
  fullscreen: boolean;
  fullscreentype: FullscreenType;
  vsync: number;
  msaa: number;
  stencil: boolean;
  depth: number;
  resizable: boolean;
  minwidth: number;
  minheight: number;
  borderless: boolean;
  centered: boolean;
  display: number;
  highdpi: boolean;
  usedpiscale: boolean;
  refreshrate: number;
  x: number;
  y: number;
}

export type WindowSettingsInput = Partial<Omit<WindowSettings, "vsync" | "stencil" | "depth">> & {
  vsync?: boolean | number;
  stencil?: boolean | number;
  depth?: boolean | number;
};

export interface FullscreenMode {
  width: number;
  height: number;
}

export interface LoveWindowModule {
  setMode(width: number, height: number, settings?: WindowSettingsInput): boolean;
  updateMode(width: number, height: number, settings?: WindowSettingsInput): boolean;
  getMode(): [number, number, WindowSettings];
  close(): void;
  isOpen(): boolean;

  setTitle(title: string): void;
  getTitle(): string;

  setIcon(icon: ImageData): boolean;
  getIcon(): ImageData | null;

  setFullscreen(fullscreen: boolean, fstype?: FullscreenType): boolean;
  getFullscreen(): [boolean, FullscreenType];

  setVSync(vsync: boolean | number): void;
  getVSync(): number;

  getDisplayCount(): number;
  getDisplayName(display?: number): string;
  getDesktopDimensions(display?: number): [number, number];
  getFullscreenModes(display?: number): FullscreenMode[];

  setPosition(x: number, y: number, display?: number): void;
  getPosition(): [number, number, number];
  getSafeArea(): [number, number, number, number];
  getDPIScale(): number;

  toPixels(x: number): number;
  toPixels(x: number, y: number): [number, number];
  fromPixels(px: number): number;
  fromPixels(px: number, py: number): [number, number];

  hasFocus(): boolean;
  hasMouseFocus(): boolean;
  isVisible(): boolean;

  minimize(): void;
  maximize(): void;
  restore(): void;
  isMaximized(): boolean;
  isMinimized(): boolean;

  setDisplaySleepEnabled(enabled: boolean): void;
  isDisplaySleepEnabled(): boolean;
  requestAttention(continuous?: boolean): void;

  showMessageBox(title: string, message: string, type?: MessageBoxType, attachToWindow?: boolean): boolean;
  showMessageBox(
    title: string,
    message: string,
    buttons: readonly string[],
    type?: MessageBoxType,
    attachToWindow?: boolean
  ): number;
}

// ---------------------------------------------------------------------------
// love.graphics types
// ---------------------------------------------------------------------------

export type DrawMode = "line" | "fill";
export type ArcMode = "open" | "closed" | "pie";
export type BlendMode =
  | "alpha"
  | "add"
  | "subtract"
  | "multiply"
  | "lighten"
  | "darken"
  | "screen"
  | "replace"
  | "none";
export type BlendAlphaMode = "alphamultiply" | "premultiplied";
export type StackType = "all" | "transform";
export type LineStyle = "smooth" | "rough";
export type LineJoin = "none" | "miter" | "bevel";
export type AlignMode = "left" | "right" | "center" | "justify";
export type CompareMode = "less" | "lequal" | "equal" | "gequal" | "greater" | "notequal" | "always" | "never";
export type StencilAction = "replace" | "increment" | "decrement" | "incrementwrap" | "decrementwrap" | "invert";

export type TextureType = "2d" | "volume" | "array" | "cube";
export type FilterMode = "linear" | "nearest" | "none";
export type WrapMode = "clamp" | "clampzero" | "repeat" | "mirroredrepeat";
export type CanvasMipmapMode = "none" | "manual" | "auto";

export type VertexUsage = "stream" | "dynamic" | "static";
export type MeshDrawMode = "fan" | "strip" | "triangles" | "points";
export type VertexDataType = "byte" | "unorm16" | "float";
export type AttributeStep = "pervertex" | "perinstance";
export type IndexDataType = "uint16" | "uint32";
export type CullMode = "none" | "back" | "front";
export type Winding = "cw" | "ccw";

export type ParticleDistribution =
  | "none"
  | "uniform"
  | "normal"
  | "ellipse"
  | "borderellipse"
  | "borderrectangle";
export type InsertMode = "top" | "bottom" | "random";

export type ShaderLanguage = "glsl1" | "essl1" | "glsl3" | "essl3";

/**
 * Description of an attached Mesh vertex attribute format.
 * Runtime accepts either a table with name/type/components or a [name, type, components] array.
 */
export interface VertexAttributeFormat {
  name: string;
  type?: VertexDataType;
  components?: number;
}

export type VertexAttributeFormatInput =
  | VertexAttributeFormat
  | readonly [name: string, type?: VertexDataType, components?: number];

export interface ImageSettings {
  mipmaps?: boolean | number;
  linear?: boolean | number;
  dpiScale?: number;
  dpiscale?: number;
}

export interface CanvasSettings {
  width?: number;
  height?: number;
  layers?: number;
  mipmaps?: CanvasMipmapMode | boolean;
  format?: PixelFormat;
  type?: TextureType;
  dpiscale?: number;
  dpiScale?: number;
  msaa?: number;
  readable?: boolean;
}

export interface GraphicsStats {
  drawcalls: number;
  drawcallsbatched: number;
  canvasswitches: number;
  shaderswitches: number;
  canvases: number;
  images: number;
  fonts: number;
  texturememory: number;
}

export interface GraphicsSystemLimits {
  pointsize: number;
  texturesize: number;
  texturelayers: number;
  volumetexturesize: number;
  cubetexturesize: number;
  multicanvas: number;
  canvasmsaa: number;
  anisotropy: number;
}

export interface GraphicsSupported {
  multicanvasformats: boolean;
  clampzero: boolean;
  lighten: boolean;
  fullnpot: boolean;
  pixelshaderhighp: boolean;
  shaderderivatives: boolean;
  glsl3: boolean;
  instancing: boolean;
}

export interface ShaderStageCode {
  vertex: string;
  pixel: string;
  videopixel: string;
  arraypixel: string;
}

export type ShaderCodeSet = Partial<Record<ShaderLanguage, ShaderStageCode>>;

export type ShaderUniformValue =
  | number
  | boolean
  | string
  | Transform
  | Texture
  | LoveData
  | readonly unknown[];

export type StandardVertex = readonly [
  x: number,
  y: number,
  s?: number,
  t?: number,
  r?: number,
  g?: number,
  b?: number,
  a?: number
];

export type ColoredPoint = readonly [
  x: number,
  y: number,
  r?: number,
  g?: number,
  b?: number,
  a?: number
];

// ---------------------------------------------------------------------------
// love.graphics classes
// ---------------------------------------------------------------------------

export interface Drawable extends LoveObject {}

export interface Texture extends Drawable {
  getTextureType(): TextureType;
  /** Mipmap levels are 1-based. */
  getWidth(mipmap?: number): number;
  /** Mipmap levels are 1-based. */
  getHeight(mipmap?: number): number;
  /** Mipmap levels are 1-based. */
  getDimensions(mipmap?: number): [number, number];
  /** Mipmap levels are 1-based. */
  getPixelWidth(mipmap?: number): number;
  /** Mipmap levels are 1-based. */
  getPixelHeight(mipmap?: number): number;
  /** Mipmap levels are 1-based. */
  getPixelDimensions(mipmap?: number): [number, number];
  getDPIScale(): number;
  /** Mipmap levels are 1-based. */
  getDepth(mipmap?: number): number;
  getLayerCount(): number;
  getMipmapCount(): number;
  getFormat(): PixelFormat;

  setFilter(min: FilterMode, mag?: FilterMode, anisotropy?: number): void;
  getFilter(): [FilterMode, FilterMode, number];
  setMipmapFilter(mode?: FilterMode | null, sharpness?: number): void;
  getMipmapFilter(): [FilterMode | null, number];
  setWrap(horizontal: WrapMode, vertical?: WrapMode, depth?: WrapMode): boolean;
  getWrap(): [WrapMode, WrapMode, WrapMode];
  setDepthSampleMode(mode?: CompareMode | null): void;
  getDepthSampleMode(): CompareMode | null;
  isReadable(): boolean;
}

export interface Image extends Texture {
  replacePixels(
    data: ImageData,
    slice?: number,
    mipmap?: number,
    x?: number,
    y?: number,
    reloadmipmaps?: boolean
  ): void;
  isCompressed(): boolean;
  isFormatLinear(): boolean;
}

export interface Canvas extends Texture {
  newImageData(
    slice?: number,
    mipmap?: number,
    x?: number,
    y?: number,
    w?: number,
    h?: number
  ): ImageData;
  renderTo(callback: () => void): void;
  getMSAA(): number;
  getMipmapMode(): CanvasMipmapMode;
  generateMipmaps(): void;
}

export interface Quad extends LoveObject {
  setViewport(x: number, y: number, w: number, h: number): void;
  setViewport(x: number, y: number, w: number, h: number, sw: number, sh: number): void;
  getViewport(): [number, number, number, number];
  getTextureDimensions(): [number, number];
}

export interface Font extends LoveObject {
  getHeight(): number;
  getWidth(text: string): number;
  getWrap(text: ColoredStringInput, wrap: number): [number, string[]];
  setLineHeight(height: number): void;
  getLineHeight(): number;
  setFilter(min: FilterMode, mag?: FilterMode, anisotropy?: number): void;
  getFilter(): [FilterMode, FilterMode, number];
  getAscent(): number;
  getDescent(): number;
  getBaseline(): number;
  hasGlyphs(glyph: string | number, ...glyphs: Array<string | number>): boolean;
  getKerning(left: string, right: string): number;
  getKerning(left: number, right: number): number;
  setFallbacks(...fallbacks: Font[]): void;
  getDPIScale(): number;
}

export interface Text extends Drawable {
  set(text: ColoredStringInput): void;
  setf(text: ColoredStringInput, wrap: number, align: AlignMode): void;
  add(text: ColoredStringInput, transform?: Transform): number;
  add(
    text: ColoredStringInput,
    x?: number,
    y?: number,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): number;
  addf(text: ColoredStringInput, wrap: number, align: AlignMode, transform?: Transform): number;
  addf(
    text: ColoredStringInput,
    wrap: number,
    align: AlignMode,
    x?: number,
    y?: number,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): number;
  clear(): void;
  setFont(font: Font): void;
  getFont(): Font;
  /** 1-based line index. */
  getWidth(index?: number): number;
  /** 1-based line index. */
  getHeight(index?: number): number;
  /** 1-based line index. */
  getDimensions(index?: number): [number, number];
}

export interface Shader extends LoveObject {
  hasUniform(name: string): boolean;
  getWarnings(): string;
  send(name: string, ...values: ShaderUniformValue[]): void;
  sendColor(name: string, ...colors: ColorInput[]): void;
  sendColor(name: string, data: LoveData, offset?: number, size?: number): void;
}

export interface SpriteBatch extends Drawable {
  add(quad: Quad, transform?: Transform): number;
  add(
    quad: Quad,
    x?: number,
    y?: number,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): number;
  add(transform?: Transform): number;
  add(
    x?: number,
    y?: number,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): number;

  set(index: number, quad: Quad, transform?: Transform): void;
  set(
    index: number,
    quad: Quad,
    x?: number,
    y?: number,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): void;
  set(index: number, transform?: Transform): void;
  set(
    index: number,
    x?: number,
    y?: number,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): void;

  clear(): void;
  flush(): void;
  setTexture(texture: Texture): void;
  getTexture(): Texture | null;
  setColor(color: ColorInput): void;
  setColor(r: number, g: number, b: number, a?: number): void;
  setColor(): void;
  getColor(): [number, number, number, number] | null;
  getCount(): number;
  getBufferSize(): number;
  setBufferSize(size: number): void;
  setDrawRange(): void;
  setDrawRange(start: number, count: number): void;
  getDrawRange(): [number, number] | null;
  attachAttribute(name: string, mesh: Mesh): void;
}

export interface Mesh extends Drawable {
  setVertices(vertices: ReadonlyArray<readonly number[]>, start?: number, count?: number): void;
  setVertices(data: BinaryDataInput, start?: number, count?: number): void;

  setVertex(index: number, vertex: readonly number[]): void;
  setVertex(index: number, ...components: number[]): void;
  getVertex(index: number): number[];

  setVertexAttribute(vertexIndex: number, attributeIndex: number, value: readonly number[]): void;
  setVertexAttribute(vertexIndex: number, attributeIndex: number, ...components: number[]): void;
  getVertexAttribute(vertexIndex: number, attributeIndex: number): number[];

  getVertexCount(): number;
  getVertexFormat(): Array<[name: string, type: VertexDataType, components: number]>;

  setVertexMap(): void;
  setVertexMap(vertexmap: readonly number[]): void;
  setVertexMap(...indices: number[]): void;
  setVertexMap(data: BinaryDataInput, indexType: IndexDataType, indexCount?: number): void;
  getVertexMap(): number[] | null;

  setTexture(texture?: Texture | null): void;
  getTexture(): Texture | null;

  setDrawMode(mode: MeshDrawMode): void;
  getDrawMode(): MeshDrawMode;

  setDrawRange(): void;
  setDrawRange(start: number, count: number): void;
  getDrawRange(): [number, number] | null;

  attachAttribute(name: string, mesh: Mesh, step?: AttributeStep, attachname?: string): void;
  detachAttribute(name: string): boolean;
  isAttributeEnabled(name: string): boolean;
  setAttributeEnabled(name: string, enabled: boolean): void;
  flush(): void;
}

export interface ParticleSystem extends Drawable {
  clone(): ParticleSystem;
  start(): void;
  stop(): void;
  pause(): void;
  reset(): void;
  emit(num: number): void;
  update(dt: number): void;

  setTexture(texture: Texture): void;
  getTexture(): Texture | null;

  setBufferSize(size: number): void;
  getBufferSize(): number;
  setEmissionRate(rate: number): void;
  getEmissionRate(): number;
  setEmitterLifetime(life: number): void;
  getEmitterLifetime(): number;

  setParticleLifetime(min: number, max?: number): void;
  getParticleLifetime(): [number, number];

  setPosition(x: number, y: number): void;
  getPosition(): Vector2;
  moveTo(x: number, y: number): void;

  setEmissionArea(): void;
  setEmissionArea(distribution: "none"): void;
  setEmissionArea(
    distribution: Exclude<ParticleDistribution, "none">,
    x: number,
    y: number,
    angle?: number,
    directionRelativeToCenter?: boolean
  ): void;
  setEmissionArea(
    distribution: ParticleDistribution,
    x?: number,
    y?: number,
    angle?: number,
    directionRelativeToCenter?: boolean
  ): void;
  getEmissionArea(): [ParticleDistribution, number, number, number, boolean];

  setDirection(direction: number): void;
  getDirection(): number;
  setSpread(spread: number): void;
  getSpread(): number;

  setSpeed(min: number, max?: number): void;
  getSpeed(): [number, number];

  setLinearAcceleration(xmin: number, ymin: number, xmax?: number, ymax?: number): void;
  getLinearAcceleration(): [number, number, number, number];

  setRadialAcceleration(min: number, max?: number): void;
  getRadialAcceleration(): [number, number];

  setTangentialAcceleration(min: number, max?: number): void;
  getTangentialAcceleration(): [number, number];

  setLinearDamping(min: number, max?: number): void;
  getLinearDamping(): [number, number];

  setSizes(sizes: readonly number[]): void;
  setSizes(size: number, ...sizes: number[]): void;
  getSizes(): number[];

  setSizeVariation(variation: number): void;
  getSizeVariation(): number;

  setRotation(min: number, max?: number): void;
  getRotation(): [number, number];

  setSpin(start: number, end?: number): void;
  getSpin(): [number, number];
  setSpinVariation(variation: number): void;
  getSpinVariation(): number;

  setOffset(x: number, y: number): void;
  getOffset(): Vector2;

  setColors(colors: readonly ColorInput[]): void;
  setColors(color: ColorInput): void;
  setColors(...colors: ColorInput[]): void;
  setColors(r: number, ...components: number[]): void;
  getColors(): Array<[number, number, number, number]>;

  setQuads(): void;
  setQuads(quads: readonly Quad[]): void;
  setQuads(...quads: Quad[]): void;
  getQuads(): Quad[];

  setRelativeRotation(enable: boolean): void;
  hasRelativeRotation(): boolean;

  setInsertMode(mode: InsertMode): void;
  getInsertMode(): InsertMode;

  getCount(): number;
  isActive(): boolean;
  isPaused(): boolean;
  isStopped(): boolean;
}

// ---------------------------------------------------------------------------
// love.graphics classes from love.video (minimal cross-module types)
// ---------------------------------------------------------------------------

export interface Video extends Drawable {
  getStream(): VideoStream;
  getSource(): Source | null;
  _setSource(source?: Source | null): void;
  setSource(source?: Source | null): void;
  play(): void;
  pause(): void;
  seek(offset: number): void;
  rewind(): void;
  tell(): number;
  isPlaying(): boolean;
  getWidth(): number;
  getHeight(): number;
  getDimensions(): [number, number];
  getPixelWidth(): number;
  getPixelHeight(): number;
  getPixelDimensions(): [number, number];
  setFilter(min: FilterMode, mag?: FilterMode, anisotropy?: number): void;
  getFilter(): [FilterMode, FilterMode, number];
  getDPIScale(): number;
}

export interface NewVideoSettings {
  audio?: boolean;
  dpiscale?: number;
}

export type VideoSourceInput = string | VideoStream | File;

// ---------------------------------------------------------------------------
// love.graphics module
// ---------------------------------------------------------------------------

export interface LoveGraphicsModule {
  // Internal / wrapper-injected helpers
  _setDefaultShaderCode(defaults: ShaderCodeSet, gammaDefaults: ShaderCodeSet): void;
  _shaderCodeToGLSL?(gles: boolean, code1?: string | null, code2?: string | null): [string | null, string | null];
  _transformGLSLErrorMessages?(message: string): string;
  _newVideo(file: VideoSourceInput, dpiscale?: number): Video;

  // State queries
  isActive(): boolean;
  isCreated(): boolean;
  isGammaCorrect(): boolean;

  getWidth(): number;
  getHeight(): number;
  getDimensions(): [number, number];
  getPixelWidth(): number;
  getPixelHeight(): number;
  getPixelDimensions(): [number, number];
  getDPIScale(): number;

  getSupported(): GraphicsSupported;
  getRendererInfo(): [name: string, version: string, vendor: string, device: string];

  // Frame / state
  reset(): void;
  clear(): void;
  clear(color: ColorInput): void;
  clear(
    r: number,
    g: number,
    b: number,
    a?: number,
    stencil?: boolean | number,
    depth?: boolean | number
  ): void;
  clear(enableColor: boolean): void;
  present(): void;

  setColor(color: ColorInput): void;
  setColor(r: number, g: number, b: number, a?: number): void;
  getColor(): [number, number, number, number];
  setBackgroundColor(color: ColorInput): void;
  setBackgroundColor(r: number, g: number, b: number, a?: number): void;
  getBackgroundColor(): [number, number, number, number];

  setLineWidth(width: number): void;
  getLineWidth(): number;

  setBlendMode(mode: BlendMode, alphaMode?: BlendAlphaMode): void;
  getBlendMode(): [BlendMode, BlendAlphaMode];

  push(stackType?: StackType): void;
  pop(): void;
  origin(): void;
  translate(dx: number, dy: number): void;
  rotate(angle: number): void;
  scale(sx: number, sy?: number): void;
  shear(kx: number, ky: number): void;

  // Shape drawing
  rectangle(
    mode: DrawMode,
    x: number,
    y: number,
    w: number,
    h: number,
    rx?: number,
    ry?: number,
    segments?: number
  ): void;
  circle(mode: DrawMode, x: number, y: number, radius: number, segments?: number): void;
  ellipse(mode: DrawMode, x: number, y: number, rx: number, ry: number, segments?: number): void;
  arc(
    mode: DrawMode,
    x: number,
    y: number,
    radius: number,
    angle1: number,
    angle2: number,
    segments?: number
  ): void;
  arc(
    mode: DrawMode,
    arcMode: ArcMode,
    x: number,
    y: number,
    radius: number,
    angle1: number,
    angle2: number,
    segments?: number
  ): void;
  line(vertices: VerticesInput): void;
  line(...coordinates: number[]): void;
  polygon(mode: DrawMode, vertices: VerticesInput): void;
  polygon(mode: DrawMode, ...coordinates: number[]): void;
  points(): void;
  points(points: readonly ColoredPoint[] | readonly number[][] | readonly number[] | Float32Array): void;
  points(...coordinates: number[]): void;

  // Object drawing
  draw(drawable: Drawable, transform?: Transform): void;
  draw(
    drawable: Drawable,
    x?: number,
    y?: number,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): void;
  draw(texture: Texture, quad: Quad, transform?: Transform): void;
  draw(
    texture: Texture,
    quad: Quad,
    x?: number,
    y?: number,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): void;

  drawLayer(texture: Texture, layer: number, transform?: Transform): void;
  drawLayer(
    texture: Texture,
    layer: number,
    x?: number,
    y?: number,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): void;
  drawLayer(texture: Texture, layer: number, quad: Quad, transform?: Transform): void;
  drawLayer(
    texture: Texture,
    layer: number,
    quad: Quad,
    x?: number,
    y?: number,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): void;

  drawInstanced(mesh: Mesh, count: number, transform?: Transform): void;
  drawInstanced(
    mesh: Mesh,
    count: number,
    x?: number,
    y?: number,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): void;

  // Font rendering
  setFont(font: Font): void;
  getFont(): Font;
  print(
    text: ColoredStringInput,
    x?: number,
    y?: number,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): void;
  print(
    text: ColoredStringInput,
    font: Font,
    x?: number,
    y?: number,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): void;
  printf(
    text: ColoredStringInput,
    x: number,
    y: number,
    limit: number,
    align?: AlignMode,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): void;
  printf(
    text: ColoredStringInput,
    font: Font,
    x: number,
    y: number,
    limit: number,
    align?: AlignMode,
    angle?: number,
    sx?: number,
    sy?: number,
    ox?: number,
    oy?: number,
    kx?: number,
    ky?: number
  ): void;

  // Fonts
  newFont(size?: number, hinting?: Hinting): Font;
  newFont(rasterizer: Rasterizer): Font;
  newFont(data: string | LoveData, size?: number, hinting?: Hinting, dpiscale?: number): Font;
  setNewFont(size?: number, hinting?: Hinting): Font;
  setNewFont(rasterizer: Rasterizer): Font;
  setNewFont(data: string | LoveData, size?: number, hinting?: Hinting, dpiscale?: number): Font;
  newImageFont(image: string | ImageData, glyphs: string, extraSpacing?: number): Font;

  // Factories
  newImage(image: string | ImageData | CompressedImageData, settings?: ImageSettings): Image;
  newCanvas(width?: number, height?: number, settings?: CanvasSettings): Canvas;
  newQuad(x: number, y: number, w: number, h: number, texture: Texture): Quad;
  newQuad(x: number, y: number, w: number, h: number, sw: number, sh?: number): Quad;
  newShader(code1: string, code2?: string): Shader;
  validateShader(gles: boolean, code1: string, code2?: string): [valid: boolean, error: string | null];
  newSpriteBatch(texture: Texture, maxSprites?: number, usage?: VertexUsage): SpriteBatch;
  newParticleSystem(texture: Texture, bufferSize?: number): ParticleSystem;
  newText(font: Font, text?: ColoredStringInput): Text;

  newMesh(vertexCount: number, mode?: MeshDrawMode, usage?: VertexUsage): Mesh;
  newMesh(
    vertices: ReadonlyArray<readonly number[]>,
    mode?: MeshDrawMode,
    usage?: VertexUsage
  ): Mesh;
  newMesh(
    formats: ReadonlyArray<VertexAttributeFormatInput>,
    vertexCount: number,
    mode?: MeshDrawMode,
    usage?: VertexUsage
  ): Mesh;
  newMesh(
    formats: ReadonlyArray<VertexAttributeFormatInput>,
    vertices: ReadonlyArray<readonly number[]>,
    mode?: MeshDrawMode,
    usage?: VertexUsage
  ): Mesh;
  newMesh(
    formats: ReadonlyArray<VertexAttributeFormatInput>,
    vertexData: BinaryDataInput,
    mode?: MeshDrawMode,
    usage?: VertexUsage
  ): Mesh;

  newVideo(file: VideoSourceInput, settings?: NewVideoSettings | boolean): Video;

  // Render targets / shaders
  setCanvas(): void;
  setCanvas(canvas: Canvas | null): void;
  setCanvas(canvases: readonly Canvas[]): void;
  setCanvas(...canvases: Canvas[]): void;
  getCanvas(): Canvas | null;

  setShader(shader?: Shader | null): void;
  getShader(): Shader | null;

  // Scissor / stencil / depth
  setScissor(): void;
  setScissor(x: number, y: number, w: number, h: number): void;
  intersectScissor(x: number, y: number, w: number, h: number): void;
  getScissor(): [number, number, number, number] | null;

  stencil(callback: () => void, action?: StencilAction, value?: number, keepValues?: boolean | number): void;
  setStencilTest(): void;
  setStencilTest(compare: CompareMode, value?: number): void;
  getStencilTest(): [CompareMode, number];

  setDepthMode(): void;
  setDepthMode(compare: CompareMode, write?: boolean): void;
  getDepthMode(): [CompareMode, boolean];

  setMeshCullMode(mode: CullMode): void;
  getMeshCullMode(): CullMode;
  setFrontFaceWinding(winding: Winding): void;
  getFrontFaceWinding(): Winding;

  setColorMask(): void;
  setColorMask(r: boolean, g: boolean, b: boolean, a: boolean): void;
  getColorMask(): [boolean, boolean, boolean, boolean];

  setDefaultFilter(min: FilterMode, mag?: FilterMode, anisotropy?: number): void;
  getDefaultFilter(): [FilterMode, FilterMode, number];

  setLineStyle(style: LineStyle): void;
  getLineStyle(): LineStyle;
  setLineJoin(join: LineJoin): void;
  getLineJoin(): LineJoin;

  setPointSize(size: number): void;
  getPointSize(): number;

  setWireframe(enabled: boolean): void;
  isWireframe(): boolean;

  // Transform stack helpers
  applyTransform(transform: Transform): void;
  replaceTransform(transform: Transform): void;
  transformPoint(x: number, y: number): Vector2;
  inverseTransformPoint(x: number, y: number): Vector2;

  // Introspection
  getStackDepth(): number;
  getStats(): GraphicsStats;
  getSystemLimits(): GraphicsSystemLimits;
  getCanvasFormats(readable?: boolean): Partial<Record<PixelFormat, boolean>>;
  getImageFormats(): Partial<Record<PixelFormat, boolean>>;
  getTextureTypes(): Record<TextureType, boolean>;
}

// Convenient short aliases matching the naming used by other love-js declaration modules.
export type LoveMath = LoveMathModule;
export type LoveImage = LoveImageModule;
export type LoveFont = LoveFontModule;
export type LoveWindow = LoveWindowModule;
export type LoveGraphics = LoveGraphicsModule;
