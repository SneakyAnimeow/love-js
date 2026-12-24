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

// Port of love/src/modules/love/arg.lua

export interface ArgOption {
  a: number;
  set?: boolean;
  arg?: string[];
}

export function createPathAndArg(love: any) {
  const path = {
    normalslashes(p: string): string {
      return p.replace(/\\/g, "/");
    },
    endslash(p: string): string {
      return p.endsWith("/") ? p : `${p}/`;
    },
    abs(p: string): boolean {
      const tmp = path.normalslashes(p);
      return tmp.startsWith("/") || /^[A-Za-z]:/.test(tmp);
    },
    getFull(p: string): string {
      if (path.abs(p)) {
        return path.normalslashes(p);
      }
      let cwd = love.filesystem.getWorkingDirectory();
      cwd = path.endslash(path.normalslashes(cwd));
      const full = cwd + path.normalslashes(p);
      return full.endsWith("/.") ? full.slice(0, -2) : full;
    },
    leaf(p: string): string {
      const norm = path.normalslashes(p).replace(/\/+$/, "");
      const idx = norm.lastIndexOf("/");
      return idx >= 0 ? norm.slice(idx + 1) : norm;
    },
  };

  const arg: {
    options: Record<string, ArgOption>;
    optionIndices: Set<number>;
    parseOption(m: ArgOption, i: number, argv: string[]): number;
    parseOptions(argv: string[]): void;
    parseGameArguments(argv: string[]): string[];
  } = {
    options: {
      console: { a: 0 },
      fused: { a: 0 },
      game: { a: 1 },
    },
    optionIndices: new Set<number>(),

    parseOption(m: ArgOption, i: number, argv: string[]): number {
      m.set = true;
      if (m.a > 0) {
        m.arg = [];
        for (let j = i; j < i + m.a; j++) {
          arg.optionIndices.add(j);
          if (argv[j] !== undefined) m.arg.push(argv[j]);
        }
      }
      return m.a;
    },

    parseOptions(argv: string[]): void {
      // Reset state for clean parsing.
      arg.optionIndices.clear();
      for (const opt of Object.values(arg.options)) {
        opt.set = false;
        opt.arg = undefined;
      }

      let gameIdx: number | undefined;
      let i = 0;
      while (i < argv.length) {
        const current = argv[i];
        if (current === "--") {
          arg.optionIndices.add(i);
          if (gameIdx === undefined) gameIdx = i + 1;
          break;
        }
        const match = current.match(/^--(.+)/);
        if (match && arg.options[match[1]] && !arg.options[match[1]].set) {
          arg.optionIndices.add(i);
          i += arg.parseOption(arg.options[match[1]], i + 1, argv);
        } else if (gameIdx === undefined) {
          gameIdx = i;
        }
        i++;
      }

      if (!arg.options.game.set && gameIdx !== undefined && argv[gameIdx] !== undefined) {
        arg.parseOption(arg.options.game, gameIdx, argv);
      }
    },

    parseGameArguments(argv: string[]): string[] {
      const out: string[] = [];
      for (let i = 0; i < argv.length; i++) {
        if (!arg.optionIndices.has(i)) {
          out.push(argv[i]);
        }
      }
      return out;
    },
  };

  love.path = path;
  love.arg = arg;
}
