/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

// TypeScript declarations for love-js Node-API bindings:
//   love.filesystem, love.timer, love.system, love.event,
//   love.keyboard, love.mouse, love.joystick, love.touch,
//   love.sound, love.audio, love.video, love.physics (Box2D),
//   love.thread, plus enet, socket (compat), and utf8 (compat).

import type { LoveObject, LoveData, BinaryInput } from "./love-base.js";

// ---------------------------------------------------------------------------
// Shared internal helpers
// ---------------------------------------------------------------------------

type Vec2 = [number, number];
type Vec3 = [number, number, number];
type BinaryData = BinaryInput;

/** A serializable Love Variant value (used by event messages and channels). */
export type LoveVariant =
  | boolean
  | number
  | string
  | LoveObject
  | null
  | LoveVariant[]
  | { [key: string]: LoveVariant };

// ---------------------------------------------------------------------------
// love.filesystem
// ---------------------------------------------------------------------------

export type FileType = "file" | "directory" | "symlink" | "other";
export type FileMode = "c" | "r" | "w" | "a";
export type FileBufferMode = "none" | "line" | "full";

export interface FileInfo {
  type: FileType;
  size: number | null;
  modtime: number | null;
}

export interface FileData extends LoveData {
  clone(): FileData;
  getFilename(): string;
  getExtension(): string;
}

export interface File extends LoveObject {
  /** Returns `[success, errorMessage]`. */
  open(mode: FileMode): [ok: boolean, error: string | null];
  close(): boolean;
  isOpen(): boolean;
  getSize(): number | null;
  read(size?: number): [data: string, size: number] | [data: null, error: string];
  read(container: "string", size?: number): [data: string, size: number] | [data: null, error: string];
  read(container: "data", size?: number): [data: FileData, size: number] | [data: null, error: string];
  write(data: BinaryData, length?: number): [ok: boolean, error: string | null];
  flush(): [ok: boolean, error: string | null];
  isEOF(): boolean;
  tell(): number;
  seek(position: number): boolean;
  getMode(): FileMode;
  getFilename(): string;
  setBuffer(mode: FileBufferMode, size?: number): [ok: boolean, error: string | null];
  getBuffer(): [mode: FileBufferMode, size: number];
}

export interface DroppedFile extends File {}

export interface LoveFilesystem {
  init(path: string): void;
  setFused(fused: boolean): void;
  isFused(): boolean;
  _setAndroidSaveExternal(useExternal?: boolean): void;
  setIdentity(identity: string, append?: boolean): void;
  getIdentity(): string;
  setSource(source: string): void;
  getSource(): string;
  mount(fileData: FileData, mountpoint: string): boolean;
  mount(data: LoveData, archiveName: string, mountpoint: string, append?: boolean): boolean;
  mount(archive: string, mountpoint: string, append?: boolean): boolean;
  unmount(data: LoveData): boolean;
  unmount(archive: string): boolean;
  newFile(filename: string): File;
  newFile(filename: string, mode: FileMode): File | [file: null, error: string];
  newFileData(file: File): FileData;
  newFileData(filepath: string): [data: FileData, error: null] | [data: null, error: string];
  newFileData(contents: BinaryData, name: string): FileData;
  getWorkingDirectory(): string;
  getUserDirectory(): string;
  getAppdataDirectory(): string;
  getSaveDirectory(): string;
  getSourceBaseDirectory(): string;
  getRealDirectory(filename: string): string | null;
  getExecutablePath(): string;
  createDirectory(dir: string): boolean;
  remove(path: string): boolean;
  read(filename: string, size?: number): [data: string, size: number] | [data: null, error: string];
  read(container: "string", filename: string, size?: number): [data: string, size: number] | [data: null, error: string];
  read(container: "data", filename: string, size?: number): [data: FileData, size: number] | [data: null, error: string];
  write(filename: string, data: BinaryData, size?: number): [ok: boolean, error: string | null];
  append(filename: string, data: BinaryData, size?: number): [ok: boolean, error: string | null];
  getDirectoryItems(dir: string): string[];
  getInfo(filepath: string): FileInfo | null;
  getInfo<T extends object>(filepath: string, out: T): (T & FileInfo) | null;
  getInfo(filepath: string, filterType: FileType, out?: FileInfo): FileInfo | null;
  getInfo<T extends object>(filepath: string, filterType: FileType, out: T): (T & FileInfo) | null;
  setSymlinksEnabled(enable: boolean): void;
  areSymlinksEnabled(): boolean;
  /** Returns the semicolon-separated require path. */
  getRequirePath(): string;
  /** Sets the require path from a semicolon-separated string. */
  setRequirePath(path: string): void;
}

// ---------------------------------------------------------------------------
// love.timer
// ---------------------------------------------------------------------------

export interface LoveTimer {
  step(): number;
  sleep(seconds: number): void;
  getDelta(): number;
  getFPS(): number;
  getAverageDelta(): number;
  getTime(): number;
}

// ---------------------------------------------------------------------------
// love.system
// ---------------------------------------------------------------------------

export type PowerState = "unknown" | "battery" | "nobattery" | "charging" | "charged";

export interface LoveSystem {
  getOS(): string;
  getProcessorCount(): number;
  setClipboardText(text: string): void;
  getClipboardText(): string;
  getPowerInfo(): [state: PowerState, percent: number | null, seconds: number | null];
  openURL(url: string): boolean;
  vibrate(seconds?: number): void;
  hasBackgroundMusic(): boolean;
}

// ---------------------------------------------------------------------------
// love.event
// ---------------------------------------------------------------------------

export type EventMessage = [name: string, ...args: LoveVariant[]];

export interface LoveEvent {
  pump(): void;
  poll_i(): EventMessage | null;
  /** Generator attached by packages/love/src/index.ts. */
  poll(): IterableIterator<EventMessage>;
  wait(): EventMessage | null;
  push(name: string, ...args: LoveVariant[]): void;
  clear(): void;
  quit(exitstatus?: number | "restart"): void;
}

// ---------------------------------------------------------------------------
// love.keyboard
// ---------------------------------------------------------------------------

