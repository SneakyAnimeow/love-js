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

// Port of love/src/modules/love/callbacks.lua (libuv-cooperative for Node.js)

export type StepFn = () => number | string | undefined;

export function createHandlers(love: any): void {
  const table: Record<string, (...args: any[]) => any> = {
    keypressed(b, s, r) {
      if (love.keypressed) return love.keypressed(b, s, r);
    },
    keyreleased(b, s) {
      if (love.keyreleased) return love.keyreleased(b, s);
    },
    textinput(t) {
      if (love.textinput) return love.textinput(t);
    },
    textedited(t, s, l) {
      if (love.textedited) return love.textedited(t, s, l);
    },
    mousemoved(x, y, dx, dy, t) {
      if (love.mousemoved) return love.mousemoved(x, y, dx, dy, t);
    },
    mousepressed(x, y, b, t, c) {
      if (love.mousepressed) return love.mousepressed(x, y, b, t, c);
    },
    mousereleased(x, y, b, t, c) {
      if (love.mousereleased) return love.mousereleased(x, y, b, t, c);
    },
    wheelmoved(x, y) {
      if (love.wheelmoved) return love.wheelmoved(x, y);
    },
    touchpressed(id, x, y, dx, dy, p) {
      if (love.touchpressed) return love.touchpressed(id, x, y, dx, dy, p);
    },
    touchreleased(id, x, y, dx, dy, p) {
      if (love.touchreleased) return love.touchreleased(id, x, y, dx, dy, p);
    },
    touchmoved(id, x, y, dx, dy, p) {
      if (love.touchmoved) return love.touchmoved(id, x, y, dx, dy, p);
    },
    joystickpressed(j, b) {
      if (love.joystickpressed) return love.joystickpressed(j, b);
    },
    joystickreleased(j, b) {
      if (love.joystickreleased) return love.joystickreleased(j, b);
    },
    joystickaxis(j, a, v) {
      if (love.joystickaxis) return love.joystickaxis(j, a, v);
    },
    joystickhat(j, h, v) {
      if (love.joystickhat) return love.joystickhat(j, h, v);
    },
    gamepadpressed(j, b) {
      if (love.gamepadpressed) return love.gamepadpressed(j, b);
    },
    gamepadreleased(j, b) {
      if (love.gamepadreleased) return love.gamepadreleased(j, b);
    },
    gamepadaxis(j, a, v) {
      if (love.gamepadaxis) return love.gamepadaxis(j, a, v);
    },
    joystickadded(j) {
      if (love.joystickadded) return love.joystickadded(j);
    },
    joystickremoved(j) {
      if (love.joystickremoved) return love.joystickremoved(j);
    },
    focus(f) {
      if (love.focus) return love.focus(f);
    },
    mousefocus(f) {
      if (love.mousefocus) return love.mousefocus(f);
    },
    visible(v) {
      if (love.visible) return love.visible(v);
    },
    quit() {
      return;
    },
    threaderror(t, err) {
      if (love.threaderror) return love.threaderror(t, err);
    },
    resize(w, h) {
      if (love.resize) return love.resize(w, h);
    },
    filedropped(f) {
      if (love.filedropped) return love.filedropped(f);
    },
    directorydropped(dir) {
      if (love.directorydropped) return love.directorydropped(dir);
    },
    lowmemory() {
      if (love.lowmemory) love.lowmemory();
    },
    displayrotated(display, orient) {
      if (love.displayrotated) return love.displayrotated(display, orient);
    },
  };

  love.handlers = new Proxy(table, {
    get(target, prop: string) {
      if (prop in target) return target[prop];
      return () => {
        throw new Error(`Unknown event: ${String(prop)}`);
      };
    },
  });
}

export function installDefaultCallbacks(love: any, rawArgv: string[]): void {
  love.createhandlers = () => createHandlers(love);

  love.threaderror = (t: any, err: string) => {
    throw new Error(`Thread error (${String(t)})\n\n${err}`);
  };

  love.run = async function (): Promise<StepFn> {
    if (love.load) {
      await love.load(love.arg.parseGameArguments(rawArgv), rawArgv);
    }

    // Don't include love.load time in first frame dt.
    if (love.timer) love.timer.step();

    let dt = 0;

    return function step(): number | string | undefined {
      if (love.event) {
        love.event.pump();
        for (const ev of love.event.poll()) {
          const [name, a, b, c, d, e, f] = ev;
          if (name === "quit") {
            if (!love.quit || !love.quit()) {
              return a ?? 0;
            }
          }
          love.handlers[name](a, b, c, d, e, f);
        }
      }

      if (love.timer) dt = love.timer.step();
      if (love.update) love.update(dt);

      if (love.graphics && love.graphics.isActive()) {
        love.graphics.origin();
        love.graphics.clear(...love.graphics.getBackgroundColor());
        if (love.draw) love.draw();
        love.graphics.present();
      }

      return undefined;
    };
  };

  love.errorhandler = function (err: unknown): StepFn | undefined {
    const message = err instanceof Error ? err.stack ?? err.message : String(err);
    console.error(`Error:\n${message}`);

    if (!love.window || !love.graphics || !love.event) {
      return undefined;
    }

    if (!love.graphics.isCreated() || !love.window.isOpen()) {
      try {
        if (!love.window.setMode(800, 600)) return undefined;
      } catch {
        return undefined;
      }
    }

    if (love.mouse) {
      love.mouse.setVisible(true);
      love.mouse.setGrabbed(false);
      love.mouse.setRelativeMode(false);
      if (love.mouse.isCursorSupported()) love.mouse.setCursor();
    }

    love.graphics.reset();
    love.graphics.setNewFont(14);
    love.graphics.setColor(1, 1, 1, 1);
    love.graphics.origin();

    let displayText = `Error\n\n${message}`;
    const fullErrorText = displayText;
    if (love.system) {
      displayText += "\n\nPress Ctrl+C or Cmd+C to copy this error, or Esc to quit";
    }

    const copyToClipboard = () => {
      if (!love.system) return;
      love.system.setClipboardText(fullErrorText);
      displayText += "\nCopied to clipboard!";
    };

    return function errorStep(): number | undefined {
      love.event.pump();
      for (const [e, a] of love.event.poll()) {
        if (e === "quit") return 1;
        if (e === "keypressed" && a === "escape") return 1;
        if (
          e === "keypressed" &&
          a === "c" &&
          love.keyboard &&
          love.keyboard.isDown("lctrl", "rctrl", "lgui", "rgui")
        ) {
          copyToClipboard();
        }
      }

      if (love.graphics.isActive()) {
        const pos = 70;
        love.graphics.clear(89 / 255, 157 / 255, 220 / 255, 1);
        love.graphics.printf(displayText, pos, pos, love.graphics.getWidth() - pos * 2);
        love.graphics.present();
      }
      return undefined;
    };
  };
}
