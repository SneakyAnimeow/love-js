/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { Mat4, Quat, Vec3, mat4 } from "./math.ts";
import type { Camera } from "./camera.ts";
import {
  PrimitiveMeshCache,
  createLoveMeshFromGeometry,
} from "./primitives.ts";
import type { GeometryData, PrimitiveKind } from "./primitives.ts";
import { Material } from "./material.ts";
import { LightManager } from "./lights.ts";
import { ShaderCache } from "./shaders.ts";

export interface RenderPassOptions {
  target?: any;
  clearDepth?: boolean;
  clearColor?: [number, number, number, number?] | false;
  tonemap?: boolean;
  flipY?: boolean;
  shadowMap?: any;
}

type CullMode = "back" | "front" | "none";

const DEFAULT_SKY_ZENITH: [number, number, number] = [0.06, 0.12, 0.28];
const DEFAULT_SKY_HORIZON: [number, number, number] = [0.62, 0.72, 0.84];
const DEFAULT_SKY_GROUND: [number, number, number] = [0.12, 0.11, 0.1];
const DEFAULT_SKY_SUN_DIR: [number, number, number] = [0.45, 0.85, 0.35];
const DEFAULT_SKY_SUN_COLOR: [number, number, number] = [1.0, 0.9, 0.72];

function isQuatLike(v: any): boolean {
  return !!v && typeof v === "object" && typeof v.x === "number" && typeof v.w === "number";
}

function toVec3(v: any): [number, number, number] {
  if (Array.isArray(v)) return [v[0] ?? 0, v[1] ?? 0, v[2] ?? 0];
  if (v && typeof v === "object") return [v.x ?? 0, v.y ?? 0, v.z ?? 0];
  return [0, 0, 0];
}

function toColor3(v: any, fallback: [number, number, number]): [number, number, number] {
  if (Array.isArray(v) && v.length >= 3) return [v[0], v[1], v[2]];
  if (v && typeof v === "object") {
    return [v.r ?? fallback[0], v.g ?? fallback[1], v.b ?? fallback[2]];
  }
  return [fallback[0], fallback[1], fallback[2]];
}

/**
 * Immediate-mode 3D rendering pass with a transform stack and LÖVE state
 * management. Every draw call resolves its own material / shader and uploads
 * model, view-projection, normal, lighting and fog uniforms.
 */
export class Pass {
  readonly love: any;
  readonly shaders: ShaderCache;
  readonly meshes: PrimitiveMeshCache;
  lights: LightManager;

  private stack: Mat4[] = [mat4()];
  private color: [number, number, number, number] = [1, 1, 1, 1];
  private defaultMaterial: Material = new Material();
  private material: Material = this.defaultMaterial;
  private textureOverride: any = undefined;
  private shaderOverride: any = null;

  private wireframe = false;
  private cullMode: CullMode = "back";
  private depthCompare = "lequal";
  private depthWrite = true;

  private active = false;
  private camera: Camera | null = null;
  private viewMatrix: Mat4 = mat4();
  private projectionMatrix: Mat4 = mat4();
  private viewProj: Mat4 = mat4();
  private cameraPos: [number, number, number] = [0, 0, 0];
  private viewport: [number, number] = [1, 1];
  private flipY = 1;
  private tonemap = true;
  private targetCanvas: any = null;
  private shadowMap: any = null;

  private gridMeshes: Map<string, any> = new Map();
  private gridMaterial: Material = new Material({
    baseColor: [0.5, 0.55, 0.62, 1],
    unlit: true,
    doubleSided: true,
  });

  constructor(
    love: any,
    shaders?: ShaderCache,
    meshes?: PrimitiveMeshCache,
    lights?: LightManager
  ) {
    this.love = love;
    this.shaders = shaders ?? new ShaderCache(love);
    this.meshes = meshes ?? new PrimitiveMeshCache(love);
    this.lights = lights ?? new LightManager();
  }

  isActive(): boolean {
    return this.active;
  }

  // --- Pass lifecycle ---

