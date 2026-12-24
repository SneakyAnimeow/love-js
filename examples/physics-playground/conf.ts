/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import type { LoveConfig } from "love";

export function conf(t: LoveConfig): void {
  t.title = "love-js Physics Playground";
  t.window!.width = 640;
  t.window!.height = 480;
  t.window!.vsync = 1;
}