export type KeyConstant =
  | "unknown"
  | "return"
  | "escape"
  | "backspace"
  | "tab"
  | "space"
  | "!"
  | "\""
  | "#"
  | "%"
  | "$"
  | "&"
  | "'"
  | "("
  | ")"
  | "*"
  | "+"
  | ","
  | "-"
  | "."
  | "/"
  | "0"
  | "1"
  | "2"
  | "3"
  | "4"
  | "5"
  | "6"
  | "7"
  | "8"
  | "9"
  | ":"
  | ";"
  | "<"
  | "="
  | ">"
  | "?"
  | "@"
  | "["
  | "\\"
  | "]"
  | "^"
  | "_"
  | "`"
  | "a"
  | "b"
  | "c"
  | "d"
  | "e"
  | "f"
  | "g"
  | "h"
  | "i"
  | "j"
  | "k"
  | "l"
  | "m"
  | "n"
  | "o"
  | "p"
  | "q"
  | "r"
  | "s"
  | "t"
  | "u"
  | "v"
  | "w"
  | "x"
  | "y"
  | "z"
  | "capslock"
  | "f1"
  | "f2"
  | "f3"
  | "f4"
  | "f5"
  | "f6"
  | "f7"
  | "f8"
  | "f9"
  | "f10"
  | "f11"
  | "f12"
  | "printscreen"
  | "scrolllock"
  | "pause"
  | "insert"
  | "home"
  | "pageup"
  | "delete"
  | "end"
  | "pagedown"
  | "right"
  | "left"
  | "down"
  | "up"
  | "numlock"
  | "kp/"
  | "kp*"
  | "kp-"
  | "kp+"
  | "kpenter"
  | "kp0"
  | "kp1"
  | "kp2"
  | "kp3"
  | "kp4"
  | "kp5"
  | "kp6"
  | "kp7"
  | "kp8"
  | "kp9"
  | "kp."
  | "kp,"
  | "kp="
  | "application"
  | "power"
  | "f13"
  | "f14"
  | "f15"
  | "f16"
  | "f17"
  | "f18"
  | "f19"
  | "f20"
  | "f21"
  | "f22"
  | "f23"
  | "f24"
  | "execute"
  | "help"
  | "menu"
  | "select"
  | "stop"
  | "again"
  | "undo"
  | "cut"
  | "copy"
  | "paste"
  | "find"
  | "mute"
  | "volumeup"
  | "volumedown"
  | "alterase"
  | "sysreq"
  | "cancel"
  | "clear"
  | "prior"
  | "return2"
  | "separator"
  | "out"
  | "oper"
  | "clearagain"
  | "thsousandsseparator"
  | "decimalseparator"
  | "currencyunit"
  | "currencysubunit"
  | "lctrl"
  | "lshift"
  | "lalt"
  | "lgui"
  | "rctrl"
  | "rshift"
  | "ralt"
  | "rgui"
  | "mode"
  | "audionext"
  | "audioprev"
  | "audiostop"
  | "audioplay"
  | "audiomute"
  | "mediaselect"
  | "www"
  | "mail"
  | "calculator"
  | "computer"
  | "appsearch"
  | "apphome"
  | "appback"
  | "appforward"
  | "appstop"
  | "apprefresh"
  | "appbookmarks"
  | "brightnessdown"
  | "brightnessup"
  | "displayswitch"
  | "kbdillumtoggle"
  | "kbdillumdown"
  | "kbdillumup"
  | "eject"
  | "sleep";

export type Scancode =
  | "unknown"
  | "a"
  | "b"
  | "c"
  | "d"
  | "e"
  | "f"
  | "g"
  | "h"
  | "i"
  | "j"
  | "k"
  | "l"
  | "m"
  | "n"
  | "o"
  | "p"
  | "q"
  | "r"
  | "s"
  | "t"
  | "u"
  | "v"
  | "w"
  | "x"
  | "y"
  | "z"
  | "1"
  | "2"
  | "3"
  | "4"
  | "5"
  | "6"
  | "7"
  | "8"
  | "9"
  | "0"
  | "return"
  | "escape"
  | "backspace"
  | "tab"
  | "space"
  | "-"
  | "="
  | "["
  | "]"
  | "\\"
  | "nonus#"
  | ";"
  | "'"
  | "`"
  | ","
  | "."
  | "/"
  | "capslock"
  | "f1"
  | "f2"
  | "f3"
  | "f4"
  | "f5"
  | "f6"
  | "f7"
  | "f8"
  | "f9"
  | "f10"
  | "f11"
  | "f12"
  | "printscreen"
  | "scrolllock"
  | "pause"
  | "insert"
  | "home"
  | "pageup"
  | "delete"
  | "end"
  | "pagedown"
  | "right"
  | "left"
  | "down"
  | "up"
  | "numlock"
  | "kp/"
  | "kp*"
  | "kp-"
  | "kp+"
  | "kpenter"
  | "kp1"
  | "kp2"
  | "kp3"
  | "kp4"
  | "kp5"
  | "kp6"
  | "kp7"
  | "kp8"
  | "kp9"
  | "kp0"
  | "kp."
  | "nonusbackslash"
  | "application"
  | "power"
  | "kp="
  | "f13"
  | "f14"
  | "f15"
  | "f16"
  | "f17"
  | "f18"
  | "f19"
  | "f20"
  | "f21"
  | "f22"
  | "f23"
  | "f24"
  | "execute"
  | "help"
  | "menu"
  | "select"
  | "stop"
  | "again"
  | "undo"
  | "cut"
  | "copy"
  | "paste"
  | "find"
  | "mute"
  | "volumeup"
  | "volumedown"
  | "kp,"
  | "kp=400"
  | "international1"
  | "international2"
  | "international3"
  | "international4"
  | "international5"
  | "international6"
  | "international7"
  | "international8"
  | "international9"
  | "lang1"
  | "lang2"
  | "lang3"
  | "lang4"
  | "lang5"
  | "lang6"
  | "lang7"
  | "lang8"
  | "lang9"
  | "alterase"
  | "sysreq"
  | "cancel"
  | "clear"
  | "prior"
  | "return2"
  | "separator"
  | "out"
  | "oper"
  | "clearagain"
  | "crsel"
  | "exsel"
  | "kp00"
  | "kp000"
  | "thsousandsseparator"
  | "decimalseparator"
  | "currencyunit"
  | "currencysubunit"
  | "kp("
  | "kp)"
  | "kp{"
  | "kp}"
  | "kptab"
  | "kpbackspace"
  | "kpa"
  | "kpb"
  | "kpc"
  | "kpd"
  | "kpe"
  | "kpf"
  | "kpxor"
  | "kpower"
  | "kp%"
  | "kp<"
  | "kp>"
  | "kp&"
  | "kp&&"
  | "kp|"
  | "kp||"
  | "kp:"
  | "kp#"
  | "kp "
  | "kp@"
  | "kp!"
  | "kpmemstore"
  | "kpmemrecall"
  | "kpmemclear"
  | "kpmem+"
  | "kpmem-"
  | "kpmem*"
  | "kpmem/"
  | "kp+-"
  | "kpclear"
  | "kpclearentry"
  | "kpbinary"
  | "kpoctal"
  | "kpdecimal"
  | "kphex"
  | "lctrl"
  | "lshift"
  | "lalt"
  | "lgui"
  | "rctrl"
  | "rshift"
  | "ralt"
  | "rgui"
  | "mode"
  | "audionext"
  | "audioprev"
  | "audiostop"
  | "audioplay"
  | "audiomute"
  | "mediaselect"
  | "www"
  | "mail"
  | "calculator"
  | "computer"
  | "acsearch"
  | "achome"
  | "acback"
  | "acforward"
  | "acstop"
  | "acrefresh"
  | "acbookmarks"
  | "brightnessdown"
  | "brightnessup"
  | "displayswitch"
  | "kbdillumtoggle"
  | "kbdillumdown"
  | "kbdillumup"
  | "eject"
  | "sleep"
  | "app1"
  | "app2";

