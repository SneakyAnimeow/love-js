import type { LoveConfig } from "love";

export function conf(t: LoveConfig): void {
  t.title = "love-js Physics Playground";
  t.window!.width = 640;
  t.window!.height = 480;
  t.window!.vsync = 1;
}
