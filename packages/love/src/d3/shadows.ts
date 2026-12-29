/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

// Directional shadow mapping for love.d3.
//
// Depth-only render pass into a depth24 Canvas, plus shader state helpers for
// both skinned and unskinned meshes. Shadow receivers sample the depth canvas
// in the PBR / unlit shaders via uShadowMap / uLightViewProj.

import { Mat4, Quat, Vec3 } from "./math.ts";
import { PrimitiveMeshCache } from "./primitives.ts";
import type { Model } from "./model.ts";

export const SHADOW_DEPTH_VERTEX_SHADER = `
attribute vec4 VertexJoints;
attribute vec4 VertexWeights;

uniform mat4 uModel;
uniform mat4 uLightViewProj;
uniform float uHasSkin;
uniform mat4 uJointMatrices[64];

varying float vShadowDepth;

vec4 position(mat4 transform_projection, vec4 vertex_position) {
    vec4 localPos = vertex_position;
    if (uHasSkin > 0.5) {
        ivec4 j = ivec4(clamp(VertexJoints, vec4(0.0), vec4(63.0)));
        vec4 w = VertexWeights;
        mat4 skin = uJointMatrices[j.x] * w.x
                  + uJointMatrices[j.y] * w.y
                  + uJointMatrices[j.z] * w.z
                  + uJointMatrices[j.w] * w.w;
        localPos = skin * vertex_position;
    }
    vec4 clip = uLightViewProj * uModel * localPos;
    vShadowDepth = clip.z / max(clip.w, 0.00001) * 0.5 + 0.5;
    return clip;
}
`;

export const SHADOW_DEPTH_PIXEL_SHADER = `
varying LOVE_HIGHP_OR_MEDIUMP float vShadowDepth;

vec4 effect(vec4 color, Image tex, vec2 texture_coords, vec2 screen_coords) {
    float d = clamp(vShadowDepth, 0.0, 1.0);
    return vec4(d, d, d, 1.0);
}
`;

export interface ShadowMapOptions {
  resolution?: number;
  size?: number;
  near?: number;
  far?: number;
  bias?: number;
  normalBias?: number;
  center?: [number, number, number];
  cullMode?: "front" | "back" | "none";
}

function isQuatLike(v: any): boolean {
  return (
    !!v &&
    typeof v === "object" &&
    typeof v.x === "number" &&
    typeof v.y === "number" &&
    typeof v.z === "number" &&
    typeof v.w === "number"
  );
}

function shaderHasUniform(shader: any, name: string): boolean {
  try {
    return (
      !!shader &&
      typeof shader.hasUniform === "function" &&
      !!shader.hasUniform(name)
    );
  } catch {
    return false;
  }
}

function toBuffer(view: Float32Array): any {
  if (typeof Buffer === "undefined") return view;
  return Buffer.from(view.buffer, view.byteOffset, view.byteLength);
}

/**
 * Per-render helper handed to the drawCasters callback of ShadowMap.render().
 */
export class ShadowPassHelper {
  readonly love: any;
  readonly shadowMap: ShadowMap;
  private shader: any;
  private meshes: PrimitiveMeshCache;

  constructor(love: any, shadowMap: ShadowMap, shader: any, meshes: PrimitiveMeshCache) {
    this.love = love;
    this.shadowMap = shadowMap;
    this.shader = shader;
    this.meshes = meshes;
  }

  private getDataModule(): any {
    const love = this.love;
    if (!love) return null;
    if (love.data) return love.data;
    try {
      if (typeof love.openModule === "function") {
        const dm = love.openModule("data");
        if (dm) return dm;
      }
      if (typeof love._openModule === "function") {
        const dm = love._openModule("data");
        if (dm) return dm;
      }
    } catch {
      // Ignore unavailable data module.
    }
    return null;
  }