export interface LoveKeyboard {
  setKeyRepeat(enable: boolean): void;
  hasKeyRepeat(): boolean;
  isDown(...keys: KeyConstant[]): boolean;
  isScancodeDown(...scancodes: Scancode[]): boolean;
  getKeyFromScancode(scancode: Scancode): KeyConstant;
  getScancodeFromKey(key: KeyConstant): Scancode;
  setTextInput(enable: boolean): void;
  setTextInput(enable: boolean, x: number, y: number, w: number, h: number): void;
  hasTextInput(): boolean;
  hasScreenKeyboard(): boolean;
}

// ---------------------------------------------------------------------------
// love.mouse
// ---------------------------------------------------------------------------

export type SystemCursor =
  | "arrow"
  | "ibeam"
  | "wait"
  | "crosshair"
  | "waitarrow"
  | "sizenwse"
  | "sizenesw"
  | "sizewe"
  | "sizens"
  | "sizeall"
  | "no"
  | "hand";

export type CursorType = "system" | "image";

export interface Cursor extends LoveObject {
  getType(): CursorType;
}

export interface LoveMouse {
  getSystemCursor(cursor: SystemCursor): Cursor;
  setCursor(cursor?: Cursor | null): void;
  getCursor(): Cursor;
  isCursorSupported(): boolean;
  getX(): number;
  getY(): number;
  getPosition(): Vec2;
  setX(x: number): void;
  setY(y: number): void;
  setPosition(x: number, y: number): void;
  setVisible(visible: boolean): void;
  isVisible(): boolean;
  isDown(...buttons: number[]): boolean;
  setGrabbed(grab: boolean): void;
  isGrabbed(): boolean;
  setRelativeMode(relative: boolean): boolean;
  getRelativeMode(): boolean;
}

// ---------------------------------------------------------------------------
// love.joystick
// ---------------------------------------------------------------------------

export type HatDirection = "c" | "u" | "r" | "d" | "l" | "ru" | "rd" | "lu" | "ld";

export type GamepadAxis =
  | "leftx"
  | "lefty"
  | "rightx"
  | "righty"
  | "triggerleft"
  | "triggerright";

export type GamepadButton =
  | "a"
  | "b"
  | "x"
  | "y"
  | "back"
  | "guide"
  | "start"
  | "leftstick"
  | "rightstick"
  | "leftshoulder"
  | "rightshoulder"
  | "dpup"
  | "dpdown"
  | "dpleft"
  | "dpright";

export type GamepadInput = GamepadAxis | GamepadButton;
export type JoystickInputType = "axis" | "button" | "hat";
export type GamepadMapping =
  | ["axis", number]
  | ["button", number]
  | ["hat", number, HatDirection];

export interface Joystick extends LoveObject {
  isConnected(): boolean;
  getName(): string;
  getID(): [id: number, instanceId: number | null];
  getGUID(): string;
  getDeviceInfo(): [vendorId: number, productId: number, productVersion: number];
  getAxisCount(): number;
  getButtonCount(): number;
  getHatCount(): number;
  getAxis(axisIndex: number): number;
  getAxes(): number[];
  getHat(hatIndex: number): HatDirection;
  isDown(buttons: number[]): boolean;
  isDown(...buttons: number[]): boolean;
  setPlayerIndex(index: number): void;
  getPlayerIndex(): number;
  isVibrationSupported(): boolean;
  setVibration(): boolean;
  setVibration(left: number, right?: number, duration?: number): boolean;
  getVibration(): [left: number, right: number];
  isGamepad(): boolean;
  getGamepadAxis(axis: GamepadAxis): number;
  isGamepadDown(buttons: GamepadButton[]): boolean;
  isGamepadDown(...buttons: GamepadButton[]): boolean;
  getGamepadMapping(input: GamepadInput): GamepadMapping | null;
  getGamepadMappingString(): string | null;
  getConnectedIndex(): number | null;
}

export interface LoveJoystick {
  getJoysticks(): Joystick[];
  getJoystickCount(): number;
  setGamepadMapping(guid: string, input: GamepadInput, inputType: "axis" | "button", index: number): boolean;
  setGamepadMapping(guid: string, input: GamepadInput, inputType: "hat", index: number, hat: HatDirection): boolean;
  loadGamepadMappings(mappings: LoveData | string): void;
  saveGamepadMappings(filename?: string): string;
  getGamepadMappingString(guid: string): string | null;
}

// ---------------------------------------------------------------------------
// love.touch
// ---------------------------------------------------------------------------

export type TouchId = number | bigint;

export interface LoveTouch {
  getTouches(): number[];
  getPosition(id: TouchId): Vec2;
  getPressure(id: TouchId): number;
}

// ---------------------------------------------------------------------------
// love.sound
// ---------------------------------------------------------------------------

export type SoundSource = string | File | FileData | LoveData;

export interface Decoder extends LoveObject {
  clone(): Decoder;
  getChannelCount(): number;
  getChannels(): number;
  getBitDepth(): number;
  getSampleRate(): number;
  getDuration(): number;
  decode(): SoundData | null;
  seek(offset: number): void;
}

export interface SoundData extends LoveData {
  clone(): SoundData;
  getChannelCount(): number;
  getChannels(): number;
  getBitDepth(): number;
  getSampleRate(): number;
  getSampleCount(): number;
  getDuration(): number;
  setSample(index: number, sample: number): void;
  setSample(index: number, channel: number, sample: number): void;
  getSample(index: number): number;
  getSample(index: number, channel: number): number;
}

