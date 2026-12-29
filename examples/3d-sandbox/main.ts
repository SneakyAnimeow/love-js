/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import love, { type Canvas, type Font } from "@love-js/love";

type RGB = [number, number, number];

interface Vec3Like {
  x: number;
  y: number;
  z: number;
}

interface QuatLike {
  x: number;
  y: number;
  z: number;
  w: number;
}

interface D3Collider {
  getPosition(): Vec3Like;
  getOrientation(): QuatLike;
  setLinearVelocity(x: number, y: number, z: number): this;
  destroy(): void;
}

interface D3Joint {
  destroy(): void;
}

interface D3World {
  newBoxCollider(
    x: number,
    y: number,
    z: number,
    width?: number,
    height?: number,
    depth?: number,
    opts?: Record<string, unknown>
  ): D3Collider;
  newSphereCollider(
    x: number,
    y: number,
    z: number,
    radius?: number,
    opts?: Record<string, unknown>
  ): D3Collider;
  newDistanceJoint(
    a: D3Collider,
    b: D3Collider,
    anchorA?: [number, number, number],
    anchorB?: [number, number, number],
    opts?: { minDistance?: number; maxDistance?: number }
  ): D3Joint;
  setCallbacks(callbacks: {
    enter?: (a: D3Collider, b: D3Collider, contact: unknown) => void;
  }): this;
  update(dt: number): this;
  getColliderCount(): number;
}

interface D3MaterialOptions {
  baseColor?: [number, number, number, number?];
  metallic?: number;
  roughness?: number;
  emissive?: RGB;
  texture?: unknown;
  unlit?: boolean;
  doubleSided?: boolean;
}

interface D3Material {
  baseColor: [number, number, number, number?];
  roughness: number;
  metallic: number;
  texture: unknown;
  unlit: boolean;
  doubleSided: boolean;
}