  private sendJointMatrices(name: string, jointMatrices: Float32Array | number[]): void {
    if (!this.shader) return;
    // Preferred path: direct array send (matches the love.d3 shader convention).
    try {
      this.shader.send(name, "column", jointMatrices);
      return;
    } catch (firstError) {
      // LÖVE's native Shader:send expects love::Data or JS arrays for matrix
      // arrays; fall back to uploading a ByteData payload.
      try {
        const dm = this.getDataModule();
        if (dm && typeof dm.newByteData === "function") {
          const view =
            jointMatrices instanceof Float32Array
              ? jointMatrices
              : Float32Array.from(jointMatrices as ArrayLike<number>);
          const bytes = toBuffer(view);
          const byteData = dm.newByteData(bytes);
          this.shader.send(name, "column", byteData);
          return;
        }
      } catch {
        // Fall through to rethrow the original error.
      }
      throw firstError;
    }
  }

  drawMesh(
    loveMesh: any,
    modelMat4: Mat4,
    jointMatrices?: Float32Array | number[] | null
  ): void {
    if (!loveMesh) return;
    const gfx = this.love.graphics;
    const shader = this.shader;
    const model = modelMat4 ?? new Mat4();

    shader.send("uModel", "column", model.toArray());

    const skinned = !!(jointMatrices && jointMatrices.length > 0);
    shader.send("uHasSkin", skinned ? 1 : 0);
    if (skinned) {
      this.sendJointMatrices("uJointMatrices", jointMatrices!);
    }

    gfx.draw(loveMesh);
  }

  drawModel(model: Model, modelMat4?: Mat4): void {
    if (!model || typeof (model as any).getDrawCalls !== "function") return;
    const calls = model.getDrawCalls();
    for (const call of calls) {
      const prim = call.primitive;
      if (!prim || !prim.mesh) continue;
      const world = modelMat4
        ? modelMat4.clone().mul(call.worldMatrix)
        : call.worldMatrix;
      const joints =
        prim.isSkinned && call.jointMatrices ? call.jointMatrices : null;
      this.drawMesh(prim.mesh, world, joints);
    }
  }

  private quatFromArgs(
    qx?: number | Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): Quat | null {
    if (isQuatLike(qx)) {
      const q = qx as Quat;
      return new Quat(q.x, q.y, q.z, q.w).normalize();
    }
    if (typeof qx === "number") {
      return new Quat(qx, qy ?? 0, qz ?? 0, qw ?? 1).normalize();
    }
    return null;
  }

  box(
    x: number = 0,
    y: number = 0,
    z: number = 0,
    w: number = 1,
    h?: number,
    d?: number,
    qx?: number | Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): void {
    let width: number;
    let height: number;
    let depth: number;
    if (h === undefined && d === undefined) {
      width = height = depth = w;
    } else {
      width = w;
      height = h === undefined ? 1 : h;
      depth = d === undefined ? 1 : d;
    }
    const q = this.quatFromArgs(qx, qy, qz, qw);
    const model = new Mat4().translate(x, y, z);
    if (q) model.rotateQuat(q);
    model.scale(width, height, depth);
    const mesh = this.meshes.get("box");
    this.drawMesh(mesh, model);
  }

  sphere(x: number = 0, y: number = 0, z: number = 0, radius: number = 0.5): void {
    // Cached sphere mesh has radius 0.5.
    const s = radius * 2;
    const model = new Mat4().translate(x, y, z).scale(s, s, s);
    const mesh = this.meshes.get("sphere");
    this.drawMesh(mesh, model);
  }
}

/**
 * Orthographic directional shadow map with depth-only rendering and GL state
 * save/restore. All GPU resources are allocated lazily on first use.
 */
export class ShadowMap {
  readonly love: any;

  resolution: number;
  size: number;
  near: number;
  far: number;
  bias: number;
  normalBias: number;
  center: [number, number, number];
  cullMode: "front" | "back" | "none";

  private depthCanvas: any = null;
  private shader: any = null;
  private lightViewProj: Mat4 = new Mat4();
  private meshes: PrimitiveMeshCache | null = null;
  private ownsMeshes = false;
  private disposed = false;

