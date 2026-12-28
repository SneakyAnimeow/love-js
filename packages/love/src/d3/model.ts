/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

// glTF-style 3D model loader, skeletal animation and GPU skinning for love.d3.

import { Mat4, Quat, Vec3, mat4 } from "./math.ts";
import { Material } from "./material.ts";
import {
  VERTEX_FORMAT_3D,
  createLoveMeshFromGeometry,
} from "./primitives.ts";

export const VERTEX_FORMAT_3D_SKINNED: Array<[string, string, number]> = [
  ["VertexPosition", "float", 3],
  ["VertexTexCoord", "float", 2],
  ["VertexNormal", "float", 3],
  ["VertexJoints", "float", 4],
  ["VertexWeights", "float", 4],
];

export const MAX_SKIN_JOINTS = 64;

export interface ParsedPrimitive {
  vertices: Float32Array;
  joints: Float32Array | null;
  weights: Float32Array | null;
  indices: Uint32Array;
  materialIndex: number;
  min: [number, number, number];
  max: [number, number, number];
}

export interface ParsedMesh {
  name: string;
  primitives: ParsedPrimitive[];
}

export interface ParsedMaterial {
  name: string;
  baseColor: [number, number, number, number];
  metallic: number;
  roughness: number;
  emissive: [number, number, number];
  alphaCutoff: number;
  doubleSided: boolean;
  unlit: boolean;
  baseColorTextureIndex: number;
  normalTextureIndex: number;
  metallicRoughnessTextureIndex: number;
  emissiveTextureIndex: number;
  aoTextureIndex: number;
}

export interface ParsedTexture {
  name: string;
  uri?: string | null;
  mimeType?: string | null;
  data?: Uint8Array | Buffer | null;
}

export interface ParsedNode {
  name: string;
  parent: number;
  children: number[];
  meshIndex: number;
  skinIndex: number;
  translation: [number, number, number];
  rotation: [number, number, number, number];
  scale: [number, number, number];
  matrix: Float32Array | number[] | null;
}

export interface ParsedSkin {
  name: string;
  joints: number[];
  inverseBindMatrices: Float32Array;
}

export interface ParsedAnimChannel {
  targetNode: number;
  path: "translation" | "rotation" | "scale";
  interpolation: "linear" | "step" | "cubicspline";
  times: Float32Array;
  values: Float32Array;
}

export interface ParsedAnimation {
  name: string;
  duration: number;
  channels: ParsedAnimChannel[];
}

export interface ParsedModelData {
  meshes: ParsedMesh[];
  materials: ParsedMaterial[];
  textures: ParsedTexture[];
  nodes: ParsedNode[];
  rootNodes: number[];
  skins: ParsedSkin[];
  animations: ParsedAnimation[];
  bounds: { min: [number, number, number]; max: [number, number, number] };
}

export interface PlayAnimationOptions {
  loop?: boolean;
  speed?: number;
  time?: number;
}

export interface ModelDrawPrimitive {
  mesh: any;
  material: Material;
  skinIndex: number;
  isSkinned: boolean;
}

export interface ModelDrawCall {
  worldMatrix: Mat4;
  primitive: ModelDrawPrimitive;
  jointMatrices: Float32Array | null;
}

interface ModelNode {
  name: string;
  parent: number;
  children: number[];
  meshIndex: number;
  skinIndex: number;
  translation: Vec3;
  rotation: Quat;
  scale: Vec3;
  baseMatrix: Mat4 | null;
}

interface RestNodePose {
  translation: Vec3;
  rotation: Quat;
  scale: Vec3;
  baseMatrix: Mat4 | null;
}

interface BuiltPrimitive {
  mesh: any;
  material: Material;
  hasSkinData: boolean;
}

interface ByteSource {
  buffer: ArrayBufferLike;
  byteOffset: number;
  byteLength: number;
}

function toArrayVec3(v: any, fallback: [number, number, number]): [number, number, number] {
  if (Array.isArray(v)) return [v[0] ?? fallback[0], v[1] ?? fallback[1], v[2] ?? fallback[2]];
  if (v && typeof v === "object") {
    return [v.x ?? fallback[0], v.y ?? fallback[1], v.z ?? fallback[2]];
  }
  return [fallback[0], fallback[1], fallback[2]];
}

