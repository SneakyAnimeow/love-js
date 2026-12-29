/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

// Procedural 3D geometry for love.d3.
// Vertex layout: 8 floats (32 bytes) per vertex:
//   position (3), texcoord (2), normal (3).
// All triangles are CCW outward-facing in a right-handed coordinate system.

export const VERTEX_FORMAT_3D: Array<[string, string, number]> = [
  ["VertexPosition", "float", 3],
  ["VertexTexCoord", "float", 2],
  ["VertexNormal", "float", 3],
];

export interface GeometryData {
  vertices: Float32Array;
  indices: Uint32Array;
  vertexCount: number;
}

class GeometryBuilder {
  positions: number[] = [];
  uvs: number[] = [];
  normals: number[] = [];
  indices: number[] = [];

  addVertex(
    px: number,
    py: number,
    pz: number,
    u: number,
    v: number,
    nx: number,
    ny: number,
    nz: number
  ): number {
    const index = this.positions.length / 3;
    this.positions.push(px, py, pz);
    this.uvs.push(u, v);
    this.normals.push(nx, ny, nz);
    return index;
  }

  addTriangle(a: number, b: number, c: number): void {
    this.indices.push(a, b, c);
  }

  addQuad(a: number, b: number, c: number, d: number): void {
    this.indices.push(a, b, c, a, c, d);
  }

  build(): GeometryData {
    const vertexCount = this.positions.length / 3;
    const vertices = new Float32Array(vertexCount * 8);
    for (let i = 0; i < vertexCount; i++) {
      const vi = i * 8;
      const pi = i * 3;
      const ti = i * 2;
      vertices[vi] = this.positions[pi];
      vertices[vi + 1] = this.positions[pi + 1];
      vertices[vi + 2] = this.positions[pi + 2];
      vertices[vi + 3] = this.uvs[ti];
      vertices[vi + 4] = this.uvs[ti + 1];
      vertices[vi + 5] = this.normals[pi];
      vertices[vi + 6] = this.normals[pi + 1];
      vertices[vi + 7] = this.normals[pi + 2];
    }
    return {
      vertices,
      indices: Uint32Array.from(this.indices),
      vertexCount,
    };
  }
}

function addBoxFace(
  b: GeometryBuilder,
  px: number,
  py: number,
  pz: number,
  ux: number,
  uy: number,
  uz: number,
  vx: number,
  vy: number,
  vz: number,
  nx: number,
  ny: number,
  nz: number
): void {
  const i0 = b.addVertex(px, py, pz, 0, 0, nx, ny, nz);
  const i1 = b.addVertex(px + ux, py + uy, pz + uz, 1, 0, nx, ny, nz);
  const i2 = b.addVertex(px + ux + vx, py + uy + vy, pz + uz + vz, 1, 1, nx, ny, nz);
  const i3 = b.addVertex(px + vx, py + vy, pz + vz, 0, 1, nx, ny, nz);
  b.addQuad(i0, i1, i2, i3);
}

export function createBoxGeometry(w = 1, h = 1, d = 1): GeometryData {
  const hx = w * 0.5;
  const hy = h * 0.5;
  const hz = d * 0.5;
  const b = new GeometryBuilder();

  // +X
  addBoxFace(b, hx, -hy, hz, 0, 0, -2 * hz, 0, 2 * hy, 0, 1, 0, 0);
  // -X
  addBoxFace(b, -hx, -hy, -hz, 0, 0, 2 * hz, 0, 2 * hy, 0, -1, 0, 0);
  // +Y
  addBoxFace(b, -hx, hy, hz, 2 * hx, 0, 0, 0, 0, -2 * hz, 0, 1, 0);
  // -Y
  addBoxFace(b, -hx, -hy, -hz, 2 * hx, 0, 0, 0, 0, 2 * hz, 0, -1, 0);
  // +Z
  addBoxFace(b, -hx, -hy, hz, 2 * hx, 0, 0, 0, 2 * hy, 0, 0, 0, 1);
  // -Z
  addBoxFace(b, hx, -hy, -hz, -2 * hx, 0, 0, 0, 2 * hy, 0, 0, 0, -1);

  return b.build();
}