  constructor(love: any, opts?: ShadowMapOptions, meshes?: PrimitiveMeshCache) {
    this.love = love;
    const res = opts?.resolution ?? 1024;
    this.resolution = Math.max(1, Math.floor(res));
    this.size = opts?.size ?? 20;
    this.near = opts?.near ?? 0.5;
    this.far = opts?.far ?? 80;
    this.bias = opts?.bias ?? 0.0025;
    this.normalBias = opts?.normalBias ?? 0.02;
    const c = opts?.center;
    this.center = c ? [c[0], c[1], c[2]] : [0, 0, 0];
    this.cullMode = opts?.cullMode ?? "front";
    this.meshes = meshes ?? null;
    this.ownsMeshes = false;
  }

  setCenter(x: number, y: number, z: number): this {
    this.center = [x, y, z];
    return this;
  }

  setSize(size: number): this {
    if (Number.isFinite(size) && size > 0) this.size = size;
    return this;
  }

  setBias(bias: number, normalBias?: number): this {
    if (Number.isFinite(bias)) this.bias = bias;
    if (typeof normalBias === "number" && Number.isFinite(normalBias)) {
      this.normalBias = normalBias;
    }
    return this;
  }

  private ensureCanvas(): any {
    if (this.depthCanvas) return this.depthCanvas;
    const gfx = this.love?.graphics;
    if (!gfx || typeof gfx.newCanvas !== "function") {
      throw new Error("love.graphics is not available; open the graphics module first.");
    }
    // Use a float color Canvas (r32f -> r16f -> rgba16f -> rgba8) paired with
    // a hardware depth buffer during the shadow pass rather than sampling a
    // raw depth24 texture directly, which avoids driver quirks on headless
    // software OpenGL renderers (such as Apple Software Renderer).
    let format = "r32f";
    if (typeof gfx.getCanvasFormats === "function") {
      try {
        const supported = gfx.getCanvasFormats() ?? {};
        const preferred = ["r32f", "r16f", "rgba16f", "rgba8"];
        format = preferred.find((f) => supported[f]) ?? "rgba8";
      } catch {
        format = "r32f";
      }
    }
    this.depthCanvas = gfx.newCanvas(this.resolution, this.resolution, {
      format,
      readable: true,
      dpiscale: 1,
    });
    if (this.depthCanvas) {
      if (typeof this.depthCanvas.setFilter === "function") {
        try {
          this.depthCanvas.setFilter("nearest", "nearest");
        } catch {
          // Ignore unsupported filter settings.
        }
      }
      if (typeof this.depthCanvas.setWrap === "function") {
        try {
          this.depthCanvas.setWrap("clamp", "clamp");
        } catch {
          // Ignore unsupported wrap settings.
        }
      }
    }
    return this.depthCanvas;
  }

  private ensureShader(): any {
    if (this.shader) return this.shader;
    const gfx = this.love?.graphics;
    if (!gfx || typeof gfx.newShader !== "function") {
      throw new Error("love.graphics is not available; open the graphics module first.");
    }
    this.shader = gfx.newShader(SHADOW_DEPTH_PIXEL_SHADER, SHADOW_DEPTH_VERTEX_SHADER);
    return this.shader;
  }

  private ensureMeshes(): PrimitiveMeshCache {
    if (!this.meshes) {
      this.meshes = new PrimitiveMeshCache(this.love);
      this.ownsMeshes = true;
    }
    return this.meshes;
  }

  getDepthCanvas(): any {
    return this.ensureCanvas();
  }

  getLightViewProj(): Mat4 {
    return this.lightViewProj;
  }

  computeLightMatrix(lightDir: [number, number, number]): Mat4 {
    const rawX = lightDir?.[0] ?? 0;
    const rawY = lightDir?.[1] ?? -1;
    const rawZ = lightDir?.[2] ?? 0;
    const len = Math.hypot(rawX, rawY, rawZ);
    const inv = len > 1e-12 ? 1 / len : 1;
    const dx = len > 1e-12 ? rawX * inv : 0;
    const dy = len > 1e-12 ? rawY * inv : -1;
    const dz = len > 1e-12 ? rawZ * inv : 0;

    const [cx, cy, cz] = this.center;
    const distance = this.far * 0.5;
    const eye = new Vec3(cx - dx * distance, cy - dy * distance, cz - dz * distance);
    const target = new Vec3(cx, cy, cz);
    const up = Math.abs(dy) > 0.99 ? new Vec3(0, 0, 1) : new Vec3(0, 1, 0);

    const view = new Mat4().lookAt(eye, target, up);
    const half = this.size * 0.5;
    const proj = new Mat4().orthographic(-half, half, -half, half, this.near, this.far);
    this.lightViewProj = new Mat4().multiplyMatrices(proj, view);
    return this.lightViewProj;
  }

