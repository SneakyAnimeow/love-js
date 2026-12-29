/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

export type * from "./love-base.js";
export type * from "./love-graphics-math.js";
export type * from "./love-core-extra.js";
export type * from "./love-d3.js";

import type {
  LoveDataModule,
  LoveMathModule,
  LoveImageModule,
  LoveFontModule,
  LoveWindowModule,
  LoveGraphicsModule,
} from "./love-graphics-math.js";
import type { LoveD3Module } from "./love-d3.js";

import type {
  LoveFilesystem,
  LoveTimer,
  LoveSystem,
  LoveEvent,
  LoveKeyboard,
  LoveMouse,
  LoveJoystick,
  LoveTouch,
  LoveSound,
  LoveAudio,
  LoveVideo,
  LovePhysics,
  LoveThreadModule,
  LoveEnet,
  LoveCompatSocket,
  LoveCompatUtf8,
  KeyConstant,
  Scancode,
  Joystick,
  DroppedFile,
  LoveThread,
} from "./love-core-extra.js";

export interface LoveWindowConfig {
  title?: string;
  icon?: string | null;
  width: number;
  height: number;
  x: number | null;
  y: number | null;
  minwidth: number;
  minheight: number;
  fullscreen: boolean;
  fullscreentype: "desktop" | "exclusive";
  display: number;
  vsync: number | boolean;
  msaa: number;
  stencil?: boolean;
  depth?: number | boolean;
  borderless: boolean;
  resizable: boolean;
  centered: boolean;
  highdpi: boolean;
  usedpiscale: boolean;
}

export interface LoveModulesConfig {
  audio: boolean;
  data: boolean;
  event: boolean;
  font: boolean;
  graphics: boolean;
  image: boolean;
  joystick: boolean;
  keyboard: boolean;
  math: boolean;
  mouse: boolean;
  physics: boolean;
  sound: boolean;
  system: boolean;
  thread: boolean;
  timer: boolean;
  touch: boolean;
  video: boolean;
  window: boolean;
  d3: boolean;
  [name: string]: boolean;
}

export interface LoveConfig {
  title: string;
  version: string;
  window: LoveWindowConfig | null;
  modules: LoveModulesConfig;
  audio: { mixwithsystem: boolean; mic: boolean };
  console: boolean;
  identity: string | false;
  appendidentity: boolean;
  externalstorage: boolean;
  accelerometerjoystick: boolean;
  gammacorrect: boolean;
}

export interface LoveModuleMap {
  data: LoveDataModule;
  filesystem: LoveFilesystem;
  timer: LoveTimer;
  system: LoveSystem;
  event: LoveEvent;
  window: LoveWindowModule;
  keyboard: LoveKeyboard;
  mouse: LoveMouse;
  joystick: LoveJoystick;
  touch: LoveTouch;
  sound: LoveSound;
  audio: LoveAudio;
  image: LoveImageModule;
  video: LoveVideo;
  font: LoveFontModule;
  graphics: LoveGraphicsModule;
  math: LoveMathModule;
  physics: LovePhysics;
  thread: LoveThreadModule;
  enet: LoveEnet;
  d3: LoveD3Module;
}

export interface Love {
  readonly _version: string;
  readonly _version_major: number;
  readonly _version_minor: number;
  readonly _version_revision: number;
  readonly _version_codename: string;
  readonly _os: "OS X" | "Windows" | "Linux" | "Android" | "iOS";

  getVersion(): [major: number, minor: number, revision: number, codename: string];
  isVersionCompatible(version: string): boolean;
  isVersionCompatible(major: number, minor: number, revision?: number): boolean;
  setDeprecationOutput(enable: boolean): void;
  hasDeprecationOutput(): boolean;

  openModule<K extends keyof LoveModuleMap>(name: K): LoveModuleMap[K];
  openModule(name: string): unknown;
  bootAndRun(argv?: string[]): Promise<number>;

  // Core modules
  data: LoveDataModule;
  filesystem: LoveFilesystem;
  timer: LoveTimer;
  system: LoveSystem;
  event: LoveEvent;
  window: LoveWindowModule;
  keyboard: LoveKeyboard;
  mouse: LoveMouse;
  joystick: LoveJoystick;
  touch: LoveTouch;
  sound: LoveSound;
  audio: LoveAudio;
  image: LoveImageModule;
  video: LoveVideo;
  font: LoveFontModule;
  graphics: LoveGraphicsModule;
  math: LoveMathModule;
  physics: LovePhysics;
  thread: LoveThreadModule;
  enet?: LoveEnet;
  d3: LoveD3Module;
  "3d": LoveD3Module;

  // Game callbacks
  conf?: (t: LoveConfig) => void;
  load?: (arg: string[], unfilteredArg: string[]) => void | Promise<void>;
  update?: (dt: number) => void;
  draw?: () => void;
  quit?: () => boolean | void;
  keypressed?: (key: KeyConstant, scancode: Scancode, isrepeat: boolean) => void;
  keyreleased?: (key: KeyConstant, scancode: Scancode) => void;
  textinput?: (text: string) => void;
  textedited?: (text: string, start: number, length: number) => void;
  mousepressed?: (x: number, y: number, button: number, istouch: boolean, presses: number) => void;
  mousereleased?: (x: number, y: number, button: number, istouch: boolean, presses: number) => void;
  mousemoved?: (x: number, y: number, dx: number, dy: number, istouch: boolean) => void;
  wheelmoved?: (x: number, y: number) => void;
  touchpressed?: (id: number, x: number, y: number, dx: number, dy: number, pressure: number) => void;
  touchreleased?: (id: number, x: number, y: number, dx: number, dy: number, pressure: number) => void;
  touchmoved?: (id: number, x: number, y: number, dx: number, dy: number, pressure: number) => void;
  joystickpressed?: (joystick: Joystick, button: number) => void;
  joystickreleased?: (joystick: Joystick, button: number) => void;
  joystickaxis?: (joystick: Joystick, axis: number, value: number) => void;
  joystickhat?: (joystick: Joystick, hat: number, direction: string) => void;
  gamepadpressed?: (joystick: Joystick, button: string) => void;
  gamepadreleased?: (joystick: Joystick, button: string) => void;
  gamepadaxis?: (joystick: Joystick, axis: string, value: number) => void;
  joystickadded?: (joystick: Joystick) => void;
  joystickremoved?: (joystick: Joystick) => void;
  focus?: (focused: boolean) => void;
  mousefocus?: (focused: boolean) => void;
  visible?: (visible: boolean) => void;
  resize?: (w: number, h: number) => void;
  filedropped?: (file: DroppedFile) => void;
  directorydropped?: (path: string) => void;
  lowmemory?: () => void;
  displayrotated?: (index: number, orientation: string) => void;
  threaderror?: (thread: LoveThread | string, errorstr: string) => void;
  errorhandler?: (msg: unknown) => (() => number | string | undefined) | undefined;
  errhand?: (msg: unknown) => (() => number | string | undefined) | undefined;
  run?: () => Promise<() => number | string | undefined>;
}

export declare function bootAndRun(love: Love, rawArgv?: string[]): Promise<number>;
export declare const socket: LoveCompatSocket;
export declare const utf8: LoveCompatUtf8;
declare const love: Love;
export default love;

declare global {
  // eslint-disable-next-line no-var
  var love: Love;
}