export function createSphereGeometry(
  radius = 0.5,
  segments = 24,
  rings = 16
): GeometryData {
  const seg = Math.max(3, Math.floor(segments));
  const ring = Math.max(2, Math.floor(rings));
  const b = new GeometryBuilder();
  const stride = seg + 1;

  for (let i = 0; i <= ring; i++) {
    const v = i / ring;
    const phi = v * Math.PI;
    const sinPhi = Math.sin(phi);
    const cosPhi = Math.cos(phi);
    for (let j = 0; j <= seg; j++) {
      const u = j / seg;
      const theta = u * Math.PI * 2;
      const nx = sinPhi * Math.cos(theta);
      const ny = cosPhi;
      const nz = sinPhi * Math.sin(theta);
      b.addVertex(nx * radius, ny * radius, nz * radius, u, v, nx, ny, nz);
    }
  }

  for (let i = 0; i < ring; i++) {
    for (let j = 0; j < seg; j++) {
      const a = i * stride + j;
      const bb = i * stride + j + 1;
      const c = (i + 1) * stride + j;
      const d = (i + 1) * stride + j + 1;
      if (i === 0) {
        b.addTriangle(bb, d, c);
      } else if (i === ring - 1) {
        b.addTriangle(a, bb, c);
      } else {
        b.addQuad(a, bb, d, c);
      }
    }
  }
  return b.build();
}

export function createPlaneGeometry(
  w = 1,
  d = 1,
  subdivX = 1,
  subdivZ = 1
): GeometryData {
  const sx = Math.max(1, Math.floor(subdivX));
  const sz = Math.max(1, Math.floor(subdivZ));
  const b = new GeometryBuilder();
  const stride = sx + 1;

  for (let iz = 0; iz <= sz; iz++) {
    const v = iz / sz;
    const z = -d * 0.5 + v * d;
    for (let ix = 0; ix <= sx; ix++) {
      const u = ix / sx;
      const x = -w * 0.5 + u * w;
      b.addVertex(x, 0, z, u, v, 0, 1, 0);
    }
  }

  for (let iz = 0; iz < sz; iz++) {
    for (let ix = 0; ix < sx; ix++) {
      const i0 = iz * stride + ix;
      const i1 = i0 + 1;
      const i2 = (iz + 1) * stride + ix;
      const i3 = i2 + 1;
      b.addTriangle(i0, i2, i1);
      b.addTriangle(i1, i2, i3);
    }
  }
  return b.build();
}

export function createQuadGeometry(w = 1, h = 1): GeometryData {
  const hw = w * 0.5;
  const hh = h * 0.5;
  const b = new GeometryBuilder();
  const i0 = b.addVertex(-hw, -hh, 0, 0, 1, 0, 0, 1);
  const i1 = b.addVertex(hw, -hh, 0, 1, 1, 0, 0, 1);
  const i2 = b.addVertex(hw, hh, 0, 1, 0, 0, 0, 1);
  const i3 = b.addVertex(-hw, hh, 0, 0, 0, 0, 0, 1);
  b.addQuad(i0, i1, i2, i3);
  return b.build();
}

function addDiscCap(
  b: GeometryBuilder,
  y: number,
  radius: number,
  segments: number,
  up: boolean
): void {
  const ny = up ? 1 : -1;
  const center = b.addVertex(0, y, 0, 0.5, 0.5, 0, ny, 0);
  const rimStart = b.positions.length / 3;
  for (let j = 0; j <= segments; j++) {
    const u = j / segments;
    const theta = u * Math.PI * 2;
    const c = Math.cos(theta);
    const s = Math.sin(theta);
    b.addVertex(
      radius * c,
      y,
      radius * s,
      0.5 + 0.5 * c,
      0.5 + 0.5 * s,
      0,
      ny,
      0
    );
  }
  for (let j = 0; j < segments; j++) {
    const r0 = rimStart + j;
    const r1 = rimStart + j + 1;
    if (up) {
      b.addTriangle(center, r1, r0);
    } else {
      b.addTriangle(center, r0, r1);
    }
  }
}

export function createCylinderGeometry(
  radiusTop = 0.5,
  radiusBottom = 0.5,
  height = 1,
  segments = 24,
  capped = true
): GeometryData {
  const seg = Math.max(3, Math.floor(segments));
  const rT = Math.max(0, radiusTop);
  const rB = Math.max(0, radiusBottom);
  const halfH = height * 0.5;
  const b = new GeometryBuilder();

  const drdy = (rT - rB) / (height !== 0 ? height : 1);
  const nyRaw = -drdy;
  const nLen = Math.hypot(1, nyRaw);
  const radialN = 1 / nLen;
  const ny = nyRaw / nLen;

  for (let j = 0; j <= seg; j++) {
    const u = j / seg;
    const theta = u * Math.PI * 2;
    const c = Math.cos(theta);
    const s = Math.sin(theta);
    // Top row (v = 0), then bottom row (v = 1).
    b.addVertex(rT * c, halfH, rT * s, u, 0, c * radialN, ny, s * radialN);
    b.addVertex(rB * c, -halfH, rB * s, u, 1, c * radialN, ny, s * radialN);
  }

  for (let j = 0; j < seg; j++) {
    const t0 = j * 2;
    const b0 = j * 2 + 1;
    const t1 = (j + 1) * 2;
    const b1 = (j + 1) * 2 + 1;
    if (rT > 0 && rB > 0) {
      b.addTriangle(t0, t1, b0);
      b.addTriangle(t1, b1, b0);
    } else if (rT > 0) {
      b.addTriangle(t0, t1, b0);
    } else if (rB > 0) {
      b.addTriangle(t1, b1, b0);
    }
  }

  if (capped) {
    if (rT > 0) addDiscCap(b, halfH, rT, seg, true);
    if (rB > 0) addDiscCap(b, -halfH, rB, seg, false);
  }
  return b.build();
}