interface D3Pass {
  setColor(r: number, g: number, b: number, a?: number): this;
  setMaterial(material: D3Material | null): this;
  box(
    x?: number,
    y?: number,
    z?: number,
    w?: number,
    h?: number,
    d?: number,
    qx?: QuatLike | number,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  sphere(x?: number, y?: number, z?: number, radius?: number): this;
  plane(x?: number, y?: number, z?: number, w?: number, d?: number): this;
  cylinder(
    x?: number,
    y?: number,
    z?: number,
    radius?: number,
    height?: number,
    qx?: QuatLike | number,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  billboard(
    texture: unknown,
    x: number,
    y: number,
    z: number,
    w?: number,
    h?: number,
    options?: { spherical?: boolean; alphaCutoff?: number }
  ): this;
  skybox(options?: {
    zenith?: RGB;
    horizon?: RGB;
    ground?: RGB;
    sunDir?: RGB;
    sunColor?: RGB;
  }): this;
  rotate(angleOrQuat: number | QuatLike, ax?: number, ay?: number, az?: number): this;
  push(): this;
  pop(): this;
  translate(x: number, y: number, z?: number): this;
}

interface D3Camera {
  screenToWorldRay(
    screenX: number,
    screenY: number,
    viewportW: number,
    viewportH: number
  ): { origin: Vec3Like; direction: Vec3Like };
}

interface D3OrbitController {
  target: Vec3Like;
  distance: number;
  azimuth: number;
  elevation: number;
  onMouseMoved(dx: number, dy: number, isDragging?: boolean): this;
  onWheelMoved(wheelY: number): this;
  update(dt?: number): this;
}

interface D3ShadowMap {
  setCenter(x: number, y: number, z: number): this;
}

interface D3ShadowHelper {
  box(
    x?: number,
    y?: number,
    z?: number,
    w?: number,
    h?: number,
    d?: number,
    qx?: QuatLike | number,
    qy?: number,
    qz?: number,
    qw?: number
  ): void;
  sphere(x?: number, y?: number, z?: number, radius?: number): void;
}

interface D3Module {
  physics: {
    newWorld(opts?: {
      gravity?: [number, number, number];
      allowSleep?: boolean;
      maxBodies?: number;
    }): D3World;
  };
  newCamera(opts?: {
    fov?: number;
    near?: number;
    far?: number;
    position?: [number, number, number];
    target?: [number, number, number];
  }): D3Camera;
  newOrbitController(
    camera: D3Camera,
    opts?: {
      target?: [number, number, number];
      distance?: number;
      azimuth?: number;
      elevation?: number;
      minDistance?: number;
      maxDistance?: number;
      sensitivity?: number;
      zoomSpeed?: number;
    }
  ): D3OrbitController;
  newMaterial(opts?: D3MaterialOptions): D3Material;
  newShadowMap(opts?: {
    resolution?: number;
    size?: number;
    near?: number;
    far?: number;
    bias?: number;
    normalBias?: number;
  }): D3ShadowMap;
  renderShadows(shadowMap: D3ShadowMap, drawCasters: (sp: D3ShadowHelper) => void): void;
  render(
    camera: D3Camera,
    opts: { clearColor?: [number, number, number, number?]; shadowMap?: D3ShadowMap },
    draw: (pass: D3Pass) => void
  ): void;
  clearLights(): unknown;
  addDirectionalLight(opts: {
    direction: [number, number, number];
    color: [number, number, number];
    intensity: number;
  }): unknown;
  addPointLight(opts: {
    position: [number, number, number];
    color: [number, number, number];
    intensity: number;
    range: number;
  }): unknown;
  setAmbientLight(sky: [number, number, number], ground?: [number, number, number]): unknown;
  setFog(opts: { color: [number, number, number]; start: number; end: number }): unknown;
}

const d3: D3Module = (love as any).d3;

// ---------------------------------------------------------------------------
// Scene constants
// ---------------------------------------------------------------------------

const FLOOR_SIZE = 24;
const WALL_HEIGHT = 1.6;
const WALL_THICKNESS = 0.5;
const WALL_CENTER = FLOOR_SIZE * 0.5 - WALL_THICKNESS * 0.5;
const MAX_DYNAMIC_BODIES = 140;
const CLICK_DRAG_THRESHOLD = 6;
const SUN_DIR: RGB = [-0.55, -1.0, -0.42];
const SKY_SUN_DIR: RGB = [0.55, 1.0, 0.42];
const FOG_COLOR: RGB = [0.55, 0.67, 0.82];

const PALETTE: readonly RGB[] = [
  [0.95, 0.30, 0.36],
  [0.98, 0.62, 0.20],
  [0.96, 0.84, 0.28],
  [0.35, 0.82, 0.48],
  [0.20, 0.72, 0.90],
  [0.45, 0.48, 0.95],
  [0.78, 0.42, 0.92],
  [0.96, 0.45, 0.70],
];

interface StaticBox {
  x: number;
  y: number;
  z: number;
  w: number;
  h: number;
  d: number;
}

const WALL_SPECS: readonly StaticBox[] = [
  { x: 0, y: WALL_HEIGHT / 2, z: -WALL_CENTER, w: FLOOR_SIZE, h: WALL_HEIGHT, d: WALL_THICKNESS },
  { x: 0, y: WALL_HEIGHT / 2, z: WALL_CENTER, w: FLOOR_SIZE, h: WALL_HEIGHT, d: WALL_THICKNESS },
  { x: -WALL_CENTER, y: WALL_HEIGHT / 2, z: 0, w: WALL_THICKNESS, h: WALL_HEIGHT, d: 23 },
  { x: WALL_CENTER, y: WALL_HEIGHT / 2, z: 0, w: WALL_THICKNESS, h: WALL_HEIGHT, d: 23 },
];

interface BoxVisual {
  shape: "box";
  collider: D3Collider;
  w: number;
  h: number;
  d: number;
  material: D3Material;
}

interface SphereVisual {
  shape: "sphere";
  collider: D3Collider;
  radius: number;
  material: D3Material;
}

type BodyVisual = BoxVisual | SphereVisual;

interface Pendulum {
  pivot: [number, number, number];
  radius: number;
  anchor: D3Collider;
  ball: D3Collider;
  joint: D3Joint;
  ballMaterial: D3Material;
  ropeMaterial: D3Material;
  anchorMaterial: D3Material;
}

interface BoxSpawnOptions {
  metallic?: number;
  roughness?: number;
  friction?: number;
  restitution?: number;
  emissive?: RGB;
}

interface SphereSpawnOptions {
  metallic?: number;
  roughness?: number;
  friction?: number;
  restitution?: number;
  linearDamping?: number;
  angularDamping?: number;
  emissive?: RGB;
}

// ---------------------------------------------------------------------------
// Module state
// ---------------------------------------------------------------------------

let world!: D3World;
let camera!: D3Camera;
let orbit!: D3OrbitController;
let shadowMap!: D3ShadowMap;
let floorMaterial!: D3Material;
let wallMaterial!: D3Material;
let badgeTexture!: Canvas;

let hudTitleFont!: Font;
let hudFont!: Font;
let badgeTitleFont!: Font;
let badgeSubFont!: Font;

const bodies: BodyVisual[] = [];
let pendulum: Pendulum | null = null;

let elapsed = 0;
let collisions = 0;
let paletteIndex = 0;
let dragButton = 0;
let dragDistance = 0;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

function nextColor(): RGB {
  const color = PALETTE[paletteIndex % PALETTE.length];
  paletteIndex++;
  return color;
}

function randRange(min: number, max: number): number {
  return min + love.math.random() * (max - min);
}

function makeMaterial(
  color: RGB,
  metallic: number,
  roughness: number,
  extra?: Partial<D3MaterialOptions>
): D3Material {
  return d3.newMaterial({
    baseColor: [color[0], color[1], color[2], 1],
    metallic,
    roughness,
    ...extra,
  });
}

function quatFromUnitY(dx: number, dy: number, dz: number): QuatLike {
  const len = Math.hypot(dx, dy, dz);
  if (len < 1e-6) return { x: 0, y: 0, z: 0, w: 1 };
  const ny = dy / len;
  if (ny > 0.999999) return { x: 0, y: 0, z: 0, w: 1 };
  if (ny < -0.999999) return { x: 1, y: 0, z: 0, w: 0 };
  // Rotate +Y onto the rope direction using axis = normalize(cross(+Y, dir)).
  const ax = dz / len;
  const az = -dx / len;
  const axisLen = Math.hypot(ax, az);
  const angle = Math.acos(Math.max(-1, Math.min(1, ny)));
  const s = Math.sin(angle * 0.5) / axisLen;
  return { x: ax * s, y: 0, z: az * s, w: Math.cos(angle * 0.5) };
}

// ---------------------------------------------------------------------------
// Procedural textures
// ---------------------------------------------------------------------------

function createCheckerTexture() {
  const size = 512;
  const tiles = 8;
  const tile = size / tiles;
  const data = love.image.newImageData(size, size);
  data.mapPixel((x, y) => {
    const tx = Math.floor(x / tile);
    const ty = Math.floor(y / tile);
    const lx = x - tx * tile;
    const ly = y - ty * tile;
    if (lx < 2 || ly < 2 || lx >= tile - 2 || ly >= tile - 2) {
      return [0.075, 0.095, 0.14, 1];
    }
    if ((tx + ty) % 2 === 0) {
      const shade = 0.9 + 0.1 * (ly / tile);
      return [0.17 * shade, 0.21 * shade, 0.3 * shade, 1];
    }
    const shade = 0.92 + 0.08 * (1 - ly / tile);
    return [0.31 * shade, 0.36 * shade, 0.47 * shade, 1];
  });
  const image = love.graphics.newImage(data);
  image.setFilter("linear", "linear");
  image.setWrap("repeat", "repeat");
  return image;
}

function createBadgeTexture(): Canvas {
  const canvas = love.graphics.newCanvas(512, 128);
  love.graphics.push("all");
  try {
    love.graphics.setCanvas(canvas);
    love.graphics.clear(0, 0, 0, 0);
    love.graphics.setBlendMode("alpha");

    love.graphics.setColor(0.035, 0.055, 0.11, 0.94);
    love.graphics.rectangle("fill", 6, 6, 500, 116, 28, 28);

    love.graphics.setLineWidth(4);
    love.graphics.setColor(0.25, 0.78, 0.96, 0.95);
    love.graphics.rectangle("line", 8, 8, 496, 112, 26, 26);

    // Little 3D-inspired gem icon on the left.
    love.graphics.push();
    love.graphics.translate(68, 64);
    love.graphics.rotate(Math.PI / 4);
    love.graphics.setColor(0.25, 0.78, 0.96, 1);
    love.graphics.rectangle("fill", -24, -24, 48, 48, 8, 8);
    love.graphics.setColor(1.0, 0.78, 0.32, 1);
    love.graphics.rectangle("fill", -11, -11, 22, 22, 4, 4);
    love.graphics.pop();

    love.graphics.setFont(badgeTitleFont);
    love.graphics.setColor(0.96, 0.98, 1.0, 1);
    love.graphics.print("love.d3", 122, 16);

    love.graphics.setFont(badgeSubFont);
    love.graphics.setColor(0.62, 0.82, 0.96, 0.95);
    love.graphics.print("PBR · SHADOWS · JOLT PHYSICS", 126, 88);

    // Right-side speed bars to balance the composition.
    love.graphics.setColor(0.25, 0.78, 0.96, 0.85);
    love.graphics.rectangle("fill", 440, 48, 40, 6, 3, 3);
    love.graphics.setColor(1.0, 0.78, 0.32, 0.85);
    love.graphics.rectangle("fill", 452, 61, 28, 6, 3, 3);
    love.graphics.setColor(0.96, 0.45, 0.70, 0.85);
    love.graphics.rectangle("fill", 462, 74, 18, 6, 3, 3);

    love.graphics.setCanvas();
  } finally {
    love.graphics.pop();
  }
  return canvas;
}

// ---------------------------------------------------------------------------
// Physics bodies
// ---------------------------------------------------------------------------

function trimBodies(): void {
  while (bodies.length > MAX_DYNAMIC_BODIES) {
    const oldest = bodies.shift();
    if (oldest) oldest.collider.destroy();
  }
}

function spawnDynamicBox(
  x: number,
  y: number,
  z: number,
  w: number,
  h: number,
  d: number,
  color: RGB,
  opts: BoxSpawnOptions = {}
): BoxVisual {
  const material = d3.newMaterial({
    baseColor: [color[0], color[1], color[2], 1],
    metallic: opts.metallic ?? 0.22,
    roughness: opts.roughness ?? 0.34,
    emissive: opts.emissive,
  });
  const collider = world.newBoxCollider(x, y, z, w, h, d, {
    motionType: "dynamic",
    friction: opts.friction ?? 0.62,
    restitution: opts.restitution ?? 0.12,
    linearDamping: 0.03,
    angularDamping: 0.08,
    userData: { kind: "box" },
  });
  const body: BoxVisual = { shape: "box", collider, w, h, d, material };
  bodies.push(body);
  trimBodies();
  return body;
}

function spawnDynamicSphere(
  x: number,
  y: number,
  z: number,
  radius: number,
  color: RGB,
  opts: SphereSpawnOptions = {}
): SphereVisual {
  const material = d3.newMaterial({
    baseColor: [color[0], color[1], color[2], 1],
    metallic: opts.metallic ?? 0.6,
    roughness: opts.roughness ?? 0.22,
    emissive: opts.emissive,
  });
  const collider = world.newSphereCollider(x, y, z, radius, {
    motionType: "dynamic",
    friction: opts.friction ?? 0.4,
    restitution: opts.restitution ?? 0.55,
    linearDamping: opts.linearDamping ?? 0.02,
    angularDamping: opts.angularDamping ?? 0.04,
    userData: { kind: "sphere" },
  });
  const body: SphereVisual = { shape: "sphere", collider, radius, material };
  bodies.push(body);
  trimBodies();
  return body;
}

function spawnPendulum(): void {
  const pivot: [number, number, number] = [-6.1, 7.4, -2.4];
  const length = 3.1;
  const angle = 1.08;
  const bx = pivot[0] + Math.sin(angle) * length;
  const by = pivot[1] - Math.cos(angle) * length;
  const bz = pivot[2];
  const radius = 0.5;

  const anchor = world.newSphereCollider(pivot[0], pivot[1], pivot[2], 0.22, {
    motionType: "static",
    friction: 0.5,
    restitution: 0.1,
    userData: { kind: "pendulum-anchor" },
  });
  const ball = world.newSphereCollider(bx, by, bz, radius, {
    motionType: "dynamic",
    friction: 0.4,
    restitution: 0.35,
    linearDamping: 0.02,
    angularDamping: 0.04,
    userData: { kind: "pendulum-ball" },
  });
  const joint = world.newDistanceJoint(anchor, ball, pivot, [bx, by, bz], {
    minDistance: length,
    maxDistance: length,
  });

  pendulum = {
    pivot,
    radius,
    anchor,
    ball,
    joint,
    ballMaterial: d3.newMaterial({
      baseColor: [0.98, 0.72, 0.24, 1],
      metallic: 0.88,
      roughness: 0.16,
      emissive: [0.12, 0.06, 0.01],
    }),
    ropeMaterial: makeMaterial([0.68, 0.74, 0.84], 0.8, 0.26),
    anchorMaterial: makeMaterial([0.26, 0.31, 0.42], 0.65, 0.38),
  };
}

function buildInitialScene(): void {
  // Colorful 4-row PBR box pyramid.
  const boxSize = 0.92;
  const spacingX = 0.96;
  const spacingY = 0.95;
  const rows = 4;
  for (let row = 0; row < rows; row++) {
    const count = rows - row;
    for (let i = 0; i < count; i++) {
      const x = (i - (count - 1) / 2) * spacingX;
      const y = boxSize * 0.5 + row * spacingY;
      spawnDynamicBox(x, y, 0, boxSize, boxSize, boxSize, nextColor(), {
        metallic: 0.2,
        roughness: 0.32,
        friction: 0.66,
        restitution: 0.08,
      });
    }
  }

  // Bouncing metallic spheres.
  const sphereSpawns: Array<{
    x: number;
    y: number;
    z: number;
    radius: number;
    color: RGB;
    vx: number;
    vz: number;
  }> = [
    { x: -4.2, y: 5.2, z: 1.7, radius: 0.46, color: [0.2, 0.72, 0.92], vx: 0.9, vz: -0.4 },
    { x: 4.3, y: 6.4, z: -1.3, radius: 0.42, color: [0.96, 0.45, 0.7], vx: -0.8, vz: 0.5 },
    { x: 1.5, y: 8.4, z: 3.8, radius: 0.5, color: [0.98, 0.68, 0.22], vx: -0.5, vz: -0.6 },
    { x: -2.9, y: 7.4, z: 4.1, radius: 0.38, color: [0.55, 0.48, 0.96], vx: 0.7, vz: 0.4 },
  ];
  for (const s of sphereSpawns) {
    const sphere = spawnDynamicSphere(s.x, s.y, s.z, s.radius, s.color, {
      metallic: 0.78,
      roughness: 0.18,
      friction: 0.35,
      restitution: 0.82,
      linearDamping: 0.02,
      angularDamping: 0.04,
    });
    sphere.collider.setLinearVelocity(s.vx, 0, s.vz);
  }

  spawnPendulum();
}

function resetScene(): void {
  for (const body of bodies) {
    body.collider.destroy();
  }
  bodies.length = 0;

  if (pendulum) {
    pendulum.joint.destroy();
    pendulum.anchor.destroy();
    pendulum.ball.destroy();
    pendulum = null;
  }

  collisions = 0;
  buildInitialScene();
}

// ---------------------------------------------------------------------------
// Interaction
// ---------------------------------------------------------------------------

function dropBody(): void {
  const color = nextColor();
  const x = randRange(-4.5, 4.5);
  const z = randRange(-3.5, 3.5);
  const y = randRange(11.5, 13.5);
  if (love.math.random() < 0.6) {
    const size = randRange(0.65, 0.98);
    spawnDynamicBox(x, y, z, size, size, size, color, {
      metallic: 0.25,
      roughness: 0.28,
      friction: 0.62,
      restitution: 0.12,
    });
  } else {
    const radius = randRange(0.34, 0.52);
    spawnDynamicSphere(x, y, z, radius, color, {
      metallic: 0.6,
      roughness: 0.22,
      friction: 0.4,
      restitution: 0.68,
    });
  }
}

function shootSphere(screenX: number, screenY: number): void {
  const [w, h] = love.graphics.getDimensions();
  const ray = camera.screenToWorldRay(screenX, screenY, w, h);
  const spawnOffset = 1.6;
  const x = ray.origin.x + ray.direction.x * spawnOffset;
  const y = ray.origin.y + ray.direction.y * spawnOffset;
  const z = ray.origin.z + ray.direction.z * spawnOffset;
  const radius = 0.28;
  const color = nextColor();
  const sphere = spawnDynamicSphere(x, y, z, radius, color, {
    metallic: 0.85,
    roughness: 0.14,
    friction: 0.3,
    restitution: 0.55,
    linearDamping: 0.01,
    angularDamping: 0.02,
    emissive: [color[0] * 0.12, color[1] * 0.12, color[2] * 0.12],
  });
  const speed = 26;
  sphere.collider.setLinearVelocity(
    ray.direction.x * speed,
    ray.direction.y * speed,
    ray.direction.z * speed
  );
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------

function drawShadowCasters(sp: D3ShadowHelper): void {
  for (const wall of WALL_SPECS) {
    sp.box(wall.x, wall.y, wall.z, wall.w, wall.h, wall.d);
  }
  for (const body of bodies) {
    const p = body.collider.getPosition();
    if (body.shape === "box") {
      const q = body.collider.getOrientation();
      sp.box(p.x, p.y, p.z, body.w, body.h, body.d, q);
    } else {
      sp.sphere(p.x, p.y, p.z, body.radius);
    }
  }
  if (pendulum) {
    const bp = pendulum.ball.getPosition();
    sp.sphere(bp.x, bp.y, bp.z, pendulum.radius);
    sp.sphere(pendulum.pivot[0], pendulum.pivot[1], pendulum.pivot[2], 0.22);
  }
}

function drawWalls(pass: D3Pass): void {
  pass.setMaterial(wallMaterial);
  for (const wall of WALL_SPECS) {
    pass.box(wall.x, wall.y, wall.z, wall.w, wall.h, wall.d);
  }
}

function drawBodies(pass: D3Pass): void {
  for (const body of bodies) {
    const p = body.collider.getPosition();
    pass.setMaterial(body.material);
    if (body.shape === "box") {
      const q = body.collider.getOrientation();
      pass.box(p.x, p.y, p.z, body.w, body.h, body.d, q);
    } else {
      pass.sphere(p.x, p.y, p.z, body.radius);
    }
  }
}

function drawPendulum(pass: D3Pass): void {
  if (!pendulum) return;

  const [px, py, pz] = pendulum.pivot;
  const bp = pendulum.ball.getPosition();
  const dx = bp.x - px;
  const dy = bp.y - py;
  const dz = bp.z - pz;
  const length = Math.max(0.001, Math.hypot(dx, dy, dz));

  pass.setMaterial(pendulum.ropeMaterial);
  pass.push();
  pass.translate(px + dx * 0.5, py + dy * 0.5, pz + dz * 0.5);
  pass.rotate(quatFromUnitY(dx, dy, dz));
  pass.cylinder(0, 0, 0, 0.035, length);
  pass.pop();

  pass.setMaterial(pendulum.anchorMaterial);
  pass.sphere(px, py, pz, 0.22);

  pass.setMaterial(pendulum.ballMaterial);
  pass.sphere(bp.x, bp.y, bp.z, pendulum.radius);
}

function drawHud(): void {
  const fps = love.timer.getFPS();
  const totalBodies = world.getColliderCount();
  const dynamicCount = bodies.length + (pendulum ? 2 : 0);
  const azDeg = (orbit.azimuth * 180) / Math.PI;
  const elDeg = (orbit.elevation * 180) / Math.PI;

  const x = 18;
  const y = 18;
  const w = 424;
  const h = 182;

  love.graphics.setColor(0.025, 0.04, 0.075, 0.8);
  love.graphics.rectangle("fill", x, y, w, h, 16, 16);
  love.graphics.setLineWidth(2);
  love.graphics.setColor(0.25, 0.78, 0.96, 0.65);
  love.graphics.rectangle("line", x, y, w, h, 16, 16);

  love.graphics.setFont(hudTitleFont);
  love.graphics.setColor(0.93, 0.97, 1.0, 1);
  love.graphics.print("love.d3 × JoltPhysics", x + 18, y + 12);

  love.graphics.setFont(hudFont);
  love.graphics.setColor(0.72, 0.85, 0.98, 1);
  love.graphics.print(
    `FPS ${fps}  ·  Bodies ${totalBodies} (${dynamicCount} dyn)  ·  Collisions ${collisions}`,
    x + 18,
    y + 46
  );
  love.graphics.print(
    `Camera: Orbit  ·  az ${azDeg.toFixed(0)}°  ·  el ${elDeg.toFixed(0)}°  ·  dist ${orbit.distance.toFixed(1)}`,
    x + 18,
    y + 68
  );

  love.graphics.setColor(0.25, 0.78, 0.96, 0.25);
  love.graphics.setLineWidth(1);
  love.graphics.line(x + 18, y + 94, x + w - 18, y + 94);

  love.graphics.setColor(0.86, 0.92, 0.99, 1);
  love.graphics.print("Drag L/R: orbit  ·  Wheel: zoom  ·  WASD: pan", x + 18, y + 104);
  love.graphics.print("Space: drop box/sphere  ·  Click: shoot sphere", x + 18, y + 124);
  love.graphics.setColor(1.0, 0.8, 0.42, 1);
  love.graphics.print("R: reset stack  ·  Esc: quit", x + 18, y + 144);
}

// ---------------------------------------------------------------------------
// LÖVE callbacks
// ---------------------------------------------------------------------------

export function load(): void {
  love.graphics.setBackgroundColor(0.055, 0.11, 0.24, 1);

  hudFont = love.graphics.newFont(13);
  hudTitleFont = love.graphics.newFont(21);
  badgeTitleFont = love.graphics.newFont(60);
  badgeSubFont = love.graphics.newFont(16);

  floorMaterial = d3.newMaterial({
    baseColor: [1, 1, 1, 1],
    texture: createCheckerTexture(),
    roughness: 0.82,
    metallic: 0.05,
  });
  wallMaterial = d3.newMaterial({
    baseColor: [0.15, 0.19, 0.29, 1],
    roughness: 0.55,
    metallic: 0.25,
  });
  badgeTexture = createBadgeTexture();

  // Studio lighting: warm sun key, amber rim point light, hemisphere ambient.
  d3.clearLights();
  d3.setAmbientLight([0.32, 0.39, 0.53], [0.12, 0.11, 0.13]);
  d3.addDirectionalLight({
    direction: SUN_DIR,
    color: [1.0, 0.94, 0.84],
    intensity: 2.5,
  });
  d3.addPointLight({
    position: [4.5, 5.2, -4.2],
    color: [1.0, 0.55, 0.26],
    intensity: 16,
    range: 22,
  });
  d3.setFog({
    color: FOG_COLOR,
    start: 14,
    end: 44,
  });

  camera = d3.newCamera({ fov: 55, near: 0.1, far: 140, position: [0, 5, 11] });
  orbit = d3.newOrbitController(camera, {
    target: [0, 1.5, 0],
    distance: 11,
    azimuth: 0.6,
    elevation: 0.42,
    minDistance: 4.5,
    maxDistance: 24,
  });
  orbit.update();

  shadowMap = d3.newShadowMap({
    resolution: 1024,
    size: 22,
    near: 1,
    far: 50,
    bias: 0.003,
  });

  world = d3.physics.newWorld({ gravity: [0, -14, 0], allowSleep: true, maxBodies: 512 });
  world.newBoxCollider(0, -0.5, 0, FLOOR_SIZE, 1, FLOOR_SIZE, {
    motionType: "static",
    friction: 0.85,
    restitution: 0.08,
    userData: { kind: "ground" },
  });
  for (const wall of WALL_SPECS) {
    world.newBoxCollider(wall.x, wall.y, wall.z, wall.w, wall.h, wall.d, {
      motionType: "static",
      friction: 0.5,
      restitution: 0.18,
      userData: { kind: "wall" },
    });
  }
  world.setCallbacks({
    enter: () => {
      collisions++;
    },
  });

  resetScene();
  love.graphics.setColor(1, 1, 1, 1);
}

export function update(dt: number): void {
  const stepDt = Math.min(Math.max(dt, 0), 1 / 20);
  elapsed += stepDt;
  world.update(stepDt);

  // Cull anything that escapes the arena or falls out of the world.
  for (let i = bodies.length - 1; i >= 0; i--) {
    const pos = bodies[i].collider.getPosition();
    if (pos.y < -12 || pos.y > 60 || Math.abs(pos.x) > 15 || Math.abs(pos.z) > 15) {
      bodies[i].collider.destroy();
      bodies.splice(i, 1);
    }
  }

  if (dragButton !== 0 && !love.mouse.isDown(dragButton)) {
    dragButton = 0;
  }

  // WASD pans the orbit target along the ground plane.
  const az = orbit.azimuth;
  const fx = -Math.sin(az);
  const fz = -Math.cos(az);
  const rx = Math.cos(az);
  const rz = -Math.sin(az);
  let panX = 0;
  let panZ = 0;
  if (love.keyboard.isDown("w")) {
    panX += fx;
    panZ += fz;
  }
  if (love.keyboard.isDown("s")) {
    panX -= fx;
    panZ -= fz;
  }
  if (love.keyboard.isDown("d")) {
    panX += rx;
    panZ += rz;
  }
  if (love.keyboard.isDown("a")) {
    panX -= rx;
    panZ -= rz;
  }
  if (panX !== 0 || panZ !== 0) {
    const len = Math.hypot(panX, panZ);
    const panSpeed = 6.5;
    orbit.target.x += (panX / len) * panSpeed * stepDt;
    orbit.target.z += (panZ / len) * panSpeed * stepDt;
    orbit.target.x = Math.max(-7, Math.min(7, orbit.target.x));
    orbit.target.z = Math.max(-7, Math.min(7, orbit.target.z));
  }

  orbit.update(stepDt);
  shadowMap.setCenter(orbit.target.x, 1.0, orbit.target.z);
}

export function draw(): void {
  d3.renderShadows(shadowMap, drawShadowCasters);

  d3.render(camera, { clearColor: [FOG_COLOR[0], FOG_COLOR[1], FOG_COLOR[2], 1], shadowMap }, (pass) => {
    pass.skybox({
      zenith: [0.055, 0.11, 0.24],
      horizon: FOG_COLOR,
      ground: [0.16, 0.18, 0.23],
      sunDir: SKY_SUN_DIR,
      sunColor: [1.0, 0.86, 0.68],
    });

    pass.setMaterial(floorMaterial);
    pass.plane(0, 0, 0, FLOOR_SIZE, FLOOR_SIZE);

    drawWalls(pass);
    drawBodies(pass);
    drawPendulum(pass);

    const bob = Math.sin(elapsed * 1.5) * 0.12;
    pass.billboard(badgeTexture, 0, 5.8 + bob, -3.2, 3.2, 0.8);
  });

  drawHud();
}

export function keypressed(key: string): void {
  if (key === "escape") {
    love.event.quit(0);
  } else if (key === "space") {
    dropBody();
  } else if (key === "r") {
    resetScene();
  }
}

export function mousepressed(_x: number, _y: number, button: number): void {
  if (button === 1 || button === 2) {
    dragButton = button;
    dragDistance = 0;
  }
}

export function mousereleased(x: number, y: number, button: number): void {
  if (button !== dragButton) return;
  const wasClick = button === 1 && dragDistance < CLICK_DRAG_THRESHOLD;
  dragButton = 0;
  if (wasClick) {
    shootSphere(x, y);
  }
}

export function mousemoved(_x: number, _y: number, dx: number, dy: number): void {
  if (dragButton === 0) return;
  dragDistance += Math.hypot(dx, dy);
  orbit.onMouseMoved(dx, dy, true);
}

export function wheelmoved(_x: number, y: number): void {
  orbit.onWheelMoved(y);
}
