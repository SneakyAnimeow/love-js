/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

// Fallback "No Game" screen shown when LÖVE is launched without a game path.

const TAU = Math.PI * 2;

type Particle = {
  kind: 0 | 1 | 2 | 3; x: number; phase: number; speed: number; size: number;
  sway: number; swayFreq: number; spin: number; tilt: number; color: number;
};

function getVersionParts(love: any): string[] {
  try {
    const v = love.getVersion?.();
    if (Array.isArray(v) && v.length >= 3) return [`${v[0]}.${v[1]}.${v[2]}`, String(v[3] ?? "")];
    if (typeof v === "string" && v.length > 0) return [v, ""];
  } catch {
    // Fall back to the version field below.
  }
  return [String(love._version ?? "11.5"), ""];
}

// Precomputed points for a filled heart, centered near the origin.
const HEART_POINTS: Array<[number, number]> = Array.from({ length: 20 }, (_, i) => {
  const t = (i / 20) * TAU;
  const sx = 16 * Math.sin(t) ** 3 / 17;
  const sy = -(13 * Math.cos(t) - 5 * Math.cos(2 * t) - 2 * Math.cos(3 * t) - Math.cos(4 * t)) / 17;
  return [sx, sy - 0.35];
});

function createParticles(): Particle[] {
  let seed = 0x4c4f5645;
  const rand = (): number => {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return seed / 4294967296;
  };
  const colors = [0, 1, 2, 3, 1, 0, 4];
  return Array.from({ length: 20 }, (_, i): Particle => {
    const kind = (i % 4) as Particle["kind"];
    return {
      kind: i < 8 ? 0 : kind,
      x: rand(),
      phase: rand(),
      speed: 0.028 + rand() * 0.04,
      size: (kind === 0 ? 9 : 5) + rand() * 9,
      sway: 12 + rand() * 34,
      swayFreq: 0.4 + rand() * 0.7,
      spin: 0.25 + rand() * 0.6,
      tilt: 0.15 + rand() * 0.45,
      color: colors[i % colors.length],
    };
  });
}

function drawHeart(g: any, size: number): void {
  const verts: number[] = [];
  for (const [x, y] of HEART_POINTS) verts.push(x * size, y * size);
  g.polygon("fill", verts);
}

