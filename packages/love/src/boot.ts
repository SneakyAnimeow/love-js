/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 *
 * Ported from LÖVE 11.5 Lua scripts, which are:
 * Copyright (c) 2006-2024 LOVE Development Team
 * Licensed under the zlib License (see license.txt).
 */

// Port of love/src/modules/love/boot.lua

import { spawn } from "node:child_process";
import { createPathAndArg } from "./arg.ts";
import { installDefaultCallbacks, type StepFn } from "./callbacks.ts";
import { importFromPhysfs, installPhysfsModuleHooks } from "./loader.ts";
import { installNoGame } from "./nogame.ts";

export interface LoveConfig {
  title: string;
  version: string;
  window: {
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
  } | null;
  modules: Record<string, boolean>;
  audio: { mixwithsystem: boolean; mic: boolean };
  console: boolean;
  identity: string | false;
  appendidentity: boolean;
  externalstorage: boolean;
  accelerometerjoystick: boolean;
  gammacorrect: boolean;
}

const SUPPORTED_MODULES = new Set([
  "data",
  "timer",
  "event",
  "keyboard",
  "joystick",
  "mouse",
  "touch",
  "sound",
  "system",
  "audio",
  "image",
  "video",
  "font",
  "window",
  "graphics",
  "math",
  "physics",
  "thread",
  "d3",
]);

function createDefaultConfig(love: any): LoveConfig {
  return {
    title: "Untitled",
    version: love._version,
    window: {
      width: 800,
      height: 600,
      x: null,
      y: null,
      minwidth: 1,
      minheight: 1,
      fullscreen: false,
      fullscreentype: "desktop",
      display: 1,
      vsync: 1,
      msaa: 0,
      borderless: false,
      resizable: false,
      centered: true,
      highdpi: false,
      usedpiscale: true,
    },
    modules: {
      data: true,
      event: true,
      keyboard: true,
      mouse: true,
      timer: true,
      joystick: true,
      touch: true,
      image: true,
      graphics: true,
      audio: true,
      math: true,
      physics: true,
      sound: true,
      system: true,
      font: true,
      thread: true,
      window: true,
      video: true,
      d3: true,
    },
    audio: { mixwithsystem: true, mic: false },
    console: false,
    identity: false,
    appendidentity: false,
    externalstorage: false,
    accelerometerjoystick: true,
    gammacorrect: false,
  };
}

