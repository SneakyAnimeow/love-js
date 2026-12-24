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

// Port of love/src/modules/graphics/wrap_Graphics.lua

export interface NewVideoSettings {
  audio?: boolean;
  dpiscale?: number;
}

export function initGraphicsVideo(love: any, graphics: any): void {
  graphics.newVideo = function newVideo(file: any, settings?: NewVideoSettings | boolean): any {
    let opts: NewVideoSettings = {};
    if (settings !== undefined && settings !== null) {
      if (typeof settings === "boolean") {
        // Compatibility with older LÖVE 0.10 signature newVideo(file, loadaudio)
        opts = { audio: settings };
      } else if (typeof settings === "object") {
        opts = settings;
      } else {
        throw new TypeError("bad argument #2 to newVideo (expected object)");
      }
    }

    const video = graphics._newVideo(file, opts.dpiscale);
    let source: any = null;
    let success = false;

    if (opts.audio !== false && love.audio) {
      try {
        source = love.audio.newSource(video.getStream().getFilename(), "stream");
        success = true;
      } catch {
        success = false;
      }
    }

    if (success && source) {
      video.setSource(source);
    } else if (opts.audio === true) {
      if (love.audio) {
        throw new Error("Video had no audio track");
      } else {
        throw new Error("love.audio was not loaded");
      }
    } else {
      video.getStream().setSync();
    }

    return video;
  };
}