export function installNoGame(love: any): void {
  const [version, codename] = getVersionParts(love);
  const title = `LOVE ${version} (No Game)`;
  const versionLabel = codename ? `LOVE ${version} — ${codename}` : `LOVE ${version}`;
  const hint = "Pass a folder or .love archive: love-js ./my-game";
  const palette: Array<[number, number, number]> = [
    [1.0, 0.38, 0.54], [1.0, 0.72, 0.82], [0.45, 0.84, 1.0], [0.7, 0.62, 1.0], [1.0, 0.9, 0.58],
  ];
  const particles = createParticles();
  let time = 0;
  let compact = false;
  let fonts: { hero: any; title: any; body: any; small: any };

  love.load = function (): void {
    const g = love.graphics;
    const w = g.getWidth();
    const h = g.getHeight();
    compact = w < 560 || h < 420;
    if (love.window?.setTitle) love.window.setTitle(title);
    g.setBackgroundColor(0.035, 0.065, 0.16, 1);
    g.setLineWidth(2);
    fonts = {
      hero: g.newFont(compact ? 34 : 64),
      title: g.newFont(compact ? 13 : 17),
      body: g.newFont(compact ? 11 : 13),
      small: g.newFont(compact ? 10 : 11),
    };
    g.setColor(1, 1, 1, 1);
  };

  love.update = function (dt: number): void {
    if (Number.isFinite(dt) && dt > 0) time += Math.min(dt, 0.1);
  };

  love.keypressed = function (key: string): void {
    if (key === "escape") love.event.quit(0);
  };

  love.draw = function (): void {
    const g = love.graphics;
    const w = g.getWidth();
    const h = g.getHeight();

    // Deep-blue backdrop with soft corner glows.
    g.setColor(0.05, 0.1, 0.24, 0.65);
    g.circle("fill", w * 0.14, h * 0.9, Math.max(w, h) * 0.38);
    g.setColor(0.09, 0.16, 0.38, 0.45);
    g.circle("fill", w * 0.88, h * 0.1, Math.max(w, h) * 0.34);
    // Animated floating hearts and shapes.
    for (const p of particles) {
      const progress = (time * p.speed + p.phase) % 1;
      const fade = Math.sin(progress * Math.PI);
      const x = p.x * w + Math.sin(time * p.swayFreq * TAU + p.phase * TAU) * p.sway;
      const y = h + 40 - progress * (h + 80);
      const [r, gr, b] = palette[p.color];
      g.push();
      g.translate(x, y);
      g.rotate(Math.sin(time * p.spin + p.phase * TAU) * p.tilt + p.phase * TAU);
      g.setColor(r, gr, b, 0.16 + fade * 0.5);
      if (p.kind === 0) {
        drawHeart(g, p.size);
      } else if (p.kind === 1) {
        g.circle("line", 0, 0, p.size * 0.8);
      } else if (p.kind === 2) {
        g.rectangle("fill", -p.size * 0.55, -p.size * 0.55, p.size * 1.1, p.size * 1.1, 2, 2);
      } else {
        g.polygon("fill", [0, -p.size, p.size * 0.72, 0, 0, p.size, -p.size * 0.72, 0]);
      }
      g.pop();
    }

    // Centered "NO GAME" banner.
    const bw = Math.min(compact ? 380 : 620, w - 48), bh = compact ? 118 : 178;
    const bx = (w - bw) / 2, by = Math.max(20, (h - bh) / 2 - (compact ? 4 : 18));
    g.setColor(0, 0, 0, 0.3);
    g.rectangle("fill", bx + 6, by + 9, bw, bh, 18, 18);
    g.setColor(0.025, 0.055, 0.15, 0.94);
    g.rectangle("fill", bx, by, bw, bh, 18, 18);
    g.setColor(0.3, 0.62, 1.0, 0.9);
    g.rectangle("line", bx, by, bw, bh, 18, 18);
    // Pulsing accent bar and small heart on the banner's top edge.
    const pulse = 0.75 + Math.sin(time * 2.4) * 0.25;
    g.setColor(0.32, 0.78, 1.0, pulse);
    g.rectangle("fill", bx + bw / 2 - 42, by - 2, 84, 4, 2, 2);
    g.push();
    g.translate(bx + bw / 2, by);
    g.rotate(Math.sin(time * 1.8) * 0.14);
    g.setColor(1.0, 0.42, 0.58, 0.95);
    drawHeart(g, compact ? 9 : 12);
    g.pop();

    g.setFont(fonts.hero);
    g.setColor(0.01, 0.03, 0.1, 0.85);
    g.printf("NO GAME", bx + 2, by + (compact ? 21 : 38), bw, "center");
    g.setColor(1, 1, 1, 1);
    g.printf("NO GAME", bx, by + (compact ? 19 : 36), bw, "center");
    // Divider + version label.
    const dividerY = by + bh - (compact ? 42 : 58);
    g.setColor(0.3, 0.62, 1.0, 0.35);
    g.rectangle("fill", bx + 28, dividerY, bw - 56, 1);
    g.setFont(fonts.title);
    g.setColor(0.72, 0.88, 1.0, 1);
    g.printf(versionLabel, bx + 16, dividerY + 10, bw - 32, "center");
    // Usage hint below the banner.
    g.setFont(fonts.body);
    g.setColor(0.85, 0.92, 1.0, 0.95);
    g.printf(hint, 24, by + bh + (compact ? 18 : 28), w - 48, "center");
    // Footer via print, centered manually.
    g.setFont(fonts.small);
    g.setColor(0.62, 0.74, 0.95, 0.7 + Math.sin(time * 2.4) * 0.15);
    const footer = "Press Esc to quit";
    const fw = typeof fonts.small?.getWidth === "function" ? fonts.small.getWidth(footer) : footer.length * 6;
    g.print(footer, (w - fw) / 2, h - (compact ? 22 : 32));
    g.setColor(1, 1, 1, 1);
  };
}