export function createConeGeometry(
  radius = 0.5,
  height = 1,
  segments = 24,
  capped = true
): GeometryData {
  const seg = Math.max(3, Math.floor(segments));
  const r = Math.max(0, radius);
  const halfH = height * 0.5;
  const b = new GeometryBuilder();

  const nLen = Math.hypot(height, r) || 1;
  const radialN = height / nLen;
  const ny = r / nLen;

  for (let j = 0; j <= seg; j++) {
    const u = j / seg;
    const theta = u * Math.PI * 2;
    const c = Math.cos(theta);
    const s = Math.sin(theta);
    b.addVertex(
      r * c,
      -halfH,
      r * s,
      u,
      1,
      c * radialN,
      ny,
      s * radialN
    );
  }

  for (let j = 0; j < seg; j++) {
    const uMid = (j + 0.5) / seg;
    const thetaMid = uMid * Math.PI * 2;
    const cm = Math.cos(thetaMid);
    const sm = Math.sin(thetaMid);
    const apex = b.addVertex(
      0,
      halfH,
      0,
      uMid,
      0,
      cm * radialN,
      ny,
      sm * radialN
    );
    b.addTriangle(apex, j + 1, j);
  }

  if (capped && r > 0) {
    addDiscCap(b, -halfH, r, seg, false);
  }
  return b.build();
}

export function createCapsuleGeometry(
  radius = 0.25,
  length = 0.5,
  segments = 24,
  rings = 8
): GeometryData {
  const seg = Math.max(3, Math.floor(segments));
  const ring = Math.max(1, Math.floor(rings));
  const r = Math.max(0, radius);
  const halfLen = length * 0.5;
  const b = new GeometryBuilder();
  const stride = seg + 1;
  const rowCount = 2 * ring + 2;

  const addRow = (phi: number, centerY: number, rowIndex: number): void => {
    const sinPhi = Math.sin(phi);
    const cosPhi = Math.cos(phi);
    const v = rowIndex / (rowCount - 1);
    for (let j = 0; j <= seg; j++) {
      const u = j / seg;
      const theta = u * Math.PI * 2;
      const c = Math.cos(theta);
      const s = Math.sin(theta);
      const nx = sinPhi * c;
      const ny = cosPhi;
      const nz = sinPhi * s;
      b.addVertex(
        r * nx,
        centerY + r * ny,
        r * nz,
        u,
        v,
        nx,
        ny,
        nz
      );
    }
  };

  let row = 0;
  for (let i = 0; i <= ring; i++) {
    const phi = (i / ring) * (Math.PI * 0.5);
    addRow(phi, halfLen, row++);
  }
  for (let i = 0; i <= ring; i++) {
    const phi = Math.PI * 0.5 + (i / ring) * (Math.PI * 0.5);
    addRow(phi, -halfLen, row++);
  }

  for (let i = 0; i < rowCount - 1; i++) {
    for (let j = 0; j < seg; j++) {
      const a = i * stride + j;
      const bb = i * stride + j + 1;
      const c = (i + 1) * stride + j;
      const d = (i + 1) * stride + j + 1;
      if (i === 0) {
        b.addTriangle(bb, d, c);
      } else if (i === rowCount - 2) {
        b.addTriangle(a, bb, c);
      } else {
        b.addQuad(a, bb, d, c);
      }
    }
  }
  return b.build();
}