export interface LoveSound {
  newDecoder(source: SoundSource, bufferSize?: number): Decoder;
  newSoundData(samples: number, sampleRate?: number, bitDepth?: number, channels?: number): SoundData;
  newSoundData(source: Decoder | SoundSource): SoundData;
}

// ---------------------------------------------------------------------------
// love.audio
// ---------------------------------------------------------------------------

export type SourceType = "static" | "stream" | "queue";
export type SourceUnit = "seconds" | "samples";
export type DistanceModel =
  | "none"
  | "inverse"
  | "inverseclamped"
  | "linear"
  | "linearclamped"
  | "exponent"
  | "exponentclamped";

export type FilterType = "lowpass" | "highpass" | "bandpass";

export interface FilterSettings {
  type: FilterType;
  volume?: number;
  lowgain?: number;
  highgain?: number;
  [parameter: string]: number | string | undefined;
}

export type EffectType =
  | "reverb"
  | "chorus"
  | "distortion"
  | "echo"
  | "flanger"
  | "ringmodulator"
  | "compressor"
  | "equalizer";

export type EffectWaveform = "sine" | "triangle" | "sawtooth" | "square";

export interface EffectSettings {
  type: EffectType;
  volume?: number;
  // reverb
  gain?: number;
  highgain?: number;
  density?: number;
  diffusion?: number;
  decaytime?: number;
  decayhighratio?: number;
  earlygain?: number;
  earlydelay?: number;
  lategain?: number;
  latedelay?: number;
  roomrolloff?: number;
  airabsorption?: number;
  highlimit?: number;
  // chorus / flanger / ringmodulator
  waveform?: EffectWaveform;
  phase?: number;
  rate?: number;
  depth?: number;
  feedback?: number;
  delay?: number;
  frequency?: number;
  highcut?: number;
  // distortion
  edge?: number;
  lowcut?: number;
  center?: number;
  bandwidth?: number;
  // echo
  tapdelay?: number;
  damping?: number;
  spread?: number;
  // compressor
  enable?: boolean;
  // equalizer
  lowgain?: number;
  lowmidgain?: number;
  lowmidfrequency?: number;
  lowmidbandwidth?: number;
  highmidgain?: number;
  highmidfrequency?: number;
  highmidbandwidth?: number;
  [parameter: string]: number | boolean | string | undefined;
}

export interface Source extends LoveObject {
  clone(): Source;
  play(): boolean;
  stop(): void;
  pause(): void;
  isPlaying(): boolean;
  setPitch(pitch: number): void;
  getPitch(): number;
  setVolume(volume: number): void;
  getVolume(): number;
  seek(offset: number, unit?: SourceUnit): void;
  tell(unit?: SourceUnit): number;
  getDuration(unit?: SourceUnit): number;
  setPosition(x: number, y: number, z?: number): void;
  setPosition(position: readonly number[]): void;
  getPosition(): Vec3;
  setVelocity(x: number, y: number, z?: number): void;
  setVelocity(position: readonly number[]): void;
  getVelocity(): Vec3;
  setDirection(x: number, y: number, z?: number): void;
  setDirection(direction: readonly number[]): void;
  getDirection(): Vec3;
  setCone(innerAngle: number, outerAngle: number, outerVolume?: number, outerHighGain?: number): void;
  getCone(): [innerAngle: number, outerAngle: number, outerVolume: number, outerHighGain: number];
  setRelative(relative: boolean): void;
  isRelative(): boolean;
  setLooping(loop: boolean): void;
  isLooping(): boolean;
  setMinVolume(volume: number): void;
  setMaxVolume(volume: number): void;
  getMinVolume(): number;
  getMaxVolume(): number;
  setVolumeLimits(minVolume: number, maxVolume: number): void;
  getVolumeLimits(): [min: number, max: number];
  setAttenuationDistances(referenceDistance: number, maxDistance: number): void;
  getAttenuationDistances(): [reference: number, max: number];
  setRolloff(rolloff: number): void;
  getRolloff(): number;
  setAirAbsorption(factor: number): void;
  getAirAbsorption(): number;
  getChannelCount(): number;
  getChannels(): number;
  getFreeBufferCount(): number;
  queue(soundData: SoundData): boolean;
  queue(soundData: SoundData, length: number): boolean;
  queue(soundData: SoundData, offset: number, length: number): boolean;
  queue(
    data: BinaryData,
    offset: number,
    length: number,
    sampleRate: number,
    bitDepth: number,
    channels: number
  ): boolean;
  getType(): SourceType;
  setFilter(): boolean;
  setFilter(settings: FilterSettings): boolean;
  getFilter(): FilterSettings | null;
  setEffect(name: string): boolean;
  setEffect(name: string, enable: boolean): boolean;
  setEffect(name: string, settings: FilterSettings): boolean;
  /** Returns `false` if not active, `true` if active without parameters, or `[true, params]`. */
  getEffect(name: string): boolean | [active: true, settings: FilterSettings];
  getActiveEffects(): string[];
}

export interface RecordingDevice extends LoveObject {
  start(): boolean;
  start(samples: number, samplerate?: number, bitdepth?: number, channels?: number): boolean;
  stop(): SoundData | null;
  getData(): SoundData | null;
  getName(): string;
  getSampleCount(): number;
  getSampleRate(): number;
  getBitDepth(): number;
  getChannelCount(): number;
  isRecording(): boolean;
}

export interface LoveAudio {
  getActiveSourceCount(): number;
  getActiveSources(): Source[];
  newSource(source: SoundData | Decoder | SoundSource, type?: Exclude<SourceType, "queue">): Source;
  newQueueableSource(sampleRate: number, bitDepth: number, channels: number, buffers?: number): Source;
  play(source: Source): boolean;
  play(sources: Source[]): boolean;
  play(...sources: Source[]): boolean;
  stop(): void;
  stop(source: Source): void;
  stop(sources: Source[]): void;
  stop(...sources: Source[]): void;
  pause(): Source[];
  pause(source: Source): void;
  pause(sources: Source[]): void;
  pause(...sources: Source[]): void;
  setVolume(volume: number): void;
  getVolume(): number;
  setPosition(x: number, y: number, z?: number): void;
  setPosition(position: readonly number[]): void;
  getPosition(): Vec3;
  setOrientation(x1: number, y1: number, z1: number, x2: number, y2: number, z2: number): void;
  setOrientation(orientation: readonly number[]): void;
  getOrientation(): [number, number, number, number, number, number];
  setVelocity(x: number, y: number, z?: number): void;
  setVelocity(velocity: readonly number[]): void;
  getVelocity(): Vec3;
  setDopplerScale(scale: number): void;
  getDopplerScale(): number;
  setDistanceModel(model: DistanceModel): void;
  getDistanceModel(): DistanceModel | null;
  setEffect(name: string, enable?: false | null): boolean;
  setEffect(name: string, settings: EffectSettings): boolean;
  getEffect(name: string): EffectSettings | null;
  getActiveEffects(): string[];
  getMaxSceneEffects(): number;
  getMaxSourceEffects(): number;
  isEffectsSupported(): boolean;
  getRecordingDevices(): RecordingDevice[];
  setMixWithSystem(mix: boolean): boolean;
}