  begin(camera: Camera, options?: RenderPassOptions): this {
    if (this.active) {
      throw new Error("Pass.begin() called while another pass is already active.");
    }
    if (!camera) {
      throw new Error("Pass.begin() requires a Camera.");
    }

    const gfx = this.love.graphics;
    if (!gfx) {
      throw new Error("love.graphics is not available; open the graphics module first.");
    }

    this.active = true;
    this.camera = camera;
    this.stack = [mat4()];
    this.color = [1, 1, 1, 1];
    this.material = this.defaultMaterial;
    this.textureOverride = undefined;
    this.shaderOverride = null;
    this.wireframe = false;
    this.cullMode = "back";
    this.depthCompare = "lequal";
    this.depthWrite = true;
    this.tonemap = options?.tonemap !== false;
    this.targetCanvas = null;
    this.shadowMap = options?.shadowMap ?? null;

    gfx.push("all");

    try {
      // Resolve optional render target.
      const target = options?.target;
      let canvas: any = null;
      let useDepth = true;
      if (target) {
        if (typeof target.type === "function" && target.type() === "Canvas") {
          canvas = target;
        } else if (target.canvas) {
          canvas = target.canvas;
          useDepth = target.depth !== false;
        } else {
          canvas = target;
        }
      }

      if (canvas) {
        this.targetCanvas = canvas;
        gfx.setCanvas({ canvas, depth: useDepth });
      }

      // Viewport dimensions.
      if (canvas && typeof canvas.getDimensions === "function") {
        const dims = canvas.getDimensions();
        this.viewport = [Math.max(1, dims[0]), Math.max(1, dims[1])];
      } else if (canvas && typeof canvas.getWidth === "function") {
        this.viewport = [Math.max(1, canvas.getWidth()), Math.max(1, canvas.getHeight())];
      } else {
        const dims = gfx.getDimensions();
        this.viewport = [Math.max(1, dims[0]), Math.max(1, dims[1])];
      }

      // LÖVE renders canvases with a flipped Y axis relative to the screen.
      const baseFlip = canvas ? -1 : 1;
      this.flipY = options?.flipY === false ? 1 : baseFlip;

      // 3D-friendly render state.
      gfx.setColor(1, 1, 1, 1);
      if (typeof gfx.setBlendMode === "function") gfx.setBlendMode("alpha");
      gfx.setDepthMode("lequal", true);
      gfx.setMeshCullMode("back");
      gfx.setFrontFaceWinding("ccw");
      if (typeof gfx.setWireframe === "function") gfx.setWireframe(false);

      // Clear buffers.
      const clearDepth = options?.clearDepth !== false;
      const clearColor = options?.clearColor;
      if (Array.isArray(clearColor)) {
        gfx.clear(
          clearColor[0] ?? 0,
          clearColor[1] ?? 0,
          clearColor[2] ?? 0,
          clearColor[3] ?? 1,
          false,
          clearDepth
        );
      } else if (clearColor !== false && clearDepth) {
        gfx.clear(false, false, true);
      }

      // Camera matrices.
      const aspect = this.viewport[0] / Math.max(1, this.viewport[1]);
      this.viewMatrix = camera.getViewMatrix().clone();
      this.projectionMatrix = camera.getProjectionMatrix(aspect).clone();
      const pos = camera.getPosition();
      this.cameraPos = [pos[0], pos[1], pos[2]];
      this.computeViewProjection();
    } catch (err) {
      try {
        gfx.pop();
      } catch {
        // Ignore secondary errors while unwinding.
      }
      this.active = false;
      throw err;
    }

    return this;
  }

  end(): this {
    if (!this.active) return this;
    this.active = false;
    const gfx = this.love.graphics;
    if (gfx) gfx.pop();
    this.camera = null;
    this.targetCanvas = null;
    this.textureOverride = undefined;
    this.shaderOverride = null;
    return this;
  }

  dispose(): void {
    for (const mesh of this.gridMeshes.values()) {
      if (mesh && typeof mesh.release === "function") {
        try {
          mesh.release();
        } catch {
          // Ignore already-released meshes.
        }
      }
    }
    this.gridMeshes.clear();
  }

  private computeViewProjection(): void {
    this.viewProj = new Mat4().multiplyMatrices(this.projectionMatrix, this.viewMatrix);
  }