  render(
    lightDir: [number, number, number],
    drawCasters: (shadowPass: ShadowPassHelper) => void
  ): void {
    const gfx = this.love?.graphics;
    if (!gfx) {
      throw new Error("love.graphics is not available; open the graphics module first.");
    }

    const canvas = this.ensureCanvas();
    const shader = this.ensureShader();
    this.computeLightMatrix(lightDir);

    gfx.push("all");
    try {
      if (typeof gfx.setCanvas === "function") {
        gfx.setCanvas({ canvas, depth: true });
      }
      if (typeof gfx.setDepthMode === "function") {
        gfx.setDepthMode("lequal", true);
      }
      if (typeof gfx.setMeshCullMode === "function") {
        gfx.setMeshCullMode(this.cullMode);
      }
      if (typeof gfx.setFrontFaceWinding === "function") {
        gfx.setFrontFaceWinding("ccw");
      }
      if (typeof gfx.setBlendMode === "function") {
        gfx.setBlendMode("replace");
      }
      if (typeof gfx.setColor === "function") {
        gfx.setColor(1, 1, 1, 1);
      }
      if (typeof gfx.clear === "function") {
        gfx.clear(1, 1, 1, 1, false, true);
      }
      if (typeof gfx.setShader === "function") {
        gfx.setShader(shader);
      }

      if (typeof shader.send === "function") {
        shader.send("uLightViewProj", "column", this.lightViewProj.toArray());
      }

      const helper = new ShadowPassHelper(
        this.love,
        this,
        shader,
        this.ensureMeshes()
      );
      if (typeof drawCasters === "function") {
        drawCasters(helper);
      }
    } finally {
      gfx.pop();
    }
  }

  applyToShader(shader: any): void {
    if (!shader || typeof shader.send !== "function") return;

    if (shaderHasUniform(shader, "uShadowEnabled")) {
      shader.send("uShadowEnabled", 1);
    }

    if (shaderHasUniform(shader, "uShadowMap")) {
      const canvas = this.ensureCanvas();
      if (canvas) shader.send("uShadowMap", canvas);
    }

    if (shaderHasUniform(shader, "uLightViewProj")) {
      shader.send("uLightViewProj", "column", this.lightViewProj.toArray());
    }

    if (shaderHasUniform(shader, "uShadowBias")) {
      shader.send("uShadowBias", this.bias);
    }

    if (shaderHasUniform(shader, "uShadowNormalBias")) {
      shader.send("uShadowNormalBias", this.normalBias);
    }

    if (shaderHasUniform(shader, "uShadowTexelSize")) {
      shader.send("uShadowTexelSize", [1 / this.resolution, 1 / this.resolution]);
    }
  }

  disableOnShader(shader: any): void {
    if (!shader || typeof shader.send !== "function") return;
    if (shaderHasUniform(shader, "uShadowEnabled")) {
      shader.send("uShadowEnabled", 0);
    }
  }

  dispose(): void {
    if (this.disposed) return;
    this.disposed = true;

    if (this.depthCanvas && typeof this.depthCanvas.release === "function") {
      try {
        this.depthCanvas.release();
      } catch {
        // Ignore already-released canvas.
      }
    }
    this.depthCanvas = null;

    if (this.shader && typeof this.shader.release === "function") {
      try {
        this.shader.release();
      } catch {
        // Ignore already-released shader.
      }
    }
    this.shader = null;

    if (this.ownsMeshes && this.meshes) {
      this.meshes.dispose();
    }
    this.meshes = null;
    this.ownsMeshes = false;
  }
}