// ---------------------------------------------------------------------------
// love.video
// ---------------------------------------------------------------------------

export interface VideoStream extends LoveObject {
  getFilename(): string;
  play(): void;
  pause(): void;
  seek(offset: number): void;
  rewind(): void;
  tell(): number;
  isPlaying(): boolean;
  /** `nil` resets to a delta sync; a Source syncs to that source; a VideoStream shares its sync. */
  setSync(sync?: Source | VideoStream | null): void;
}

export interface LoveVideo {
  newVideoStream(file: string | File): VideoStream;
}

// ---------------------------------------------------------------------------
// love.physics (Box2D)
// ---------------------------------------------------------------------------

export type BodyType = "static" | "dynamic" | "kinematic";
export type ShapeKind = "circle" | "polygon" | "edge" | "chain";
export type JointKind =
  | "distance"
  | "revolute"
  | "prismatic"
  | "mouse"
  | "pulley"
  | "gear"
  | "friction"
  | "weld"
  | "wheel"
  | "rope"
  | "motor";

/** Flat `[x1, y1, x2, y2, ...]` or nested `[[x1, y1], [x2, y2], ...]`. */
export type PhysicsPointsInput = readonly number[] | ReadonlyArray<readonly [number, number]>;

export type ContactCallback = (fixtureA: Fixture, fixtureB: Fixture, contact: Contact) => void;
export type PostSolveCallback = (
  fixtureA: Fixture,
  fixtureB: Fixture,
  contact: Contact,
  normalImpulse: number,
  tangentImpulse: number,
  ...additionalImpulses: number[]
) => void;
export type ContactFilterCallback = (fixtureA: Fixture, fixtureB: Fixture) => boolean;
export type QueryBoundingBoxCallback = (fixture: Fixture) => boolean;
export type RayCastCallback = (
  fixture: Fixture,
  x: number,
  y: number,
  normalX: number,
  normalY: number,
  fraction: number
) => number;

export interface Shape extends LoveObject {
  getType(): ShapeKind;
  getRadius(): number;
  getChildCount(): number;
  testPoint(x: number, y: number, r: number, px: number, py: number): boolean;
  rayCast(
    p1x: number,
    p1y: number,
    p2x: number,
    p2y: number,
    maxFraction: number,
    x: number,
    y: number,
    r: number,
    childIndex?: number
  ): [normalX: number, normalY: number, fraction: number] | null;
  computeAABB(
    x: number,
    y: number,
    r: number,
    childIndex?: number
  ): [lowerX: number, lowerY: number, upperX: number, upperY: number];
  computeMass(
    density: number
  ): [centerX: number, centerY: number, mass: number, inertia: number];
}

export interface CircleShape extends Shape {
  getRadius(): number;
  setRadius(radius: number): void;
  getPoint(): Vec2;
  setPoint(x: number, y: number): void;
}

export interface PolygonShape extends Shape {
  getPoints(): number[];
  validate(): boolean;
}

export interface EdgeShape extends Shape {
  setNextVertex(): void;
  setNextVertex(x: number, y: number): void;
  setPreviousVertex(): void;
  setPreviousVertex(x: number, y: number): void;
  getNextVertex(): Vec2 | null;
  getPreviousVertex(): Vec2 | null;
  getPoints(): [x1: number, y1: number, x2: number, y2: number];
}

export interface ChainShape extends Shape {
  setNextVertex(): void;
  setNextVertex(x: number, y: number): void;
  setPreviousVertex(): void;
  setPreviousVertex(x: number, y: number): void;
  getNextVertex(): Vec2 | null;
  getPreviousVertex(): Vec2 | null;
  getChildEdge(index: number): EdgeShape;
  getVertexCount(): number;
  getPoint(index: number): Vec2;
  getPoints(): number[];
}

export interface World extends LoveObject {
  update(dt: number): void;
  update(dt: number, velocityIterations: number, positionIterations: number): void;
  setCallbacks(
    beginContact?: ContactCallback | null,
    endContact?: ContactCallback | null,
    preSolve?: ContactCallback | null,
    postSolve?: PostSolveCallback | null
  ): void;
  getCallbacks(): [
    beginContact: ContactCallback | null,
    endContact: ContactCallback | null,
    preSolve: ContactCallback | null,
    postSolve: PostSolveCallback | null
  ];
  setContactFilter(filter?: ContactFilterCallback | null): void;
  getContactFilter(): ContactFilterCallback | null;
  setGravity(x: number, y: number): void;
  getGravity(): Vec2;
  translateOrigin(x: number, y: number): void;
  setSleepingAllowed(allow: boolean): void;
  isSleepingAllowed(): boolean;
  isLocked(): boolean;
  getBodyCount(): number;
  getJointCount(): number;
  getContactCount(): number;
  getBodies(): Body[];
  getJoints(): Joint[];
  getContacts(): Contact[];
  queryBoundingBox(
    topLeftX: number,
    topLeftY: number,
    bottomRightX: number,
    bottomRightY: number,
    callback: QueryBoundingBoxCallback
  ): void;
  rayCast(
    x1: number,
    y1: number,
    x2: number,
    y2: number,
    callback: RayCastCallback
  ): void;
  destroy(): void;
  isDestroyed(): boolean;
}