  // --- Transform stack ---

  private top(): Mat4 {
    return this.stack[this.stack.length - 1];
  }

  push(): this {
    this.stack.push(this.top().clone());
    return this;
  }

  pop(): this {
    if (this.stack.length > 1) this.stack.pop();
    return this;
  }

  origin(): this {
    this.top().identity();
    return this;
  }

  translate(x: number, y: number, z: number = 0): this {
    this.top().translate(x, y, z);
    return this;
  }

  rotate(angleOrQuat: number | Quat, ax: number = 0, ay: number = 1, az: number = 0): this {
    if (isQuatLike(angleOrQuat)) {
      this.top().rotateQuat(angleOrQuat as Quat);
    } else {
      this.top().rotate(angleOrQuat as number, ax, ay, az);
    }
    return this;
  }

  scale(sx: number, sy?: number, sz?: number): this {
    this.top().scale(sx, sy, sz);
    return this;
  }

  transform(mat: Mat4): this {
    this.top().mul(mat);
    return this;
  }

  getTransform(): Mat4 {
    return this.top().clone();
  }

  // --- State setters ---

  setColor(r: number | [number, number, number, number?], g?: number, b?: number, a: number = 1): this {
    let cr: number, cg: number, cb: number, ca: number;
    if (Array.isArray(r)) {
      cr = r[0] ?? 1;
      cg = r[1] ?? 1;
      cb = r[2] ?? 1;
      ca = r[3] ?? 1;
    } else {
      cr = r;
      cg = g ?? 1;
      cb = b ?? 1;
      ca = a;
    }
    this.color = [cr, cg, cb, ca];
    const gfx = this.love.graphics;
    if (gfx) gfx.setColor(cr, cg, cb, ca);
    return this;
  }

  getColor(): [number, number, number, number] {
    return [this.color[0], this.color[1], this.color[2], this.color[3]];
  }

  setMaterial(mat: Material | null): this {
    this.material = mat ?? this.defaultMaterial;
    this.textureOverride = undefined;
    return this;
  }

  getMaterial(): Material {
    return this.material;
  }

  setTexture(img: any): this {
    this.textureOverride = img ?? null;
    return this;
  }

  setShader(shader: any): this {
    this.shaderOverride = shader ?? null;
    return this;
  }

  setShadowMap(shadowMap: any): this {
    this.shadowMap = shadowMap ?? null;
    return this;
  }

  setWireframe(enabled: boolean): this {
    this.wireframe = !!enabled;
    const gfx = this.love.graphics;
    if (this.active && gfx && typeof gfx.setWireframe === "function") {
      gfx.setWireframe(this.wireframe);
    }
    return this;
  }

  setCullMode(mode: CullMode): this {
    this.cullMode = mode;
    const gfx = this.love.graphics;
    if (this.active && gfx) gfx.setMeshCullMode(mode);
    return this;
  }

  setDepthMode(compare: string, write: boolean = true): this {
    this.depthCompare = compare;
    this.depthWrite = !!write;
    const gfx = this.love.graphics;
    if (this.active && gfx) gfx.setDepthMode(compare, this.depthWrite);
    return this;
  }