export async function bootAndRun(love: any, rawArgv: string[] = process.argv.slice(2)): Promise<number> {
  createPathAndArg(love);
  installDefaultCallbacks(love, rawArgv);

  let noGameCode = false;
  let invalidGamePath: string | null = null;

  love.boot = function () {
    love.openModule("filesystem");
    love.filesystem.init(process.execPath);

    love.arg.parseOptions(rawArgv);
    const o = love.arg.options;
    const isFused = Boolean(o.fused.set);
    love.filesystem.setFused(isFused);
    love.setDeprecationOutput(!love.filesystem.isFused());

    let canHasGame = false;
    let identity = "";

    if (o.game.set && o.game.arg && o.game.arg[0]) {
      let nouri = o.game.arg[0];
      if (nouri.startsWith("file://")) {
        nouri = decodeURIComponent(nouri.slice(7));
      }
      const fullSource = love.path.getFull(nouri);
      try {
        love.filesystem.setSource(fullSource);
        canHasGame = true;
      } catch {
        canHasGame = false;
        invalidGamePath = fullSource;
      }
      identity = love.path.leaf(fullSource);
    } else {
      identity = "lovegame";
    }

    const realDir =
      love.filesystem.getRealDirectory("main.ts") ??
      love.filesystem.getRealDirectory("main.js");
    if (realDir) {
      identity = love.path.leaf(realDir);
    }

    identity = identity.replace(/^\.+/, "").replace(/\.[^.]+$/, "").replace(/\./g, "_");
    if (!identity.length) identity = "lovegame";

    try {
      love.filesystem.setIdentity(identity, true);
    } catch {
      // Non-fatal during early boot.
    }

    const hasEntry = Boolean(
      love.filesystem.getInfo("main.ts") ||
        love.filesystem.getInfo("main.js") ||
        love.filesystem.getInfo("conf.ts") ||
        love.filesystem.getInfo("conf.js")
    );
    if (canHasGame && !hasEntry) {
      noGameCode = true;
    }

    installPhysfsModuleHooks(love);

    const hasProgrammaticCallbacks = Boolean(
      love.load || love.update || love.draw || love.conf
    );
    if (!canHasGame && !invalidGamePath && !hasProgrammaticCallbacks) {
      installNoGame(love);
    }
  };

  love.init = async function () {
    const c = createDefaultConfig(love);

    let confErr: unknown = null;
    if (!love.conf && (love.filesystem.getInfo("conf.ts") || love.filesystem.getInfo("conf.js"))) {
      try {
        const mod = await importFromPhysfs(love, "conf");
        if (mod && typeof mod.conf === "function" && !love.conf) {
          love.conf = mod.conf;
        }
      } catch (e) {
        confErr = e;
      }
    }

    if (love.conf && !confErr) {
      try {
        love.conf(c);
      } catch (e) {
        confErr = e;
      }
    }

    if (love._setGammaCorrect) {
      love._setGammaCorrect(c.gammacorrect);
    }

    const moduleOrder = [
      "data",
      "timer",
      "event",
      "keyboard",
      "joystick",
      "mouse",
      "touch",
      "sound",
      "system",
      "audio",
      "image",
      "video",
      "font",
      "window",
      "graphics",
      "math",
      "physics",
      "thread",
      "d3",
    ];
    for (const name of moduleOrder) {
      if (c.modules[name] && SUPPORTED_MODULES.has(name)) {
        love.openModule(name);
      }
    }

    if (love.audio && love.audio.setMixWithSystem && c.audio) {
      love.audio.setMixWithSystem(Boolean(c.audio.mixwithsystem));
    }

    if (love.event) {
      love.createhandlers();
    }

    if (confErr) throw confErr;

    if (c.window && c.modules.window && love.window) {
      love.window.setTitle(c.window.title ?? c.title);
      const effectiveDepth =
        c.window.depth !== undefined ? c.window.depth : c.modules.d3 ? 24 : false;
      const ok = love.window.setMode(c.window.width, c.window.height, {
        fullscreen: c.window.fullscreen,
        fullscreentype: c.window.fullscreentype,
        vsync: c.window.vsync,
        msaa: c.window.msaa,
        stencil: c.window.stencil,
        depth: effectiveDepth,
        resizable: c.window.resizable,
        minwidth: c.window.minwidth,
        minheight: c.window.minheight,
        borderless: c.window.borderless,
        centered: c.window.centered,
        display: c.window.display,
        highdpi: c.window.highdpi,
        usedpiscale: c.window.usedpiscale,
        x: c.window.x,
        y: c.window.y,
      });
      if (!ok) throw new Error("Could not set window mode");
      if (c.window.icon && love.image) {
        love.window.setIcon(love.image.newImageData(c.window.icon));
      }
    }

    if (love.event) {
      love.event.pump();
      love.event.pump();
    }

    if (love.timer) {
      love.timer.step();
    }

    if (love.filesystem) {
      love.filesystem._setAndroidSaveExternal(c.externalstorage);
      love.filesystem.setIdentity(c.identity || love.filesystem.getIdentity(), c.appendidentity);
      const mainMod = await importFromPhysfs(love, "main");
      if (mainMod) {
        // Also support named ESM exports (export function load/update/draw/keypressed/...)
        for (const key of [
          "load",
          "update",
          "draw",
          "quit",
          "keypressed",
          "keyreleased",
          "textinput",
          "mousepressed",
          "mousereleased",
          "mousemoved",
          "wheelmoved",
          "resize",
          "focus",
          "visible",
        ]) {
          if (typeof mainMod[key] === "function" && !love[key]) {
            love[key] = mainMod[key];
          }
        }
      }
    }

    if (noGameCode) {
      throw new Error(
        "No code to run\nYour game might be packaged incorrectly.\nMake sure main.ts or main.js is at the top level."
      );
    }
    if (invalidGamePath) {
      throw new Error(
        `Cannot load game at path '${invalidGamePath}'.\nMake sure a folder or .love archive exists at the specified path.`
      );
    }
  };

  let inError = false;
  let stepFn: StepFn | undefined;

  const enterErrorHandler = (err: unknown) => {
    const handler = !inError ? (love.errorhandler ?? love.errhand) : undefined;
    inError = true;
    if (typeof handler === "function") {
      stepFn = handler(err);
    } else {
      console.error(err);
      stepFn = undefined;
    }
  };

  try {
    love.boot();
  } catch (err) {
    console.error(err);
    return 1;
  }

  try {
    await love.init();
    stepFn = await love.run();
  } catch (err) {
    enterErrorHandler(err);
  }

  // Cooperative libuv frame loop: yields between frames so timers, fetch, sockets, and workers run freely.
  const exitValue = await new Promise<number | string>((resolve) => {
    const scheduleNext = () => {
      const vsyncOn = Boolean(love.window && love.window.isOpen() && love.window.getVSync() !== 0);
      if (vsyncOn && !inError) {
        setImmediate(tick);
      } else {
        setTimeout(tick, inError ? 100 : 1);
      }
    };

    const tick = () => {
      if (!stepFn) {
        resolve(1);
        return;
      }
      try {
        const result = stepFn();
        if (result !== undefined) {
          resolve(result);
          return;
        }
      } catch (err) {
        enterErrorHandler(err);
        if (!stepFn) {
          resolve(1);
          return;
        }
      }
      scheduleNext();
    };

    scheduleNext();
  });

  if (love.window && love.window.isOpen()) {
    love.window.close();
  }

  if (exitValue === "restart") {
    const child = spawn(process.execPath, process.argv.slice(1), {
      stdio: "inherit",
    });
    return new Promise<number>((resolve) => {
      child.on("exit", (code) => resolve(code ?? 0));
    });
  }

  return typeof exitValue === "number" ? exitValue : 0;
}