export interface Body extends LoveObject {
  getX(): number;
  getY(): number;
  getAngle(): number;
  getPosition(): Vec2;
  getTransform(): [x: number, y: number, angle: number];
  setTransform(x: number, y: number, angle: number): void;
  getLinearVelocity(): Vec2;
  getWorldCenter(): Vec2;
  getLocalCenter(): Vec2;
  getAngularVelocity(): number;
  getMass(): number;
  getInertia(): number;
  getMassData(): [centerX: number, centerY: number, mass: number, inertia: number];
  getAngularDamping(): number;
  getLinearDamping(): number;
  getGravityScale(): number;
  getType(): BodyType;
  applyLinearImpulse(jx: number, jy: number, awake?: boolean): void;
  applyLinearImpulse(jx: number, jy: number, rx: number, ry: number, awake?: boolean): void;
  applyAngularImpulse(impulse: number, awake?: boolean): void;
  applyTorque(torque: number, awake?: boolean): void;
  applyForce(fx: number, fy: number, awake?: boolean): void;
  applyForce(fx: number, fy: number, rx: number, ry: number, awake?: boolean): void;
  setX(x: number): void;
  setY(y: number): void;
  setLinearVelocity(vx: number, vy: number): void;
  setAngle(angle: number): void;
  setAngularVelocity(omega: number): void;
  setPosition(x: number, y: number): void;
  resetMassData(): void;
  setMassData(centerX: number, centerY: number, mass: number, inertia: number): void;
  setMass(mass: number): void;
  setInertia(inertia: number): void;
  setAngularDamping(damping: number): void;
  setLinearDamping(damping: number): void;
  setGravityScale(scale: number): void;
  setType(type: BodyType): void;
  getWorldPoint(x: number, y: number): Vec2;
  getWorldVector(x: number, y: number): Vec2;
  getWorldPoints(points: PhysicsPointsInput): number[];
  getWorldPoints(...points: number[]): number[];
  getLocalPoint(x: number, y: number): Vec2;
  getLocalVector(x: number, y: number): Vec2;
  getLocalPoints(points: PhysicsPointsInput): number[];
  getLocalPoints(...points: number[]): number[];
  getLinearVelocityFromWorldPoint(x: number, y: number): Vec2;
  getLinearVelocityFromLocalPoint(x: number, y: number): Vec2;
  isBullet(): boolean;
  setBullet(flag: boolean): void;
  isActive(): boolean;
  setActive(active: boolean): void;
  isAwake(): boolean;
  setAwake(awake: boolean): void;
  setSleepingAllowed(allow: boolean): void;
  isSleepingAllowed(): boolean;
  setFixedRotation(fixed: boolean): void;
  isFixedRotation(): boolean;
  isTouching(other: Body): boolean;
  getWorld(): World;
  getFixtures(): Fixture[];
  getJoints(): Joint[];
  getContacts(): Contact[];
  setUserData(data: unknown): void;
  getUserData<T = unknown>(): T | null;
  destroy(): void;
  isDestroyed(): boolean;
}

export interface Fixture extends LoveObject {
  getType(): ShapeKind;
  setFriction(friction: number): void;
  setRestitution(restitution: number): void;
  setDensity(density: number): void;
  setSensor(sensor: boolean): void;
  getFriction(): number;
  getRestitution(): number;
  getDensity(): number;
  getBody(): Body;
  getShape(): CircleShape | PolygonShape | EdgeShape | ChainShape;
  isSensor(): boolean;
  testPoint(x: number, y: number): boolean;
  rayCast(
    p1x: number,
    p1y: number,
    p2x: number,
    p2y: number,
    maxFraction: number,
    childIndex?: number
  ): [normalX: number, normalY: number, fraction: number] | null;
  setFilterData(categoryBits: number, maskBits: number, groupIndex: number): void;
  getFilterData(): [categoryBits: number, maskBits: number, groupIndex: number];
  setCategory(bits: number[]): void;
  setCategory(...bits: number[]): void;
  getCategory(): number[];
  setMask(bits: number[]): void;
  setMask(...bits: number[]): void;
  getMask(): number[];
  setUserData(data: unknown): void;
  getUserData<T = unknown>(): T | null;
  getBoundingBox(childIndex?: number): [lowerX: number, lowerY: number, upperX: number, upperY: number];
  getMassData(): [centerX: number, centerY: number, mass: number, inertia: number];
  getGroupIndex(): number;
  setGroupIndex(index: number): void;
  destroy(): void;
  isDestroyed(): boolean;
}

export interface Contact extends LoveObject {
  getPositions(): number[];
  getNormal(): Vec2;
  getFriction(): number;
  getRestitution(): number;
  isEnabled(): boolean;
  isTouching(): boolean;
  setFriction(friction: number): void;
  setRestitution(restitution: number): void;
  setEnabled(enabled: boolean): void;
  resetFriction(): void;
  resetRestitution(): void;
  setTangentSpeed(speed: number): void;
  getTangentSpeed(): number;
  getChildren(): [childA: number, childB: number];
  getFixtures(): [fixtureA: Fixture, fixtureB: Fixture];
  isDestroyed(): boolean;
}

export interface Joint extends LoveObject {
  getType(): JointKind;
  getBodies(): [bodyA: Body, bodyB: Body];
  getAnchors(): [ax: number, ay: number, bx: number, by: number];
  getReactionForce(dt: number): Vec2;
  getReactionTorque(dt: number): number;
  getCollideConnected(): boolean;
  setUserData(data: unknown): void;
  getUserData<T = unknown>(): T | null;
  destroy(): void;
  isDestroyed(): boolean;
}

export interface DistanceJoint extends Joint {
  setLength(length: number): void;
  getLength(): number;
  setFrequency(frequency: number): void;
  getFrequency(): number;
  setDampingRatio(ratio: number): void;
  getDampingRatio(): number;
}

export interface FrictionJoint extends Joint {
  setMaxForce(force: number): void;
  getMaxForce(): number;
  setMaxTorque(torque: number): void;
  getMaxTorque(): number;
}

export interface GearJoint extends Joint {
  setRatio(ratio: number): void;
  getRatio(): number;
  getJoints(): [jointA: Joint, jointB: Joint];
}

export interface MotorJoint extends Joint {
  setLinearOffset(x: number, y: number): void;
  getLinearOffset(): Vec2;
  setAngularOffset(angle: number): void;
  getAngularOffset(): number;
  setMaxForce(force: number): void;
  getMaxForce(): number;
  setMaxTorque(torque: number): void;
  getMaxTorque(): number;
  setCorrectionFactor(factor: number): void;
  getCorrectionFactor(): number;
}

export interface MouseJoint extends Joint {
  setTarget(x: number, y: number): void;
  getTarget(): Vec2;
  setMaxForce(force: number): void;
  getMaxForce(): number;
  setFrequency(frequency: number): void;
  getFrequency(): number;
  setDampingRatio(ratio: number): void;
  getDampingRatio(): number;
}