  setViewPose(
    x: number,
    y: number,
    z: number,
    qx?: number | Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this {
    let q: Quat;
    if (isQuatLike(qx)) {
      const qq = qx as Quat;
      q = new Quat(qq.x, qq.y, qq.z, qq.w).normalize();
    } else if (typeof qx === "number") {
      q = new Quat(qx, qy ?? 0, qz ?? 0, qw ?? 1).normalize();
    } else {
      // Preserve the current view orientation.
      const curWorld = this.viewMatrix.clone().invert();
      q = new Quat().fromMat4(curWorld);
    }

    const world = new Mat4().translate(x, y, z).rotateQuat(q);
    this.viewMatrix = world.clone().invert();
    this.cameraPos = [x, y, z];
    this.computeViewProjection();
    return this;
  }

  setProjection(mat: Mat4 | null): this {
    if (mat) {
      this.projectionMatrix = mat.clone();
    } else if (this.camera) {
      const aspect = this.viewport[0] / Math.max(1, this.viewport[1]);
      this.projectionMatrix = this.camera.getProjectionMatrix(aspect).clone();
    } else {
      this.projectionMatrix.identity();
    }
    this.computeViewProjection();
    return this;
  }

  // --- Shader uniform helpers ---

  private hasUniform(shader: any, name: string): boolean {
    try {
      return !!shader && typeof shader.hasUniform === "function" && !!shader.hasUniform(name);
    } catch {
      return false;
    }
  }

  private sendIf(shader: any, name: string, value: any): void {
    if (this.hasUniform(shader, name)) shader.send(name, value);
  }

  private sendMatrixIf(shader: any, name: string, m: Mat4): void {
    if (this.hasUniform(shader, name)) shader.send(name, "column", m.toArray());
  }

  private applyShaderUniforms(
    shader: any,
    model: Mat4,
    mat: Material,
    tex: any,
    jointMatrices?: Float32Array | null
  ): void {
    this.sendMatrixIf(shader, "uModel", model);
    this.sendMatrixIf(shader, "uViewProj", this.viewProj);

    if (this.hasUniform(shader, "uNormalMat")) {
      const normalMat = model.clone().invert().transpose();
      shader.send("uNormalMat", "column", normalMat.toArray());
    }

    this.sendIf(shader, "uFlipY", this.flipY);
    this.sendIf(shader, "uCameraPos", this.cameraPos);
    this.sendIf(shader, "uBaseColor", mat.baseColor);
    this.sendIf(shader, "uMetallic", mat.metallic);
    this.sendIf(shader, "uRoughness", mat.roughness);
    this.sendIf(shader, "uEmissive", mat.emissive);
    this.sendIf(shader, "uAlphaCutoff", mat.alphaCutoff);
    this.sendIf(shader, "uHasTexture", tex ? 1 : 0);
    this.sendIf(shader, "uTonemap", this.tonemap ? 1 : 0);

    if (jointMatrices && jointMatrices.length >= 16) {
      this.sendIf(shader, "uHasSkin", 1);
      if (this.hasUniform(shader, "uJointMatrices")) {
        const count = Math.min(64, Math.floor(jointMatrices.length / 16));
        const mats: number[][] = [];
        for (let i = 0; i < count; i++) {
          const base = i * 16;
          mats.push(Array.from(jointMatrices.subarray(base, base + 16)));
        }
        shader.send("uJointMatrices", "column", ...mats);
      }
    } else {
      this.sendIf(shader, "uHasSkin", 0);
    }

    if (this.shadowMap && typeof this.shadowMap.applyToShader === "function") {
      this.shadowMap.applyToShader(shader);
    } else {
      this.sendIf(shader, "uShadowEnabled", 0);
      this.sendMatrixIf(shader, "uLightViewProj", new Mat4());
    }

    this.lights.applyToShader(shader);
  }

  private drawMeshWithMaterial(
    mesh: any,
    model: Mat4,
    material?: Material | null,
    useTextureOverride: boolean = true,
    jointMatrices?: Float32Array | null
  ): void {
    const gfx = this.love.graphics;
    const mat = material ?? this.material;
    const tex =
      useTextureOverride && this.textureOverride !== undefined ? this.textureOverride : mat.texture;

    let shader: any;
    if (mat.shader) {
      shader = mat.shader;
    } else if (this.shaderOverride) {
      shader = this.shaderOverride;
    } else if (mat.unlit) {
      shader = this.shaders.getUnlit();
    } else {
      shader = this.shaders.getPBR();
    }

    const cull: CullMode = mat.doubleSided ? "none" : this.cullMode;
    gfx.setMeshCullMode(cull);
    if (typeof gfx.setWireframe === "function") {
      gfx.setWireframe(this.wireframe || mat.wireframe);
    }
    gfx.setDepthMode(this.depthCompare, this.depthWrite);
    gfx.setShader(shader);

    this.applyShaderUniforms(shader, model, mat, tex, jointMatrices);

    if (typeof mesh.setTexture === "function") {
      if (tex) mesh.setTexture(tex);
      else mesh.setTexture();
    }

    gfx.draw(mesh);
  }

  // --- Model matrix helpers ---

  private quatFromArgs(
    qx?: number | Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): Quat | null {
    if (isQuatLike(qx)) {
      const q = qx as Quat;
      return new Quat(q.x, q.y, q.z, q.w);
    }
    if (typeof qx === "number") {
      return new Quat(qx, qy ?? 0, qz ?? 0, qw ?? 1).normalize();
    }
    return null;
  }

  private buildModel(
    x: number,
    y: number,
    z: number,
    q: Quat | null,
    sx: number,
    sy: number,
    sz: number
  ): Mat4 {
    const m = this.top().clone();
    if (x !== 0 || y !== 0 || z !== 0) m.translate(x, y, z);
    if (q) m.rotateQuat(q);
    if (sx !== 1 || sy !== 1 || sz !== 1) m.scale(sx, sy, sz);
    return m;
  }

  private drawPrimitive(
    kind: PrimitiveKind,
    x: number,
    y: number,
    z: number,
    q: Quat | null,
    sx: number,
    sy: number,
    sz: number,
    material?: Material | null
  ): this {
    const mesh = this.meshes.get(kind);
    const model = this.buildModel(x, y, z, q, sx, sy, sz);
    this.drawMeshWithMaterial(mesh, model, material);
    return this;
  }

  // --- Built-in primitives ---

  box(
    x: number = 0,
    y: number = 0,
    z: number = 0,
    w?: number,
    h?: number,
    d?: number,
    qx?: number | Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this {
    let width: number;
    let height: number;
    let depth: number;
    if (w === undefined) {
      width = height = depth = 1;
    } else if (h === undefined && d === undefined) {
      // Uniform cube shortcut: box(x, y, z, size)
      width = height = depth = w;
    } else {
      width = w;
      height = h === undefined ? 1 : h;
      depth = d === undefined ? 1 : d;
    }
    const q = this.quatFromArgs(qx, qy, qz, qw);
    return this.drawPrimitive("box", x, y, z, q, width, height, depth);
  }

  cube(
    x: number = 0,
    y: number = 0,
    z: number = 0,
    size: number = 1,
    qx?: number | Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this {
    const q = this.quatFromArgs(qx, qy, qz, qw);
    return this.drawPrimitive("box", x, y, z, q, size, size, size);
  }

  sphere(x: number = 0, y: number = 0, z: number = 0, radius: number = 0.5): this {
    // Cached sphere mesh has radius 0.5.
    const s = radius * 2;
    return this.drawPrimitive("sphere", x, y, z, null, s, s, s);
  }

  plane(
    x: number = 0,
    y: number = 0,
    z: number = 0,
    w: number = 1,
    d?: number,
    qx?: number | Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this {
    const depth = d === undefined ? w : d;
    const q = this.quatFromArgs(qx, qy, qz, qw);
    return this.drawPrimitive("plane", x, y, z, q, w, 1, depth);
  }

  cylinder(
    x: number = 0,
    y: number = 0,
    z: number = 0,
    radius: number = 0.5,
    height: number = 1,
    qx?: number | Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this {
    const q = this.quatFromArgs(qx, qy, qz, qw);
    const s = radius * 2;
    return this.drawPrimitive("cylinder", x, y, z, q, s, height, s);
  }

  capsule(
    x: number = 0,
    y: number = 0,
    z: number = 0,
    radius: number = 0.25,
    length: number = 0.5,
    qx?: number | Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this {
    const q = this.quatFromArgs(qx, qy, qz, qw);
    // Cached capsule has radius 0.25 and mid-section length 0.5.
    const rs = radius / 0.25;
    const ls = length / 0.5;
    return this.drawPrimitive("capsule", x, y, z, q, rs, ls, rs);
  }

  cone(
    x: number = 0,
    y: number = 0,
    z: number = 0,
    radius: number = 0.5,
    height: number = 1,
    qx?: number | Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this {
    const q = this.quatFromArgs(qx, qy, qz, qw);
    const s = radius * 2;
    return this.drawPrimitive("cone", x, y, z, q, s, height, s);
  }

  torus(
    x: number = 0,
    y: number = 0,
    z: number = 0,
    radius: number = 0.35,
    tube: number = 0.15,
    qx?: number | Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this {
    const q = this.quatFromArgs(qx, qy, qz, qw);
    // Cached torus has radius 0.35 and tube 0.15.
    const rs = radius / 0.35;
    const ts = tube / 0.15;
    return this.drawPrimitive("torus", x, y, z, q, rs, ts, rs);
  }

  // --- Sprites / billboards ---

  private textureSize(texture: any): [number, number] {
    try {
      if (texture && typeof texture.getWidth === "function" && typeof texture.getHeight === "function") {
        const w = texture.getWidth();
        const h = texture.getHeight();
        if (w > 0 && h > 0) return [w, h];
      }
      if (texture && typeof texture.getDimensions === "function") {
        const dims = texture.getDimensions();
        if (Array.isArray(dims) && dims.length >= 2 && dims[0] > 0 && dims[1] > 0) {
          return [dims[0], dims[1]];
        }
      }
    } catch {
      // Fall through to unit size.
    }
    return [1, 1];
  }

  private resolveSpriteSize(texture: any, w?: number, h?: number): [number, number] {
    if (w !== undefined && h !== undefined) return [w, h];
    const [tw, th] = this.textureSize(texture);
    if (w !== undefined) return [w, w * (th / tw)];
    if (h !== undefined) return [h * (tw / th), h];
    return [tw, th];
  }

  billboard(
    texture: any,
    x: number,
    y: number,
    z: number,
    w?: number,
    h?: number,
    options?: { spherical?: boolean; alphaCutoff?: number }
  ): this {
    const [width, height] = this.resolveSpriteSize(texture, w, h);

    // Transform local point to world space (respecting the transform stack).
    const worldPos = new Vec3(x, y, z).transformMat4(this.top());
    const spherical = options?.spherical !== false;

    let model: Mat4;
    if (spherical) {
      // Camera world rotation: inverse of the rigid view matrix.
      const camWorld = this.viewMatrix.clone().invert();
      camWorld.data[12] = worldPos.x;
      camWorld.data[13] = worldPos.y;
      camWorld.data[14] = worldPos.z;
      model = camWorld;
      model.scale(width, height, 1);
    } else {
      // Cylindrical (Y-locked) billboard.
      const dx = this.cameraPos[0] - worldPos.x;
      const dz = this.cameraPos[2] - worldPos.z;
      const yaw = Math.atan2(dx, dz);
      model = new Mat4()
        .translate(worldPos.x, worldPos.y, worldPos.z)
        .rotate(yaw, 0, 1, 0)
        .scale(width, height, 1);
    }

    const mat = new Material({
      baseColor: [1, 1, 1, 1],
      texture,
      unlit: true,
      doubleSided: true,
      alphaCutoff: options?.alphaCutoff ?? 0,
    });

    const mesh = this.meshes.get("quad");
    this.drawMeshWithMaterial(mesh, model, mat, false);
    return this;
  }

  sprite(
    texture: any,
    x: number,
    y: number,
    z: number,
    w?: number,
    h?: number,
    qx?: number | Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this {
    const [width, height] = this.resolveSpriteSize(texture, w, h);
    const q = this.quatFromArgs(qx, qy, qz, qw);
    const model = this.buildModel(x, y, z, q, width, height, 1);
    const mat = new Material({
      baseColor: [1, 1, 1, 1],
      texture,
      unlit: true,
      doubleSided: true,
    });
    const mesh = this.meshes.get("quad");
    this.drawMeshWithMaterial(mesh, model, mat, false);
    return this;
  }

  // --- Skybox ---

  skybox(skyOrOptions?: any): this {
    let cubemap: any = null;
    let zenith = DEFAULT_SKY_ZENITH;
    let horizon = DEFAULT_SKY_HORIZON;
    let ground = DEFAULT_SKY_GROUND;
    let sunDir = DEFAULT_SKY_SUN_DIR;
    let sunColor = DEFAULT_SKY_SUN_COLOR;

    if (skyOrOptions) {
      const looksLikeTexture =
        !Array.isArray(skyOrOptions) &&
        (typeof skyOrOptions.type === "function" ||
          typeof skyOrOptions.getWidth === "function") &&
        !("zenith" in skyOrOptions) &&
        !("horizon" in skyOrOptions) &&
        !("ground" in skyOrOptions) &&
        !("cubemap" in skyOrOptions) &&
        !("cube" in skyOrOptions);

      if (looksLikeTexture) {
        cubemap = skyOrOptions;
      } else {
        const o = skyOrOptions;
        cubemap = o.cubemap ?? o.cube ?? null;
        if (o.zenith !== undefined) zenith = toColor3(o.zenith, zenith);
        if (o.horizon !== undefined) horizon = toColor3(o.horizon, horizon);
        if (o.ground !== undefined) ground = toColor3(o.ground, ground);
        if (o.sunDir !== undefined) sunDir = toColor3(o.sunDir, sunDir);
        if (o.sunColor !== undefined) sunColor = toColor3(o.sunColor, sunColor);
      }
    }

    const gfx = this.love.graphics;
    const shader = this.shaders.getSkybox();
    const mesh = this.meshes.get("skybox");

    // World rotation of the camera (translation stripped).
    const skyModel = this.viewMatrix.clone().invert();
    skyModel.data[12] = 0;
    skyModel.data[13] = 0;
    skyModel.data[14] = 0;

    gfx.setShader(shader);
    gfx.setDepthMode("lequal", false);
    gfx.setMeshCullMode("none");
    if (typeof gfx.setWireframe === "function") gfx.setWireframe(false);

    this.sendMatrixIf(shader, "uModel", skyModel);
    this.sendMatrixIf(shader, "uViewProj", this.viewProj);
    this.sendIf(shader, "uFlipY", this.flipY);

    let ortho = false;
    let orthoDir: [number, number, number] = [0, 0, -1];
    if (this.camera) {
      if (typeof this.camera.isOrthographic === "function" && this.camera.isOrthographic()) {
        ortho = true;
      }
      const f = this.camera.getForward();
      orthoDir = [f.x, f.y, f.z];
    }
    this.sendIf(shader, "uSkyOrtho", ortho ? 1 : 0);
    this.sendIf(shader, "uSkyOrthoDir", orthoDir);

    this.sendIf(shader, "uHasCubemap", cubemap ? 1 : 0);
    if (cubemap && this.hasUniform(shader, "uSkybox")) {
      shader.send("uSkybox", cubemap);
    }
    this.sendIf(shader, "uSkyZenith", zenith);
    this.sendIf(shader, "uSkyHorizon", horizon);
    this.sendIf(shader, "uSkyGround", ground);
    this.sendIf(shader, "uSkySunDir", sunDir);
    this.sendIf(shader, "uSkySunColor", sunColor);

    gfx.draw(mesh);

    // Restore pass state for subsequent draws.
    gfx.setDepthMode(this.depthCompare, this.depthWrite);
    gfx.setMeshCullMode(this.cullMode);
    if (typeof gfx.setWireframe === "function") gfx.setWireframe(this.wireframe);

    return this;
  }

  // --- Reference grid ---

  grid(size: number = 10, divisions: number = 10, y: number = 0): this {
    const divs = Math.max(1, Math.floor(divisions));
    const half = size * 0.5;
    const step = size / divs;
    const halfWidth = Math.max(step * 0.01, size * 0.0001);
    const key = `${size}:${divs}`;

    let mesh = this.gridMeshes.get(key);
    if (!mesh) {
      const verts: number[][] = [];
      const indices: number[] = [];
      const addQuad = (x1: number, z1: number, x2: number, z2: number) => {
        const dx = x2 - x1;
        const dz = z2 - z1;
        const len = Math.hypot(dx, dz) || 1;
        const nx = (-dz / len) * halfWidth;
        const nz = (dx / len) * halfWidth;
        const base = verts.length;
        verts.push([x1 - nx, 0, z1 - nz, 0, 0, 0, 1, 0]);
        verts.push([x1 + nx, 0, z1 + nz, 0, 1, 0, 1, 0]);
        verts.push([x2 + nx, 0, z2 + nz, 1, 1, 0, 1, 0]);
        verts.push([x2 - nx, 0, z2 - nz, 1, 0, 0, 1, 0]);
        indices.push(base, base + 1, base + 2, base, base + 2, base + 3);
      };

      for (let i = 0; i <= divs; i++) {
        const t = -half + i * step;
        addQuad(t, -half, t, half);
        addQuad(-half, t, half, t);
      }

      const vertexData = new Float32Array(verts.length * 8);
      for (let i = 0; i < verts.length; i++) {
        const row = verts[i];
        for (let j = 0; j < 8; j++) vertexData[i * 8 + j] = row[j];
      }
      const geom: GeometryData = {
        vertices: vertexData,
        indices: Uint32Array.from(indices),
        vertexCount: verts.length,
      };
      mesh = createLoveMeshFromGeometry(this.love, geom, "static");
      this.gridMeshes.set(key, mesh);
    }

    const model = new Mat4().translate(0, y, 0);
    this.drawMeshWithMaterial(mesh, model, this.gridMaterial, false);
    return this;
  }

  // --- Meshes and generic draw dispatch ---

  mesh(
    loveMesh: any,
    x: number = 0,
    y: number = 0,
    z: number = 0,
    sx: number = 1,
    sy?: number,
    sz?: number,
    qx?: number | Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this {
    const scaleY = sy === undefined ? sx : sy;
    const scaleZ = sz === undefined ? scaleY : sz;
    const q = this.quatFromArgs(qx, qy, qz, qw);
    const model = this.buildModel(x, y, z, q, sx, scaleY, scaleZ);
    this.drawMeshWithMaterial(loveMesh, model);
    return this;
  }

  draw(drawable: any, x: number = 0, y: number = 0, z: number = 0, ...rest: any[]): this {
    if (!drawable) return this;

    const typeName = typeof drawable.type === "function" ? drawable.type() : "";

    if (typeName === "Mesh" || typeof drawable.getVertexCount === "function") {
      return (this.mesh as any).call(this, drawable, x, y, z, ...rest);
    }

    const isTexture =
      typeName === "Image" ||
      typeName === "Canvas" ||
      (typeof drawable.getWidth === "function" &&
        typeof drawable.getHeight === "function" &&
        typeof drawable.setFilter === "function");

    if (isTexture) {
      return (this.sprite as any).call(this, drawable, x, y, z, ...rest);
    }

    if (typeof drawable.getDrawCalls === "function") {
      const [sxArg, syArg, szArg, qx, qy, qz, qw] = rest;
      const sx = typeof sxArg === "number" ? sxArg : 1;
      const sy = typeof syArg === "number" ? syArg : sx;
      const sz = typeof szArg === "number" ? szArg : sy;
      const q = this.quatFromArgs(qx, qy, qz, qw);
      const rootModel = this.buildModel(x, y, z, q, sx, sy, sz);
      const calls = drawable.getDrawCalls();
      for (const call of calls) {
        const finalMat = new Mat4().multiplyMatrices(rootModel, call.worldMatrix);
        this.drawMeshWithMaterial(
          call.primitive.mesh,
          finalMat,
          call.primitive.material,
          false,
          call.jointMatrices
        );
      }
      return this;
    }

    if (typeof drawable.draw === "function") {
      drawable.draw(this, x, y, z);
      return this;
    }

    if (typeof drawable.render === "function") {
      drawable.render(this, x, y, z);
      return this;
    }

    if (Array.isArray(drawable.parts)) {
      this.push();
      this.translate(x, y, z);
      for (const part of drawable.parts) {
        if (!part) continue;
        const p = toVec3(part.position);
        const s = toVec3(part.scale ?? [1, 1, 1]);
        if (part.mesh) {
          this.mesh(part.mesh, p[0], p[1], p[2], s[0] || 1, s[1] || 1, s[2] || 1);
        } else {
          this.draw(part);
        }
      }
      this.pop();
      return this;
    }

    throw new Error("d3.draw: unsupported drawable (expected Mesh, Image, Canvas, or Model).");
  }
}