export function createTorusGeometry(
  radius = 0.35,
  tube = 0.15,
  radialSegments = 16,
  tubularSegments = 32
): GeometryData {
  const radial = Math.max(3, Math.floor(radialSegments));
  const tubular = Math.max(3, Math.floor(tubularSegments));
  const b = new GeometryBuilder();
  const stride = radial + 1;

  for (let i = 0; i <= tubular; i++) {
    const u = i / tubular;
    const theta = u * Math.PI * 2;
    const cosU = Math.cos(theta);
    const sinU = Math.sin(theta);
    for (let j = 0; j <= radial; j++) {
      const v = j / radial;
      const phi = v * Math.PI * 2;
      const cosV = Math.cos(phi);
      const sinV = Math.sin(phi);
      const nx = cosV * cosU;
      const ny = sinV;
      const nz = cosV * sinU;
      const ringRadius = radius + tube * cosV;
      b.addVertex(
        ringRadius * cosU,
        tube * sinV,
        ringRadius * sinU,
        u,
        v,
        nx,
        ny,
        nz
      );
    }
  }

  for (let i = 0; i < tubular; i++) {
    for (let j = 0; j < radial; j++) {
      const a = i * stride + j;
      const bb = i * stride + j + 1;
      const c = (i + 1) * stride + j;
      const d = (i + 1) * stride + j + 1;
      b.addTriangle(a, bb, c);
      b.addTriangle(bb, d, c);
    }
  }
  return b.build();
}

export function createSkyboxCubeGeometry(): GeometryData {
  const box = createBoxGeometry(2, 2, 2);
  const vertices = new Float32Array(box.vertices);
  for (let i = 0; i < vertices.length; i += 8) {
    vertices[i + 5] = -vertices[i + 5];
    vertices[i + 6] = -vertices[i + 6];
    vertices[i + 7] = -vertices[i + 7];
  }
  const indices = new Uint32Array(box.indices);
  for (let i = 0; i < indices.length; i += 3) {
    const tmp = indices[i + 1];
    indices[i + 1] = indices[i + 2];
    indices[i + 2] = tmp;
  }
  return {
    vertices,
    indices,
    vertexCount: box.vertexCount,
  };
}

export function createLoveMeshFromGeometry(
  love: any,
  geom: GeometryData,
  usage?: string
): any {
  let dataModule = love?.data;
  if (!dataModule && typeof love?.openModule === "function") {
    const opened = love.openModule("data");
    dataModule = opened ?? love?.data;
  }
  if (!dataModule) {
    throw new Error("love.data module is not available (did love.openModule('data') run?)");
  }

  const vertexBuffer = Buffer.from(
    geom.vertices.buffer,
    geom.vertices.byteOffset,
    geom.vertices.byteLength
  );
  const vData = dataModule.newByteData(vertexBuffer);

  const mesh = love.graphics.newMesh(
    VERTEX_FORMAT_3D,
    vData,
    "triangles",
    usage ?? "static"
  );

  const use16 = geom.vertexCount <= 65535;
  let indexBuffer: Buffer;
  if (use16) {
    const indices16 = Uint16Array.from(geom.indices);
    indexBuffer = Buffer.from(
      indices16.buffer,
      indices16.byteOffset,
      indices16.byteLength
    );
  } else {
    indexBuffer = Buffer.from(
      geom.indices.buffer,
      geom.indices.byteOffset,
      geom.indices.byteLength
    );
  }
  const iData = dataModule.newByteData(indexBuffer);
  mesh.setVertexMap(iData, use16 ? "uint16" : "uint32");
  return mesh;
}

export type PrimitiveKind =
  | "box"
  | "sphere"
  | "plane"
  | "quad"
  | "cylinder"
  | "cone"
  | "capsule"
  | "torus"
  | "skybox";

function createPrimitiveGeometry(kind: PrimitiveKind): GeometryData {
  switch (kind) {
    case "box":
      return createBoxGeometry();
    case "sphere":
      return createSphereGeometry();
    case "plane":
      return createPlaneGeometry(1, 1, 8, 8);
    case "quad":
      return createQuadGeometry();
    case "cylinder":
      return createCylinderGeometry();
    case "cone":
      return createConeGeometry();
    case "capsule":
      return createCapsuleGeometry();
    case "torus":
      return createTorusGeometry();
    case "skybox":
      return createSkyboxCubeGeometry();
    default:
      throw new Error(`Unknown primitive kind: ${String(kind)}`);
  }
}

export class PrimitiveMeshCache {
  private love: any;
  private usage: string;
  private meshes: Map<string, any>;

  constructor(love?: any, usage = "static") {
    this.love = love;
    this.usage = usage;
    this.meshes = new Map();
  }

  get(kind: PrimitiveKind, love?: any): any {
    const cached = this.meshes.get(kind);
    if (cached) return cached;

    const l = love ?? this.love ?? (globalThis as any).love;
    if (!l) {
      throw new Error("PrimitiveMeshCache.get requires a love instance");
    }
    const geom = createPrimitiveGeometry(kind);
    const mesh = createLoveMeshFromGeometry(l, geom, this.usage);
    this.meshes.set(kind, mesh);
    return mesh;
  }

  dispose(): void {
    for (const mesh of this.meshes.values()) {
      if (mesh && typeof mesh.release === "function") {
        mesh.release();
      }
    }
    this.meshes.clear();
  }
}