export interface PrismaticJoint extends Joint {
  getJointTranslation(): number;
  getJointSpeed(): number;
  setMotorEnabled(enable: boolean): void;
  isMotorEnabled(): boolean;
  setMaxMotorForce(force: number): void;
  setMotorSpeed(speed: number): void;
  getMotorSpeed(): number;
  getMotorForce(invDt: number): number;
  getMaxMotorForce(): number;
  setLimitsEnabled(enable: boolean): void;
  areLimitsEnabled(): boolean;
  hasLimitsEnabled(): boolean;
  setUpperLimit(limit: number): void;
  setLowerLimit(limit: number): void;
  setLimits(lower: number, upper: number): void;
  getLowerLimit(): number;
  getUpperLimit(): number;
  getLimits(): [lower: number, upper: number];
  getAxis(): Vec2;
  getReferenceAngle(): number;
}

export interface PulleyJoint extends Joint {
  getGroundAnchors(): [ax: number, ay: number, bx: number, by: number];
  getLengthA(): number;
  getLengthB(): number;
  getRatio(): number;
}

export interface RevoluteJoint extends Joint {
  getJointAngle(): number;
  getJointSpeed(): number;
  setMotorEnabled(enable: boolean): void;
  isMotorEnabled(): boolean;
  setMaxMotorTorque(torque: number): void;
  setMotorSpeed(speed: number): void;
  getMotorSpeed(): number;
  getMotorTorque(invDt: number): number;
  getMaxMotorTorque(): number;
  setLimitsEnabled(enable: boolean): void;
  areLimitsEnabled(): boolean;
  hasLimitsEnabled(): boolean;
  setUpperLimit(limit: number): void;
  setLowerLimit(limit: number): void;
  setLimits(lower: number, upper: number): void;
  getLowerLimit(): number;
  getUpperLimit(): number;
  getLimits(): [lower: number, upper: number];
  getReferenceAngle(): number;
}

export interface RopeJoint extends Joint {
  getMaxLength(): number;
  setMaxLength(length: number): void;
}

export interface WeldJoint extends Joint {
  setFrequency(frequency: number): void;
  getFrequency(): number;
  setDampingRatio(ratio: number): void;
  getDampingRatio(): number;
  getReferenceAngle(): number;
}

export interface WheelJoint extends Joint {
  getJointTranslation(): number;
  getJointSpeed(): number;
  setMotorEnabled(enable: boolean): void;
  isMotorEnabled(): boolean;
  setMotorSpeed(speed: number): void;
  getMotorSpeed(): number;
  setMaxMotorTorque(torque: number): void;
  getMaxMotorTorque(): number;
  getMotorTorque(invDt: number): number;
  setSpringFrequency(frequency: number): void;
  getSpringFrequency(): number;
  setSpringDampingRatio(ratio: number): void;
  getSpringDampingRatio(): number;
  getAxis(): Vec2;
}

export interface LovePhysics {
  newWorld(gravityX?: number, gravityY?: number, sleep?: boolean): World;
  newBody(world: World, x?: number, y?: number, type?: BodyType): Body;
  newFixture(body: Body, shape: Shape, density?: number): Fixture;
  newCircleShape(radius: number): CircleShape;
  newCircleShape(x: number, y: number, radius: number): CircleShape;
  newRectangleShape(width: number, height: number): PolygonShape;
  newRectangleShape(x: number, y: number, width: number, height: number, angle?: number): PolygonShape;
  newEdgeShape(x1: number, y1: number, x2: number, y2: number): EdgeShape;
  newPolygonShape(points: PhysicsPointsInput): PolygonShape;
  newPolygonShape(...points: number[]): PolygonShape;
  newChainShape(loop: boolean, points: PhysicsPointsInput): ChainShape;
  newChainShape(loop: boolean, ...points: number[]): ChainShape;
  newDistanceJoint(
    body1: Body,
    body2: Body,
    x1: number,
    y1: number,
    x2: number,
    y2: number,
    collideConnected?: boolean
  ): DistanceJoint;
  newMouseJoint(body: Body, x: number, y: number): MouseJoint;
  newRevoluteJoint(body1: Body, body2: Body, xA: number, yA: number): RevoluteJoint;
  newRevoluteJoint(
    body1: Body,
    body2: Body,
    xA: number,
    yA: number,
    collideConnected: boolean
  ): RevoluteJoint;
  newRevoluteJoint(
    body1: Body,
    body2: Body,
    xA: number,
    yA: number,
    xB: number,
    yB: number,
    collideConnected?: boolean,
    referenceAngle?: number
  ): RevoluteJoint;
  newPrismaticJoint(
    body1: Body,
    body2: Body,
    xA: number,
    yA: number,
    axisX: number,
    axisY: number,
    collideConnected?: boolean
  ): PrismaticJoint;
  newPrismaticJoint(
    body1: Body,
    body2: Body,
    xA: number,
    yA: number,
    xB: number,
    yB: number,
    axisX: number,
    axisY: number,
    collideConnected?: boolean,
    referenceAngle?: number
  ): PrismaticJoint;
  newPulleyJoint(
    body1: Body,
    body2: Body,
    groundAnchor1X: number,
    groundAnchor1Y: number,
    groundAnchor2X: number,
    groundAnchor2Y: number,
    anchor1X: number,
    anchor1Y: number,
    anchor2X: number,
    anchor2Y: number,
    ratio?: number,
    collideConnected?: boolean
  ): PulleyJoint;
  newGearJoint(joint1: Joint, joint2: Joint, ratio?: number, collideConnected?: boolean): GearJoint;
  newFrictionJoint(
    body1: Body,
    body2: Body,
    xA: number,
    yA: number,
    collideConnected?: boolean
  ): FrictionJoint;
  newFrictionJoint(
    body1: Body,
    body2: Body,
    xA: number,
    yA: number,
    xB: number,
    yB: number,
    collideConnected?: boolean
  ): FrictionJoint;
  newWeldJoint(
    body1: Body,
    body2: Body,
    xA: number,
    yA: number,
    collideConnected?: boolean
  ): WeldJoint;
  newWeldJoint(
    body1: Body,
    body2: Body,
    xA: number,
    yA: number,
    xB: number,
    yB: number,
    collideConnected?: boolean,
    referenceAngle?: number
  ): WeldJoint;
  newWheelJoint(
    body1: Body,
    body2: Body,
    xA: number,
    yA: number,
    axisX: number,
    axisY: number,
    collideConnected?: boolean
  ): WheelJoint;
  newWheelJoint(
    body1: Body,
    body2: Body,
    xA: number,
    yA: number,
    xB: number,
    yB: number,
    axisX: number,
    axisY: number,
    collideConnected?: boolean
  ): WheelJoint;
  newRopeJoint(
    body1: Body,
    body2: Body,
    x1: number,
    y1: number,
    x2: number,
    y2: number,
    maxLength: number,
    collideConnected?: boolean
  ): RopeJoint;
  newMotorJoint(body1: Body, body2: Body): MotorJoint;
  newMotorJoint(
    body1: Body,
    body2: Body,
    correctionFactor: number,
    collideConnected?: boolean
  ): MotorJoint;
  getDistance(
    fixtureA: Fixture,
    fixtureB: Fixture
  ): [distance: number, x1: number, y1: number, x2: number, y2: number];
  setMeter(scale: number): void;
  getMeter(): number;
}