function toArrayQuat(v: any, fallback: [number, number, number, number]): [number, number, number, number] {
  if (Array.isArray(v)) {
    return [v[0] ?? 0, v[1] ?? 0, v[2] ?? 0, v[3] ?? 1];
  }
  if (v && typeof v === "object") {
    return [v.x ?? 0, v.y ?? 0, v.z ?? 0, v.w ?? 1];
  }
  return fallback;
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

function isVec3Like(v: any): boolean {
  if (Array.isArray(v)) return true;
  return !!v && typeof v === "object" && typeof v.x === "number";
}

function isBufferLike(v: any): v is ByteSource {
  return !!v && typeof v === "object" && v.buffer instanceof ArrayBuffer;
}

function makeBuffer(view: ByteSource): any {
  if (typeof Buffer === "undefined") return view;
  return Buffer.from(view.buffer, view.byteOffset, view.byteLength);
}

function identityJointBuffer(): Float32Array {
  const buf = new Float32Array(MAX_SKIN_JOINTS * 16);
  for (let i = 0; i < MAX_SKIN_JOINTS; i++) {
    const o = i * 16;
    buf[o] = 1;
    buf[o + 5] = 1;
    buf[o + 10] = 1;
    buf[o + 15] = 1;
  }
  return buf;
}

function decomposeMatrix(m: Mat4): {
  translation: [number, number, number];
  rotation: [number, number, number, number];
  scale: [number, number, number];
} {
  const d = m.data;
  const translation: [number, number, number] = [d[12], d[13], d[14]];
  const sx = Math.hypot(d[0], d[1], d[2]);
  const sy = Math.hypot(d[4], d[5], d[6]);
  const sz = Math.hypot(d[8], d[9], d[10]);
  const q = new Quat().fromMat4(m);
  return {
    translation,
    rotation: [q.x, q.y, q.z, q.w],
    scale: [sx > 1e-12 ? sx : 1, sy > 1e-12 ? sy : 1, sz > 1e-12 ? sz : 1],
  };
}

/**
 * A loaded 3D model with a node hierarchy, materials, GPU meshes, skeletal
 * skinning and keyframe animation playback.
 */
export class Model {
  readonly love: any;

  private parsed: ParsedModelData;
  private nodes: ModelNode[] = [];
  private restPoses: RestNodePose[] = [];
  private worldMatrices: Mat4[] = [];
  private localScratch: Mat4 = mat4();
  private transformsDirty = true;

  private materials: Material[] = [];
  private defaultMaterial: Material = new Material();
  private textures: any[] = [];
  private builtMeshes: BuiltPrimitive[][] = [];
  private ownedMeshes: any[] = [];
  private ownedTextures: any[] = [];

  private skins: ParsedSkin[] = [];
  private jointMatrices: Float32Array[] = [];

  private animations: ParsedAnimation[] = [];
  private currentAnimation = -1;
  private animationTime = 0;
  private animationSpeed = 1;
  private animationLoop = true;
  private animationPlaying = false;

  private boundsMin: Vec3 = new Vec3();
  private boundsMax: Vec3 = new Vec3();

  private scratchVec: [number, number, number] = [0, 0, 0];
  private scratchQuat: [number, number, number, number] = [0, 0, 0, 1];
  private tmpQuatA: Quat = new Quat();
  private tmpQuatB: Quat = new Quat();

  private disposed = false;

  constructor(
    love: any,
    source: string | Uint8Array | any,
    options?: { baseDir?: string; parseData?: ParsedModelData }
  ) {
    this.love = love;

    let parsed: ParsedModelData;
    if (options?.parseData) {
      parsed = options.parseData;
    } else {
      parsed = this.parseSource(source, options?.baseDir);
    }
    this.parsed = parsed;

    const baseDir = options?.baseDir;

    // Textures.
    const parsedTextures = parsed.textures ?? [];
    for (const tex of parsedTextures) {
      this.textures.push(this.loadTexture(tex, baseDir));
    }

    // Materials.
    const parsedMaterials = parsed.materials ?? [];
    for (const mat of parsedMaterials) {
      this.materials.push(this.createMaterial(mat));
    }

    // Meshes & primitives.
    const parsedMeshes = parsed.meshes ?? [];
    for (const mesh of parsedMeshes) {
      const prims: BuiltPrimitive[] = [];
      for (const primitive of mesh.primitives ?? []) {
        prims.push(this.createBuiltPrimitive(primitive));
      }
      this.builtMeshes.push(prims);
    }

    // Nodes.
    const parsedNodes = parsed.nodes ?? [];
    for (let i = 0; i < parsedNodes.length; i++) {
      const pn = parsedNodes[i];
      let translation = new Vec3(
        pn.translation?.[0] ?? 0,
        pn.translation?.[1] ?? 0,
        pn.translation?.[2] ?? 0
      );
      let rotation = new Quat(
        pn.rotation?.[0] ?? 0,
        pn.rotation?.[1] ?? 0,
        pn.rotation?.[2] ?? 0,
        pn.rotation?.[3] ?? 1
      ).normalize();
      let scale = new Vec3(
        pn.scale?.[0] ?? 1,
        pn.scale?.[1] ?? 1,
        pn.scale?.[2] ?? 1
      );
      let baseMatrix: Mat4 | null = null;

      if (pn.matrix && pn.matrix.length >= 16) {
        baseMatrix = new Mat4();
        for (let k = 0; k < 16; k++) {
          const value = Number((pn.matrix as any)[k]);
          baseMatrix.data[k] = Number.isFinite(value) ? value : k % 5 === 0 ? 1 : 0;
        }
        const dec = decomposeMatrix(baseMatrix);
        translation = new Vec3(dec.translation[0], dec.translation[1], dec.translation[2]);
        rotation = new Quat(dec.rotation[0], dec.rotation[1], dec.rotation[2], dec.rotation[3]).normalize();
        scale = new Vec3(dec.scale[0], dec.scale[1], dec.scale[2]);
      }

      const node: ModelNode = {
        name: pn.name ?? "",
        parent: typeof pn.parent === "number" ? pn.parent : -1,
        children: Array.isArray(pn.children) ? pn.children.slice() : [],
        meshIndex: typeof pn.meshIndex === "number" ? pn.meshIndex : -1,
        skinIndex: typeof pn.skinIndex === "number" ? pn.skinIndex : -1,
        translation,
        rotation,
        scale,
        baseMatrix,
      };
      this.nodes.push(node);
      this.restPoses.push({
        translation: translation.clone(),
        rotation: rotation.clone(),
        scale: scale.clone(),
        baseMatrix: baseMatrix ? baseMatrix.clone() : null,
      });
      this.worldMatrices.push(mat4());
    }

    // Skins. Each skin gets identity-filled joint buffers for unused slots.
    this.skins = parsed.skins ?? [];
    for (let i = 0; i < this.skins.length; i++) {
      this.jointMatrices.push(identityJointBuffer());
    }

    // Animations.
    this.animations = parsed.animations ?? [];

    // Bounds.
    const bounds = parsed.bounds;
    if (bounds && bounds.min && bounds.max) {
      this.boundsMin = new Vec3(bounds.min[0], bounds.min[1], bounds.min[2]);
      this.boundsMax = new Vec3(bounds.max[0], bounds.max[1], bounds.max[2]);
    } else {
      this.boundsMin = new Vec3();
      this.boundsMax = new Vec3();
    }

    this.transformsDirty = true;
    this.updateTransforms();
  }

  // --- Loading helpers ---

  private parseSource(source: any, baseDir?: string): ParsedModelData {
    const love = this.love;
    let mod: any = null;
    if (love && typeof love._openModule === "function") {
      mod = love._openModule("_d3model");
    } else if (love && typeof love.openModule === "function") {
      mod = love.openModule("_d3model");
    }
    if (!mod || typeof mod.parseModel !== "function") {
      throw new Error(
        "love.d3 Model requires the _d3model module (love._openModule('_d3model').parseModel)."
      );
    }
    return mod.parseModel(source, baseDir);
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

  private loadTexture(parsed: ParsedTexture, baseDir?: string): any {
    const gfx = this.love?.graphics;
    if (!gfx || typeof gfx.newImage !== "function") return null;

    try {
      if (parsed.data && parsed.data.length > 0) {
        let image: any;
        const dm = this.getDataModule();
        if (dm && typeof dm.newByteData === "function" && isBufferLike(parsed.data)) {
          const bytes = makeBuffer(parsed.data);
          const byteData = dm.newByteData(bytes);
          image = gfx.newImage(byteData);
        } else {
          image = gfx.newImage(parsed.data);
        }
        if (image && typeof image.setFilter === "function") {
          try {
            image.setFilter("linear", "linear");
          } catch {
            // Ignore unsupported filter settings.
          }
        }
        this.ownedTextures.push(image);
        return image;
      }

      if (parsed.uri) {
        const candidates: string[] = [];
        const isAbsolute = /^(data:|https?:|file:|\/)/i.test(parsed.uri);
        if (baseDir && !isAbsolute) {
          candidates.push(baseDir.replace(/\/+$/, "") + "/" + parsed.uri);
        }
        candidates.push(parsed.uri);

        for (const uri of candidates) {
          try {
            const image = gfx.newImage(uri);
            if (image) {
              if (typeof image.setFilter === "function") {
                try {
                  image.setFilter("linear", "linear");
                } catch {
                  // Ignore unsupported filter settings.
                }
              }
              this.ownedTextures.push(image);
              return image;
            }
          } catch {
            // Try the next candidate.
          }
        }
        console.warn(
          `[love.d3] Model texture "${parsed.name || parsed.uri}" could not be loaded.`
        );
      }
    } catch (err) {
      console.warn(
        `[love.d3] Failed to load model texture "${parsed.name || parsed.uri || "<embedded>"}":`,
        err
      );
    }

    return null;
  }

  private createMaterial(pm: ParsedMaterial): Material {
    const textureIndex = typeof pm.baseColorTextureIndex === "number" ? pm.baseColorTextureIndex : -1;
    const baseTex =
      textureIndex >= 0 && textureIndex < this.textures.length ? this.textures[textureIndex] : null;

    const baseColor = Array.isArray(pm.baseColor) ? pm.baseColor : [1, 1, 1, 1];
    const emissive = Array.isArray(pm.emissive) ? pm.emissive : [0, 0, 0];
    const mat = new Material({
      baseColor: [
        baseColor[0] ?? 1,
        baseColor[1] ?? 1,
        baseColor[2] ?? 1,
        baseColor[3] ?? 1,
      ],
      metallic: typeof pm.metallic === "number" ? pm.metallic : 0,
      roughness: typeof pm.roughness === "number" ? pm.roughness : 0.6,
      emissive: [emissive[0] ?? 0, emissive[1] ?? 0, emissive[2] ?? 0],
      alphaCutoff: typeof pm.alphaCutoff === "number" ? pm.alphaCutoff : 0,
      doubleSided: !!pm.doubleSided,
      unlit: !!pm.unlit,
      texture: baseTex,
    });

    // Keep extra PBR texture slots accessible for shaders/passes that support them.
    const pick = (idx: number): any =>
      typeof idx === "number" && idx >= 0 && idx < this.textures.length
        ? this.textures[idx]
        : null;
    (mat as any).normalTexture = pick(pm.normalTextureIndex);
    (mat as any).metallicRoughnessTexture = pick(pm.metallicRoughnessTextureIndex);
    (mat as any).emissiveTexture = pick(pm.emissiveTextureIndex);
    (mat as any).aoTexture = pick(pm.aoTextureIndex);

    return mat;
  }

  private createBuiltPrimitive(p: ParsedPrimitive): BuiltPrimitive {
    const sourceVertices =
      p.vertices instanceof Float32Array ? p.vertices : new Float32Array(p.vertices ?? []);
    const vertexCount = Math.floor(sourceVertices.length / 8);
    const vertices =
      sourceVertices.length === vertexCount * 8
        ? sourceVertices
        : sourceVertices.slice(0, vertexCount * 8);
    const indices =
      p.indices instanceof Uint32Array
        ? p.indices
        : Uint32Array.from(p.indices ?? []);

    const joints = p.joints;
    const weights = p.weights;
    const hasSkinData = !!(
      joints &&
      weights &&
      joints.length >= vertexCount * 4 &&
      weights.length >= vertexCount * 4
    );

    let mesh: any;
    if (hasSkinData) {
      mesh = this.createSkinnedLoveMesh(vertices, joints!, weights!, indices, vertexCount);
    } else {
      mesh = createLoveMeshFromGeometry(
        this.love,
        { vertices, indices, vertexCount },
        "static"
      );
    }
    this.ownedMeshes.push(mesh);

    const matIndex = p.materialIndex;
    const material =
      typeof matIndex === "number" && matIndex >= 0 && matIndex < this.materials.length
        ? this.materials[matIndex]
        : this.defaultMaterial;

    return { mesh, material, hasSkinData };
  }

  private createSkinnedLoveMesh(
    vertices: Float32Array,
    joints: Float32Array,
    weights: Float32Array,
    indices: Uint32Array,
    vertexCount: number
  ): any {
    const gfx = this.love?.graphics;
    if (!gfx || typeof gfx.newMesh !== "function") {
      throw new Error("love.graphics is not available; open the graphics module first.");
    }
    const dm = this.getDataModule();
    if (!dm || typeof dm.newByteData !== "function") {
      throw new Error("love.data module is not available (did love.openModule('data') run?)");
    }

    const interleaved = new Float32Array(vertexCount * 16);
    for (let i = 0; i < vertexCount; i++) {
      const s8 = i * 8;
      const s4 = i * 4;
      const d = i * 16;
      for (let k = 0; k < 8; k++) interleaved[d + k] = vertices[s8 + k];
      for (let k = 0; k < 4; k++) {
        interleaved[d + 8 + k] = joints[s4 + k];
        interleaved[d + 12 + k] = weights[s4 + k];
      }
    }

    const vData = dm.newByteData(makeBuffer(interleaved));
    const mesh = gfx.newMesh(VERTEX_FORMAT_3D_SKINNED, vData, "triangles", "static");
    this.setMeshIndices(mesh, indices, vertexCount, dm);
    return mesh;
  }

  private setMeshIndices(
    mesh: any,
    indices: Uint32Array,
    vertexCount: number,
    dataModule?: any
  ): void {
    const dm = dataModule ?? this.getDataModule();
    if (!dm || typeof dm.newByteData !== "function") {
      throw new Error("love.data module is not available (did love.openModule('data') run?)");
    }
    const use16 = vertexCount <= 65535;
    if (use16) {
      const indices16 = Uint16Array.from(indices);
      const iData = dm.newByteData(makeBuffer(indices16));
      mesh.setVertexMap(iData, "uint16");
    } else {
      const iData = dm.newByteData(makeBuffer(indices));
      mesh.setVertexMap(iData, "uint32");
    }
  }

  // --- Node & bounds API ---

  getNodeCount(): number {
    return this.nodes.length;
  }

  getNodeName(index: number): string {
    const node = this.nodes[index];
    return node ? node.name : "";
  }

  getNodeIndex(name: string): number {
    if (typeof name !== "string") return -1;
    for (let i = 0; i < this.nodes.length; i++) {
      if (this.nodes[i].name === name) return i;
    }
    const lower = name.toLowerCase();
    for (let i = 0; i < this.nodes.length; i++) {
      if (this.nodes[i].name.toLowerCase() === lower) return i;
    }
    return -1;
  }

  private resolveNode(nameOrIdx: string | number): number {
    if (typeof nameOrIdx === "number") {
      return Number.isInteger(nameOrIdx) && nameOrIdx >= 0 && nameOrIdx < this.nodes.length
        ? nameOrIdx
        : -1;
    }
    if (typeof nameOrIdx === "string") return this.getNodeIndex(nameOrIdx);
    return -1;
  }

  getNodeTransform(nameOrIdx: string | number): { position: Vec3; rotation: Quat; scale: Vec3 } {
    const index = this.resolveNode(nameOrIdx);
    if (index < 0) {
      throw new Error(`Model: node not found (${String(nameOrIdx)})`);
    }
    const node = this.nodes[index];
    return {
      position: node.translation.clone(),
      rotation: node.rotation.clone(),
      scale: node.scale.clone(),
    };
  }

  setNodeTransform(
    nameOrIdx: string | number,
    position?: [number, number, number] | Vec3,
    rotation?: [number, number, number, number] | Quat,
    scale?: [number, number, number] | Vec3
  ): this {
    const index = this.resolveNode(nameOrIdx);
    if (index < 0) {
      throw new Error(`Model: node not found (${String(nameOrIdx)})`);
    }
    const node = this.nodes[index];
    if (position !== undefined && isVec3Like(position)) {
      const p = toArrayVec3(position, [node.translation.x, node.translation.y, node.translation.z]);
      node.translation.set(p[0], p[1], p[2]);
      node.baseMatrix = null;
    }
    if (rotation !== undefined) {
      const r = toArrayQuat(
        rotation,
        [node.rotation.x, node.rotation.y, node.rotation.z, node.rotation.w]
      );
      node.rotation.set(r[0], r[1], r[2], r[3]).normalize();
      node.baseMatrix = null;
    }
    if (scale !== undefined && isVec3Like(scale)) {
      const s = toArrayVec3(scale, [node.scale.x, node.scale.y, node.scale.z]);
      node.scale.set(s[0], s[1], s[2]);
      node.baseMatrix = null;
    }
    this.transformsDirty = true;
    return this;
  }

  resetNodeTransforms(): this {
    for (let i = 0; i < this.nodes.length; i++) {
      const node = this.nodes[i];
      const rest = this.restPoses[i];
      node.translation.copy(rest.translation);
      node.rotation.copy(rest.rotation);
      node.scale.copy(rest.scale);
      node.baseMatrix = rest.baseMatrix ? rest.baseMatrix.clone() : null;
    }
    this.transformsDirty = true;
    return this;
  }

  getBoundingBox(): { min: Vec3; max: Vec3 } {
    return { min: this.boundsMin.clone(), max: this.boundsMax.clone() };
  }

  getMaterials(): Material[] {
    return this.materials.slice();
  }

  // --- Animation API ---

  getAnimationCount(): number {
    return this.animations.length;
  }

  getAnimationNames(): string[] {
    return this.animations.map((anim) => anim.name ?? "");
  }

  private resolveAnimation(nameOrIdx: string | number): number {
    if (typeof nameOrIdx === "number") {
      return Number.isInteger(nameOrIdx) && nameOrIdx >= 0 && nameOrIdx < this.animations.length
        ? nameOrIdx
        : -1;
    }
    if (typeof nameOrIdx !== "string") return -1;
    for (let i = 0; i < this.animations.length; i++) {
      if (this.animations[i].name === nameOrIdx) return i;
    }
    const lower = nameOrIdx.toLowerCase();
    for (let i = 0; i < this.animations.length; i++) {
      if ((this.animations[i].name ?? "").toLowerCase() === lower) return i;
    }
    return -1;
  }

  getAnimationDuration(nameOrIdx: string | number): number {
    const index = this.resolveAnimation(nameOrIdx);
    if (index < 0) return 0;
    const anim = this.animations[index];
    if (typeof anim.duration === "number" && Number.isFinite(anim.duration)) {
      return Math.max(0, anim.duration);
    }
    let maxTime = 0;
    for (const ch of anim.channels ?? []) {
      const times = ch.times;
      if (times && times.length > 0) {
        const last = times[times.length - 1];
        if (last > maxTime) maxTime = last;
      }
    }
    return maxTime;
  }

  playAnimation(nameOrIdx: string | number, opts?: PlayAnimationOptions): this {
    const index = this.resolveAnimation(nameOrIdx);
    if (index < 0) return this;

    this.currentAnimation = index;
    this.animationTime = opts?.time ?? 0;
    this.animationSpeed = typeof opts?.speed === "number" ? opts.speed : 1;
    this.animationLoop = opts?.loop !== false;
    this.animationPlaying = true;

    this.applyAnimation(this.animationTime);
    this.transformsDirty = true;
    return this;
  }

  stopAnimation(): this {
    this.animationPlaying = false;
    return this;
  }

  setAnimationTime(time: number): this {
    if (!Number.isFinite(time)) return this;
    this.animationTime = time;
    if (this.currentAnimation >= 0) {
      this.applyAnimation(this.animationTime);
      this.transformsDirty = true;
    }
    return this;
  }

  getAnimationTime(): number {
    return this.animationTime;
  }

  isPlayingAnimation(): boolean {
    return this.animationPlaying;
  }

  update(dt: number): this {
    if (this.currentAnimation >= 0) {
      const anim = this.animations[this.currentAnimation];
      if (anim && this.animationPlaying) {
        const step = (Number.isFinite(dt) ? dt : 0) * this.animationSpeed;
        this.animationTime += step;

        const duration = this.getAnimationDuration(this.currentAnimation);
        if (this.animationLoop) {
          if (duration > 0) {
            this.animationTime %= duration;
            if (this.animationTime < 0) this.animationTime += duration;
          } else {
            this.animationTime = 0;
          }
        } else {
          if (this.animationTime <= 0 && step < 0) {
            this.animationTime = 0;
            this.animationPlaying = false;
          } else if (this.animationTime >= duration) {
            this.animationTime = Math.max(0, duration);
            this.animationPlaying = false;
          }
        }

        this.applyAnimation(this.animationTime);
        this.transformsDirty = true;
      }
    }

    this.ensureTransforms();
    return this;
  }

  private normalizeQuatOut(out: number[]): void {
    const len = Math.hypot(out[0], out[1], out[2], out[3]);
    if (len > 1e-12) {
      const inv = 1 / len;
      out[0] *= inv;
      out[1] *= inv;
      out[2] *= inv;
      out[3] *= inv;
    } else {
      out[0] = 0;
      out[1] = 0;
      out[2] = 0;
      out[3] = 1;
    }
  }

  private sampleChannel(
    channel: ParsedAnimChannel,
    time: number,
    stride: number,
    out: number[]
  ): void {
    const times = channel.times;
    const values = channel.values;
    if (!times || !values || times.length === 0) return;

    const n = times.length;
    const interpolation = channel.interpolation ?? "linear";
    const cubic = interpolation === "cubicspline";

    const readKey = (key: number, comp: number): number => {
      const idx = cubic ? key * 3 + 1 : key;
      return values[idx * stride + comp] ?? 0;
    };
    const readInTangent = (key: number, comp: number): number => {
      if (!cubic) return 0;
      return values[key * 3 * stride + comp] ?? 0;
    };
    const readOutTangent = (key: number, comp: number): number => {
      if (!cubic) return 0;
      return values[(key * 3 + 2) * stride + comp] ?? 0;
    };

    if (n === 1 || time <= times[0]) {
      for (let c = 0; c < stride; c++) out[c] = readKey(0, c);
      if (stride === 4) this.normalizeQuatOut(out);
      return;
    }

    if (time >= times[n - 1]) {
      for (let c = 0; c < stride; c++) out[c] = readKey(n - 1, c);
      if (stride === 4) this.normalizeQuatOut(out);
      return;
    }

    // Binary search for the largest i with times[i] <= time.
    let lo = 0;
    let hi = n - 1;
    while (lo + 1 < hi) {
      const mid = (lo + hi) >> 1;
      if (times[mid] <= time) lo = mid;
      else hi = mid;
    }
    const i = lo;
    const t0 = times[i];
    const t1 = times[i + 1];
    const span = t1 - t0;
    const alpha = span > 1e-12 ? (time - t0) / span : 0;

    if (interpolation === "step" || alpha <= 0) {
      for (let c = 0; c < stride; c++) out[c] = readKey(i, c);
      if (stride === 4) this.normalizeQuatOut(out);
      return;
    }

    if (interpolation === "linear") {
      if (stride === 4) {
        const qa = this.tmpQuatA.set(
          readKey(i, 0),
          readKey(i, 1),
          readKey(i, 2),
          readKey(i, 3)
        );
        const qb = this.tmpQuatB.set(
          readKey(i + 1, 0),
          readKey(i + 1, 1),
          readKey(i + 1, 2),
          readKey(i + 1, 3)
        );
        qa.slerp(qb, alpha);
        out[0] = qa.x;
        out[1] = qa.y;
        out[2] = qa.z;
        out[3] = qa.w;
        this.normalizeQuatOut(out);
      } else {
        for (let c = 0; c < stride; c++) {
          const a = readKey(i, c);
          const b = readKey(i + 1, c);
          out[c] = a + (b - a) * alpha;
        }
      }
      return;
    }

    // Cubic Hermite spline.
    const a2 = alpha * alpha;
    const a3 = a2 * alpha;
    const h00 = 2 * a3 - 3 * a2 + 1;
    const h10 = a3 - 2 * a2 + alpha;
    const h01 = -2 * a3 + 3 * a2;
    const h11 = a3 - a2;
    for (let c = 0; c < stride; c++) {
      const p0 = readKey(i, c);
      const p1 = readKey(i + 1, c);
      const m0 = readOutTangent(i, c) * span;
      const m1 = readInTangent(i + 1, c) * span;
      out[c] = h00 * p0 + h10 * m0 + h01 * p1 + h11 * m1;
    }
    if (stride === 4) this.normalizeQuatOut(out);
  }

  private applyAnimation(time: number): void {
    if (this.currentAnimation < 0) return;
    const anim = this.animations[this.currentAnimation];
    if (!anim) return;

    for (const channel of anim.channels ?? []) {
      const node = this.nodes[channel.targetNode];
      if (!node) continue;

      if (channel.path === "translation") {
        this.sampleChannel(channel, time, 3, this.scratchVec);
        node.translation.set(this.scratchVec[0], this.scratchVec[1], this.scratchVec[2]);
        node.baseMatrix = null;
      } else if (channel.path === "rotation") {
        this.sampleChannel(channel, time, 4, this.scratchQuat);
        node.rotation.set(
          this.scratchQuat[0],
          this.scratchQuat[1],
          this.scratchQuat[2],
          this.scratchQuat[3]
        );
        node.baseMatrix = null;
      } else if (channel.path === "scale") {
        this.sampleChannel(channel, time, 3, this.scratchVec);
        node.scale.set(this.scratchVec[0], this.scratchVec[1], this.scratchVec[2]);
        node.baseMatrix = null;
      }
    }

    this.transformsDirty = true;
  }

  // --- Transform & skinning evaluation ---

  private computeLocalMatrix(node: ModelNode, out: Mat4): void {
    if (node.baseMatrix) {
      out.copy(node.baseMatrix);
      return;
    }
    out.compose(node.translation, node.rotation, node.scale);
  }

  private ensureTransforms(): void {
    if (this.transformsDirty) this.updateTransforms();
  }

  private updateTransforms(): void {
    this.transformsDirty = false;
    const count = this.nodes.length;
    if (count === 0) return;

    const state = new Uint8Array(count);

    const compute = (index: number): void => {
      if (index < 0 || index >= count || state[index] === 2) return;
      if (state[index] === 1) return; // cycle guard
      state[index] = 1;

      const node = this.nodes[index];
      const hasParent = node.parent >= 0 && node.parent < count && node.parent !== index;
      if (hasParent) compute(node.parent);

      this.computeLocalMatrix(node, this.localScratch);
      const world = this.worldMatrices[index];
      if (hasParent) {
        world.multiplyMatrices(this.worldMatrices[node.parent], this.localScratch);
      } else {
        world.copy(this.localScratch);
      }

      state[index] = 2;
      for (const child of node.children) compute(child);
    };

    for (let i = 0; i < count; i++) compute(i);
    this.updateSkinMatrices();
  }

  private updateSkinMatrices(): void {
    for (let s = 0; s < this.skins.length; s++) {
      const skin = this.skins[s];
      const buffer = this.jointMatrices[s];
      if (!buffer) continue;

      // Reset every slot to identity so unused joint slots are safe.
      buffer.fill(0);
      for (let i = 0; i < MAX_SKIN_JOINTS; i++) {
        const o = i * 16;
        buffer[o] = 1;
        buffer[o + 5] = 1;
        buffer[o + 10] = 1;
        buffer[o + 15] = 1;
      }

      const joints = skin.joints ?? [];
      const ibm = skin.inverseBindMatrices;
      if (!ibm || ibm.length < 16) continue;

      const maxJoints = Math.min(
        joints.length,
        MAX_SKIN_JOINTS,
        Math.floor(ibm.length / 16)
      );
      for (let i = 0; i < maxJoints; i++) {
        const nodeIndex = joints[i];
        const jointWorld = this.worldMatrices[nodeIndex];
        if (!jointWorld) continue;

        const w = jointWorld.data;
        const ib = i * 16;
        const ob = i * 16;

        for (let c = 0; c < 4; c++) {
          const b0 = ibm[ib + c * 4];
          const b1 = ibm[ib + c * 4 + 1];
          const b2 = ibm[ib + c * 4 + 2];
          const b3 = ibm[ib + c * 4 + 3];

          buffer[ob + c * 4] =
            w[0] * b0 + w[4] * b1 + w[8] * b2 + w[12] * b3;
          buffer[ob + c * 4 + 1] =
            w[1] * b0 + w[5] * b1 + w[9] * b2 + w[13] * b3;
          buffer[ob + c * 4 + 2] =
            w[2] * b0 + w[6] * b1 + w[10] * b2 + w[14] * b3;
          buffer[ob + c * 4 + 3] =
            w[3] * b0 + w[7] * b1 + w[11] * b2 + w[15] * b3;
        }
      }
    }
  }

  getSkinJointMatrices(skinIndex: number): Float32Array | null {
    this.ensureTransforms();
    if (
      !Number.isInteger(skinIndex) ||
      skinIndex < 0 ||
      skinIndex >= this.jointMatrices.length
    ) {
      return null;
    }
    return this.jointMatrices[skinIndex];
  }

  // --- Drawing interface ---

  getDrawCalls(): ModelDrawCall[] {
    this.ensureTransforms();

    const calls: ModelDrawCall[] = [];
    for (let n = 0; n < this.nodes.length; n++) {
      const node = this.nodes[n];
      if (node.meshIndex < 0 || node.meshIndex >= this.builtMeshes.length) continue;

      const worldMatrix = this.worldMatrices[n];
      const builtPrims = this.builtMeshes[node.meshIndex];
      const skinIndex =
        node.skinIndex >= 0 && node.skinIndex < this.skins.length ? node.skinIndex : -1;

      for (const prim of builtPrims) {
        const skinned = prim.hasSkinData && skinIndex >= 0;
        calls.push({
          worldMatrix,
          primitive: {
            mesh: prim.mesh,
            material: prim.material,
            skinIndex,
            isSkinned: skinned,
          },
          jointMatrices: skinned ? this.jointMatrices[skinIndex] : null,
        });
      }
    }
    return calls;
  }

  dispose(): void {
    if (this.disposed) return;
    this.disposed = true;

    for (const mesh of this.ownedMeshes) {
      if (mesh && typeof mesh.release === "function") {
        try {
          mesh.release();
        } catch {
          // Ignore already-released meshes.
        }
      }
    }
    this.ownedMeshes.length = 0;

    for (const texture of this.ownedTextures) {
      if (texture && typeof texture.release === "function") {
        try {
          texture.release();
        } catch {
          // Ignore already-released textures.
        }
      }
    }
    this.ownedTextures.length = 0;

    for (const prims of this.builtMeshes) {
      for (const prim of prims) prim.mesh = null;
    }
    this.textures.length = 0;
    this.parsed = { ...this.parsed, textures: [], meshes: [] };
  }
}