// ---------------------------------------------------------------------------
// love.thread
// ---------------------------------------------------------------------------

export interface Channel extends LoveObject {
  push(value: LoveVariant): number;
  supply(value: LoveVariant, timeout?: number): boolean;
  pop(): LoveVariant | null;
  demand(timeout?: number): LoveVariant | null;
  peek(): LoveVariant | null;
  getCount(): number;
  hasRead(id: number): boolean;
  clear(): void;
  performAtomic<T>(fn: (channel: Channel, ...args: any[]) => T, ...args: any[]): T;
}

export type ThreadSource = string | File | FileData | LoveData;

export interface LoveThread extends LoveObject {
  start(...args: unknown[]): void;
  wait(): void;
  waitAsync(): Promise<void>;
  getError(): string | null;
  isRunning(): boolean;
}

export interface LoveThreadModule {
  newChannel(): Channel;
  getChannel(name: string): Channel;
  newThread(source: ThreadSource): LoveThread;
}

// ---------------------------------------------------------------------------
// enet
// ---------------------------------------------------------------------------

export type ENetPacketFlag = "reliable" | "unreliable" | "unsequenced";

export type ENetPeerState =
  | "disconnected"
  | "connecting"
  | "acknowledging_connect"
  | "connection_pending"
  | "connection_succeeded"
  | "connected"
  | "disconnect_later"
  | "disconnecting"
  | "acknowledging_disconnect"
  | "zombie"
  | "unknown";

export type ENetEvent =
  | { type: "connect"; peer: ENetPeer; data: number }
  | { type: "disconnect"; peer: ENetPeer; data: number }
  | {
      type: "receive";
      peer: ENetPeer;
      data: string;
      dataBuffer: Uint8Array;
      channel: number;
    };

export interface ENetHost {
  service(timeout?: number): ENetEvent | null;
  check_events(): ENetEvent | null;
  compress_with_range_coder(): boolean;
  connect(address: string, channelCount?: number, data?: number): ENetPeer;
  flush(): void;
  broadcast(data: BinaryData, channel?: number, flags?: ENetPacketFlag): void;
  channel_limit(limit: number): void;
  bandwidth_limit(incoming: number, outgoing: number): void;
  get_socket_address(): string;
  total_sent_data(): number;
  total_received_data(): number;
  service_time(): number;
  peer_count(): number;
  get_peer(index: number): ENetPeer;
  destroy(): void;
}

export interface ENetPeer {
  connect_id(): number;
  disconnect(data?: number): void;
  disconnect_now(data?: number): void;
  disconnect_later(data?: number): void;
  index(): number;
  ping(): void;
  ping_interval(interval?: number): number;
  reset(): void;
  send(data: BinaryData, channel?: number, flags?: ENetPacketFlag): number;
  state(): ENetPeerState;
  receive(): [data: string, channel: number] | null;
  round_trip_time(time?: number): number;
  last_round_trip_time(time?: number): number;
  throttle_configure(interval: number, acceleration: number, deceleration: number): void;
  timeout(
    timeoutLimit?: number,
    timeoutMinimum?: number,
    timeoutMaximum?: number
  ): [timeoutLimit: number, timeoutMinimum: number, timeoutMaximum: number];
  toString(): string;
}

export interface LoveEnet {
  host_create(
    address?: string | null,
    peerCount?: number,
    channelCount?: number,
    inBandwidth?: number,
    outBandwidth?: number
  ): ENetHost;
  linked_version(): string;
}

export declare const enet: LoveEnet;

// ---------------------------------------------------------------------------
// socket (compat shim, packages/love/src/compat/socket.ts)
// ---------------------------------------------------------------------------

export interface CompatUdpSocket {
  settimeout(timeout: number): number;
  setsockname(address: string, port: number): Promise<[number | null, string?]>;
  setpeername(address: string, port: number): [number | null, string?];
  sendto(datagram: string | Uint8Array, ip: string, port: number): Promise<[number | null, string?]>;
  send(datagram: string | Uint8Array): Promise<[number | null, string?]>;
  receivefrom(): [string, string, number] | [null, string];
  receive(): [string] | [null, string];
  getsockname(): [string, number] | [null, string];
  close(): void;
}

export interface CompatTcpSocket {
  connect(host: string, port: number): Promise<[number | null, string?]>;
  send(data: string | Uint8Array): Promise<[number | null, string?]>;
  receive(pattern?: string | number): [string | null, string?];
  settimeout(timeout: number): number;
  close(): void;
}

export interface LoveCompatSocket {
  readonly _VERSION: string;
  gettime(): number;
  sleep(seconds: number): void;
  dns: {
    gethostname(): string;
    toip(address: string): Promise<[string, { name: string; ip: string[] }] | [null, string]>;
    tohostname(ip: string): Promise<[string, { name: string; alias: string[] }] | [null, string]>;
  };
  udp(): CompatUdpSocket;
  tcp(): CompatTcpSocket;
}

export declare function gettime(): number;
export declare function sleep(seconds: number): void;
export declare const dns: LoveCompatSocket["dns"];
export declare function udp(): CompatUdpSocket;
export declare function tcp(): CompatTcpSocket;
export declare const socket: LoveCompatSocket;

// ---------------------------------------------------------------------------
// utf8 (compat shim, packages/love/src/compat/utf8.ts)
// ---------------------------------------------------------------------------

export interface LoveCompatUtf8 {
  readonly charpattern: string;
  char(...codepoints: number[]): string;
  codes(s: string): IterableIterator<[number, number]>;
  codepoint(s: string, i?: number, j?: number): number[];
  len(s: string, i?: number, j?: number): number | [null, number];
  offset(s: string, n: number, i?: number): number | null;
}

export declare const charpattern: string;
export declare function char(...codepoints: number[]): string;
export declare function codes(s: string): IterableIterator<[number, number]>;
export declare function codepoint(s: string, i?: number, j?: number): number[];
export declare function len(s: string, i?: number, j?: number): number | [null, number];
export declare function offset(s: string, n: number, i?: number): number | null;
export declare const utf8: LoveCompatUtf8;
