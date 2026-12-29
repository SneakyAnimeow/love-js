/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

// Core 3D math primitives for love.d3.
// Right-handed coordinate system matching LÖVR & OpenGL:
// +X right, +Y up, -Z forward. Mat4 storage is column-major Float32Array(16).

export const DEG2RAD = Math.PI / 180;
export const RAD2DEG = 180 / Math.PI;

export function degToRad(deg: number): number {
  return deg * DEG2RAD;
}

export function radToDeg(rad: number): number {
  return rad * RAD2DEG;
}

export class Vec2 {
  x: number;
  y: number;

  constructor(x = 0, y = 0) {
    this.x = x;
    this.y = y;
  }

  set(x: number, y: number): this {
    this.x = x;
    this.y = y;
    return this;
  }

  clone(): Vec2 {
    return new Vec2(this.x, this.y);
  }

  copy(v: Vec2): this {
    this.x = v.x;
    this.y = v.y;
    return this;
  }

  add(v: Vec2): this {
    this.x += v.x;
    this.y += v.y;
    return this;
  }

  sub(v: Vec2): this {
    this.x -= v.x;
    this.y -= v.y;
    return this;
  }

  mul(v: Vec2): this {
    this.x *= v.x;
    this.y *= v.y;
    return this;
  }

  div(v: Vec2): this {
    this.x /= v.x;
    this.y /= v.y;
    return this;
  }

  scale(s: number): this {
    this.x *= s;
    this.y *= s;
    return this;
  }

  dot(v: Vec2): number {
    return this.x * v.x + this.y * v.y;
  }

  length(): number {
    return Math.hypot(this.x, this.y);
  }

  lengthSq(): number {
    return this.x * this.x + this.y * this.y;
  }

  normalize(): this {
    const len = this.length();
    if (len > 0) {
      const inv = 1 / len;
      this.x *= inv;
      this.y *= inv;
    }
    return this;
  }

  lerp(v: Vec2, t: number): this {
    this.x += (v.x - this.x) * t;
    this.y += (v.y - this.y) * t;
    return this;
  }

  distance(v: Vec2): number {
    return Math.hypot(this.x - v.x, this.y - v.y);
  }

  toArray(): [number, number] {
    return [this.x, this.y];
  }
}

export class Vec3 {
  x: number;
  y: number;
  z: number;

  constructor(x = 0, y = 0, z = 0) {
    this.x = x;
    this.y = y;
    this.z = z;
  }

  set(x: number, y?: number, z?: number): this;
  set(v: Vec3): this;
  set(x: number | Vec3, y = 0, z = 0): this {
    if (typeof x === "object") {
      this.x = x.x;
      this.y = x.y;
      this.z = x.z;
    } else {
      this.x = x;
      this.y = y;
      this.z = z;
    }
    return this;
  }

  clone(): Vec3 {
    return new Vec3(this.x, this.y, this.z);
  }

  copy(v: Vec3): this {
    this.x = v.x;
    this.y = v.y;
    this.z = v.z;
    return this;
  }

  add(v: Vec3): this {
    this.x += v.x;
    this.y += v.y;
    this.z += v.z;
    return this;
  }

  sub(v: Vec3): this {
    this.x -= v.x;
    this.y -= v.y;
    this.z -= v.z;
    return this;
  }

  mul(v: Vec3): this {
    this.x *= v.x;
    this.y *= v.y;
    this.z *= v.z;
    return this;
  }

  scale(s: number): this {
    this.x *= s;
    this.y *= s;
    this.z *= s;
    return this;
  }

  negate(): this {
    this.x = -this.x;
    this.y = -this.y;
    this.z = -this.z;
    return this;
  }

  dot(v: Vec3): number {
    return this.x * v.x + this.y * v.y + this.z * v.z;
  }

  cross(v: Vec3): this {
    const ax = this.x;
    const ay = this.y;
    const az = this.z;
    const bx = v.x;
    const by = v.y;
    const bz = v.z;
    this.x = ay * bz - az * by;
    this.y = az * bx - ax * bz;
    this.z = ax * by - ay * bx;
    return this;
  }

  length(): number {
    return Math.hypot(this.x, this.y, this.z);
  }

  lengthSq(): number {
    return this.x * this.x + this.y * this.y + this.z * this.z;
  }

  normalize(): this {
    const len = this.length();
    if (len > 0) {
      const inv = 1 / len;
      this.x *= inv;
      this.y *= inv;
      this.z *= inv;
    }
    return this;
  }

  distance(v: Vec3): number {
    return Math.hypot(this.x - v.x, this.y - v.y, this.z - v.z);
  }

  lerp(v: Vec3, t: number): this {
    this.x += (v.x - this.x) * t;
    this.y += (v.y - this.y) * t;
    this.z += (v.z - this.z) * t;
    return this;
  }

  transformMat4(m: Mat4): this {
    const d = m.data;
    const x = this.x;
    const y = this.y;
    const z = this.z;
    let w = d[3] * x + d[7] * y + d[11] * z + d[15];
    if (w === 0) w = 1;
    this.x = (d[0] * x + d[4] * y + d[8] * z + d[12]) / w;
    this.y = (d[1] * x + d[5] * y + d[9] * z + d[13]) / w;
    this.z = (d[2] * x + d[6] * y + d[10] * z + d[14]) / w;
    return this;
  }

  transformQuat(q: Quat): this {
    const vx = this.x;
    const vy = this.y;
    const vz = this.z;
    const qx = q.x;
    const qy = q.y;
    const qz = q.z;
    const qw = q.w;
    const tx = 2 * (qy * vz - qz * vy);
    const ty = 2 * (qz * vx - qx * vz);
    const tz = 2 * (qx * vy - qy * vx);
    this.x = vx + qw * tx + (qy * tz - qz * ty);
    this.y = vy + qw * ty + (qz * tx - qx * tz);
    this.z = vz + qw * tz + (qx * ty - qy * tx);
    return this;
  }

  unpack(): [number, number, number] {
    return [this.x, this.y, this.z];
  }

  toArray(): [number, number, number] {
    return [this.x, this.y, this.z];
  }
}

export class Vec4 {
  x: number;
  y: number;
  z: number;
  w: number;

  constructor(x = 0, y = 0, z = 0, w = 0) {
    this.x = x;
    this.y = y;
    this.z = z;
    this.w = w;
  }

  set(x: number, y: number, z: number, w: number): this {
    this.x = x;
    this.y = y;
    this.z = z;
    this.w = w;
    return this;
  }

  clone(): Vec4 {
    return new Vec4(this.x, this.y, this.z, this.w);
  }

  copy(v: Vec4): this {
    this.x = v.x;
    this.y = v.y;
    this.z = v.z;
    this.w = v.w;
    return this;
  }

  add(v: Vec4): this {
    this.x += v.x;
    this.y += v.y;
    this.z += v.z;
    this.w += v.w;
    return this;
  }

  sub(v: Vec4): this {
    this.x -= v.x;
    this.y -= v.y;
    this.z -= v.z;
    this.w -= v.w;
    return this;
  }

  scale(s: number): this {
    this.x *= s;
    this.y *= s;
    this.z *= s;
    this.w *= s;
    return this;
  }

  dot(v: Vec4): number {
    return this.x * v.x + this.y * v.y + this.z * v.z + this.w * v.w;
  }

  length(): number {
    return Math.hypot(this.x, this.y, this.z, this.w);
  }

  normalize(): this {
    const len = this.length();
    if (len > 0) {
      const inv = 1 / len;
      this.x *= inv;
      this.y *= inv;
      this.z *= inv;
      this.w *= inv;
    }
    return this;
  }

  lerp(v: Vec4, t: number): this {
    this.x += (v.x - this.x) * t;
    this.y += (v.y - this.y) * t;
    this.z += (v.z - this.z) * t;
    this.w += (v.w - this.w) * t;
    return this;
  }

  toArray(): [number, number, number, number] {
    return [this.x, this.y, this.z, this.w];
  }
}

export class Quat {
  x: number;
  y: number;
  z: number;
  w: number;

  constructor(x = 0, y = 0, z = 0, w = 1) {
    this.x = x;
    this.y = y;
    this.z = z;
    this.w = w;
  }

  set(x: number, y: number, z: number, w: number): this {
    this.x = x;
    this.y = y;
    this.z = z;
    this.w = w;
    return this;
  }

  identity(): this {
    this.x = 0;
    this.y = 0;
    this.z = 0;
    this.w = 1;
    return this;
  }

  clone(): Quat {
    return new Quat(this.x, this.y, this.z, this.w);
  }

  copy(q: Quat): this {
    this.x = q.x;
    this.y = q.y;
    this.z = q.z;
    this.w = q.w;
    return this;
  }

  fromAxisAngle(ax: number, ay: number, az: number, angleRad: number): this {
    const len = Math.hypot(ax, ay, az);
    if (len < 1e-12) return this.identity();
    const half = angleRad * 0.5;
    const s = Math.sin(half) / len;
    this.x = ax * s;
    this.y = ay * s;
    this.z = az * s;
    this.w = Math.cos(half);
    return this;
  }

  // Intrinsic YXZ order: R = Ry(yaw) * Rx(pitch) * Rz(roll).
  // Matches standard first-person cameras / characters (+Y up, -Z forward).
  fromEuler(yaw: number, pitch: number, roll: number): this {
    const hy = yaw * 0.5;
    const hp = pitch * 0.5;
    const hr = roll * 0.5;
    const cy = Math.cos(hy);
    const sy = Math.sin(hy);
    const cp = Math.cos(hp);
    const sp = Math.sin(hp);
    const cr = Math.cos(hr);
    const sr = Math.sin(hr);
    this.x = cy * sp * cr + sy * cp * sr;
    this.y = sy * cp * cr - cy * sp * sr;
    this.z = cy * cp * sr - sy * sp * cr;
    this.w = cy * cp * cr + sy * sp * sr;
    return this;
  }

  toEuler(): [number, number, number] {
    const x = this.x;
    const y = this.y;
    const z = this.z;
    const w = this.w;
    const m00 = 1 - 2 * (y * y + z * z);
    const m01 = 2 * (x * y - w * z);
    const m02 = 2 * (x * z + w * y);
    const m10 = 2 * (x * y + w * z);
    const m11 = 1 - 2 * (x * x + z * z);
    const m12 = 2 * (y * z - w * x);
    const m22 = 1 - 2 * (x * x + y * y);

    const sinPitch = Math.max(-1, Math.min(1, -m12));
    const pitch = Math.asin(sinPitch);
    let yaw: number;
    let roll: number;
    if (Math.abs(sinPitch) < 0.9999999) {
      yaw = Math.atan2(m02, m22);
      roll = Math.atan2(m10, m11);
    } else {
      roll = 0;
      // m12 < 0 -> pitch = +PI/2, otherwise pitch = -PI/2.
      yaw = m12 < 0 ? Math.atan2(m01, m00) : Math.atan2(-m01, m00);
    }
    // Avoid -0 leaking out of atan2/asin for identity / axis-aligned rotations.
    return [yaw === 0 ? 0 : yaw, pitch === 0 ? 0 : pitch, roll === 0 ? 0 : roll];
  }

  fromMat4(m: Mat4): this {
    const d = m.data;
    let c0x = d[0];
    let c0y = d[1];
    let c0z = d[2];
    let c1x = d[4];
    let c1y = d[5];
    let c1z = d[6];
    let c2x = d[8];
    let c2y = d[9];
    let c2z = d[10];

    const l0 = Math.hypot(c0x, c0y, c0z);
    if (l0 > 1e-12) {
      c0x /= l0;
      c0y /= l0;
      c0z /= l0;
    } else {
      c0x = 1;
      c0y = 0;
      c0z = 0;
    }
    const l1 = Math.hypot(c1x, c1y, c1z);
    if (l1 > 1e-12) {
      c1x /= l1;
      c1y /= l1;
      c1z /= l1;
    } else {
      c1x = 0;
      c1y = 1;
      c1z = 0;
    }
    const l2 = Math.hypot(c2x, c2y, c2z);
    if (l2 > 1e-12) {
      c2x /= l2;
      c2y /= l2;
      c2z /= l2;
    } else {
      c2x = 0;
      c2y = 0;
      c2z = 1;
    }

    // Matrix rows: r00 = c0x, r01 = c1x, r02 = c2x, etc.
    const r00 = c0x;
    const r10 = c0y;
    const r20 = c0z;
    const r01 = c1x;
    const r11 = c1y;
    const r21 = c1z;
    const r02 = c2x;
    const r12 = c2y;
    const r22 = c2z;

    const trace = r00 + r11 + r22;
    if (trace > 0) {
      const s = Math.sqrt(trace + 1) * 2;
      this.w = 0.25 * s;
      this.x = (r21 - r12) / s;
      this.y = (r02 - r20) / s;
      this.z = (r10 - r01) / s;
    } else if (r00 > r11 && r00 > r22) {
      const s = Math.sqrt(1 + r00 - r11 - r22) * 2;
      this.w = (r21 - r12) / s;
      this.x = 0.25 * s;
      this.y = (r01 + r10) / s;
      this.z = (r02 + r20) / s;
    } else if (r11 > r22) {
      const s = Math.sqrt(1 + r11 - r00 - r22) * 2;
      this.w = (r02 - r20) / s;
      this.x = (r01 + r10) / s;
      this.y = 0.25 * s;
      this.z = (r12 + r21) / s;
    } else {
      const s = Math.sqrt(1 + r22 - r00 - r11) * 2;
      this.w = (r10 - r01) / s;
      this.x = (r02 + r20) / s;
      this.y = (r12 + r21) / s;
      this.z = 0.25 * s;
    }
    return this.normalize();
  }

  // this = this * q (Hamilton product)
  mul(q: Quat): this {
    const ax = this.x;
    const ay = this.y;
    const az = this.z;
    const aw = this.w;
    const bx = q.x;
    const by = q.y;
    const bz = q.z;
    const bw = q.w;
    this.x = aw * bx + ax * bw + ay * bz - az * by;
    this.y = aw * by - ax * bz + ay * bw + az * bx;
    this.z = aw * bz + ax * by - ay * bx + az * bw;
    this.w = aw * bw - ax * bx - ay * by - az * bz;
    return this;
  }

  conjugate(): this {
    this.x = -this.x;
    this.y = -this.y;
    this.z = -this.z;
    return this;
  }

  invert(): this {
    const n = this.x * this.x + this.y * this.y + this.z * this.z + this.w * this.w;
    if (n > 0) {
      const inv = 1 / n;
      this.x = -this.x * inv;
      this.y = -this.y * inv;
      this.z = -this.z * inv;
      this.w = this.w * inv;
    } else {
      this.identity();
    }
    return this;
  }

  normalize(): this {
    const len = Math.hypot(this.x, this.y, this.z, this.w);
    if (len > 0) {
      const inv = 1 / len;
      this.x *= inv;
      this.y *= inv;
      this.z *= inv;
      this.w *= inv;
    } else {
      this.identity();
    }
    return this;
  }

  dot(q: Quat): number {
    return this.x * q.x + this.y * q.y + this.z * q.z + this.w * q.w;
  }

  slerp(q: Quat, t: number): this {
    let qx = q.x;
    let qy = q.y;
    let qz = q.z;
    let qw = q.w;
    let cosHalfTheta = this.x * qx + this.y * qy + this.z * qz + this.w * qw;
    if (cosHalfTheta < 0) {
      cosHalfTheta = -cosHalfTheta;
      qx = -qx;
      qy = -qy;
      qz = -qz;
      qw = -qw;
    }
    if (cosHalfTheta > 0.9999995) {
      this.x += (qx - this.x) * t;
      this.y += (qy - this.y) * t;
      this.z += (qz - this.z) * t;
      this.w += (qw - this.w) * t;
      return this.normalize();
    }
    const halfTheta = Math.acos(Math.max(-1, Math.min(1, cosHalfTheta)));
    const sinHalfTheta = Math.sqrt(Math.max(0, 1 - cosHalfTheta * cosHalfTheta));
    if (sinHalfTheta < 1e-12) return this;
    const ratioA = Math.sin((1 - t) * halfTheta) / sinHalfTheta;
    const ratioB = Math.sin(t * halfTheta) / sinHalfTheta;
    this.x = this.x * ratioA + qx * ratioB;
    this.y = this.y * ratioA + qy * ratioB;
    this.z = this.z * ratioA + qz * ratioB;
    this.w = this.w * ratioA + qw * ratioB;
    return this;
  }

  rotateVec3(v: Vec3): Vec3 {
    return new Vec3(v.x, v.y, v.z).transformQuat(this);
  }

  unpack(): [number, number, number, number] {
    return [this.x, this.y, this.z, this.w];
  }

  toArray(): [number, number, number, number] {
    return [this.x, this.y, this.z, this.w];
  }
}

export class Mat4 {
  readonly data: Float32Array;

  constructor() {
    this.data = new Float32Array(16);
    this.identity();
  }

  identity(): this {
    const d = this.data;
    d[0] = 1;
    d[1] = 0;
    d[2] = 0;
    d[3] = 0;
    d[4] = 0;
    d[5] = 1;
    d[6] = 0;
    d[7] = 0;
    d[8] = 0;
    d[9] = 0;
    d[10] = 1;
    d[11] = 0;
    d[12] = 0;
    d[13] = 0;
    d[14] = 0;
    d[15] = 1;
    return this;
  }

  clone(): Mat4 {
    return new Mat4().copy(this);
  }

  copy(m: Mat4): this {
    this.data.set(m.data);
    return this;
  }

  set(...values: number[]): this {
    const count = Math.min(16, values.length);
    for (let i = 0; i < count; i++) {
      this.data[i] = values[i];
    }
    return this;
  }

  toArray(): number[] {
    return Array.from(this.data);
  }

  // this = this * b
  mul(b: Mat4): this {
    return this.multiplyMatrices(this, b);
  }

  // this = a * b
  multiplyMatrices(a: Mat4, b: Mat4): this {
    const ad = a.data;
    const bd = b.data;
    const out = new Float32Array(16);
    for (let c = 0; c < 4; c++) {
      const b0 = bd[c * 4];
      const b1 = bd[c * 4 + 1];
      const b2 = bd[c * 4 + 2];
      const b3 = bd[c * 4 + 3];
      for (let r = 0; r < 4; r++) {
        out[c * 4 + r] =
          ad[r] * b0 + ad[4 + r] * b1 + ad[8 + r] * b2 + ad[12 + r] * b3;
      }
    }
    this.data.set(out);
    return this;
  }

  translate(x: number, y: number, z: number): this {
    const d = this.data;
    d[12] = d[0] * x + d[4] * y + d[8] * z + d[12];
    d[13] = d[1] * x + d[5] * y + d[9] * z + d[13];
    d[14] = d[2] * x + d[6] * y + d[10] * z + d[14];
    d[15] = d[3] * x + d[7] * y + d[11] * z + d[15];
    return this;
  }

  rotate(angleRad: number, ax: number, ay: number, az: number): this {
    const len = Math.hypot(ax, ay, az);
    if (len < 1e-12) return this;
    const x = ax / len;
    const y = ay / len;
    const z = az / len;
    const c = Math.cos(angleRad);
    const s = Math.sin(angleRad);
    const t = 1 - c;
    const r = new Mat4();
    const d = r.data;
    d[0] = t * x * x + c;
    d[1] = t * x * y + s * z;
    d[2] = t * x * z - s * y;
    d[4] = t * x * y - s * z;
    d[5] = t * y * y + c;
    d[6] = t * y * z + s * x;
    d[8] = t * x * z + s * y;
    d[9] = t * y * z - s * x;
    d[10] = t * z * z + c;
    return this.multiplyMatrices(this, r);
  }

  rotateQuat(q: Quat): this {
    const x = q.x;
    const y = q.y;
    const z = q.z;
    const w = q.w;
    const r = new Mat4();
    const d = r.data;
    d[0] = 1 - 2 * (y * y + z * z);
    d[1] = 2 * (x * y + w * z);
    d[2] = 2 * (x * z - w * y);
    d[4] = 2 * (x * y - w * z);
    d[5] = 1 - 2 * (x * x + z * z);
    d[6] = 2 * (y * z + w * x);
    d[8] = 2 * (x * z + w * y);
    d[9] = 2 * (y * z - w * x);
    d[10] = 1 - 2 * (x * x + y * y);
    return this.multiplyMatrices(this, r);
  }

  scale(sx: number, sy?: number, sz?: number): this {
    const y = sy === undefined ? sx : sy;
    const z = sz === undefined ? sx : sz;
    const d = this.data;
    for (let i = 0; i < 4; i++) {
      d[i] *= sx;
      d[4 + i] *= y;
      d[8 + i] *= z;
    }
    return this;
  }

  compose(pos: Vec3, rot: Quat, scl: Vec3): this {
    const x = rot.x;
    const y = rot.y;
    const z = rot.z;
    const w = rot.w;
    const sx = scl.x;
    const sy = scl.y;
    const sz = scl.z;
    const d = this.data;
    d[0] = (1 - 2 * (y * y + z * z)) * sx;
    d[1] = 2 * (x * y + w * z) * sx;
    d[2] = 2 * (x * z - w * y) * sx;
    d[3] = 0;
    d[4] = 2 * (x * y - w * z) * sy;
    d[5] = (1 - 2 * (x * x + z * z)) * sy;
    d[6] = 2 * (y * z + w * x) * sy;
    d[7] = 0;
    d[8] = 2 * (x * z + w * y) * sz;
    d[9] = 2 * (y * z - w * x) * sz;
    d[10] = (1 - 2 * (x * x + y * y)) * sz;
    d[11] = 0;
    d[12] = pos.x;
    d[13] = pos.y;
    d[14] = pos.z;
    d[15] = 1;
    return this;
  }

  perspective(fovYRad: number, aspect: number, near: number, far: number): this {
    const f = 1 / Math.tan(fovYRad * 0.5);
    const nf = 1 / (near - far);
    const d = this.data;
    d[0] = f / aspect;
    d[1] = 0;
    d[2] = 0;
    d[3] = 0;
    d[4] = 0;
    d[5] = f;
    d[6] = 0;
    d[7] = 0;
    d[8] = 0;
    d[9] = 0;
    d[10] = (far + near) * nf;
    d[11] = -1;
    d[12] = 0;
    d[13] = 0;
    d[14] = 2 * far * near * nf;
    d[15] = 0;
    return this;
  }

  orthographic(
    left: number,
    right: number,
    bottom: number,
    top: number,
    near: number,
    far: number
  ): this {
    const lr = 1 / (left - right);
    const bt = 1 / (bottom - top);
    const nf = 1 / (near - far);
    const d = this.data;
    d[0] = -2 * lr;
    d[1] = 0;
    d[2] = 0;
    d[3] = 0;
    d[4] = 0;
    d[5] = -2 * bt;
    d[6] = 0;
    d[7] = 0;
    d[8] = 0;
    d[9] = 0;
    d[10] = 2 * nf;
    d[11] = 0;
    d[12] = (left + right) * lr;
    d[13] = (top + bottom) * bt;
    d[14] = (far + near) * nf;
    d[15] = 1;
    return this;
  }

  lookAt(eye: Vec3, target: Vec3, up: Vec3 = new Vec3(0, 1, 0)): this {
    let zx = eye.x - target.x;
    let zy = eye.y - target.y;
    let zz = eye.z - target.z;
    const zlen = Math.hypot(zx, zy, zz);
    if (zlen > 1e-12) {
      zx /= zlen;
      zy /= zlen;
      zz /= zlen;
    } else {
      zx = 0;
      zy = 0;
      zz = 1;
    }

    let ux = up.x;
    let uy = up.y;
    let uz = up.z;
    let xx = uy * zz - uz * zy;
    let xy = uz * zx - ux * zz;
    let xz = ux * zy - uy * zx;
    let xlen = Math.hypot(xx, xy, xz);
    if (xlen < 1e-8) {
      if (Math.abs(zy) < 0.9) {
        ux = 0;
        uy = 1;
        uz = 0;
      } else {
        ux = 0;
        uy = 0;
        uz = 1;
      }
      xx = uy * zz - uz * zy;
      xy = uz * zx - ux * zz;
      xz = ux * zy - uy * zx;
      xlen = Math.hypot(xx, xy, xz);
      if (xlen < 1e-8) {
        xx = 1;
        xy = 0;
        xz = 0;
        xlen = 1;
      }
    }
    xx /= xlen;
    xy /= xlen;
    xz /= xlen;

    // y = z x x
    const yx = zy * xz - zz * xy;
    const yy = zz * xx - zx * xz;
    const yz = zx * xy - zy * xx;

    const d = this.data;
    d[0] = xx;
    d[1] = yx;
    d[2] = zx;
    d[3] = 0;
    d[4] = xy;
    d[5] = yy;
    d[6] = zy;
    d[7] = 0;
    d[8] = xz;
    d[9] = yz;
    d[10] = zz;
    d[11] = 0;
    d[12] = -(xx * eye.x + xy * eye.y + xz * eye.z);
    d[13] = -(yx * eye.x + yy * eye.y + yz * eye.z);
    d[14] = -(zx * eye.x + zy * eye.y + zz * eye.z);
    d[15] = 1;
    return this;
  }

  invert(): this {
    const a = this.data;
    const a00 = a[0];
    const a01 = a[1];
    const a02 = a[2];
    const a03 = a[3];
    const a10 = a[4];
    const a11 = a[5];
    const a12 = a[6];
    const a13 = a[7];
    const a20 = a[8];
    const a21 = a[9];
    const a22 = a[10];
    const a23 = a[11];
    const a30 = a[12];
    const a31 = a[13];
    const a32 = a[14];
    const a33 = a[15];

    const b00 = a00 * a11 - a01 * a10;
    const b01 = a00 * a12 - a02 * a10;
    const b02 = a00 * a13 - a03 * a10;
    const b03 = a01 * a12 - a02 * a11;
    const b04 = a01 * a13 - a03 * a11;
    const b05 = a02 * a13 - a03 * a12;
    const b06 = a20 * a31 - a21 * a30;
    const b07 = a20 * a32 - a22 * a30;
    const b08 = a20 * a33 - a23 * a30;
    const b09 = a21 * a32 - a22 * a31;
    const b10 = a21 * a33 - a23 * a31;
    const b11 = a22 * a33 - a23 * a32;

    let det =
      b00 * b11 - b01 * b10 + b02 * b09 + b03 * b08 - b04 * b07 + b05 * b06;
    if (!det || !Number.isFinite(det)) {
      return this.identity();
    }
    det = 1 / det;

    a[0] = (a11 * b11 - a12 * b10 + a13 * b09) * det;
    a[1] = (a02 * b10 - a01 * b11 - a03 * b09) * det;
    a[2] = (a31 * b05 - a32 * b04 + a33 * b03) * det;
    a[3] = (a22 * b04 - a21 * b05 - a23 * b03) * det;
    a[4] = (a12 * b08 - a10 * b11 - a13 * b07) * det;
    a[5] = (a00 * b11 - a02 * b08 + a03 * b07) * det;
    a[6] = (a32 * b02 - a30 * b05 - a33 * b01) * det;
    a[7] = (a20 * b05 - a22 * b02 + a23 * b01) * det;
    a[8] = (a10 * b10 - a11 * b08 + a13 * b06) * det;
    a[9] = (a01 * b08 - a00 * b10 - a03 * b06) * det;
    a[10] = (a30 * b04 - a31 * b02 + a33 * b00) * det;
    a[11] = (a21 * b02 - a20 * b04 - a23 * b00) * det;
    a[12] = (a11 * b07 - a10 * b09 - a12 * b06) * det;
    a[13] = (a00 * b09 - a01 * b07 + a02 * b06) * det;
    a[14] = (a31 * b01 - a30 * b03 - a32 * b00) * det;
    a[15] = (a20 * b03 - a21 * b01 + a22 * b00) * det;
    return this;
  }

  transpose(): this {
    const d = this.data;
    let tmp = d[1];
    d[1] = d[4];
    d[4] = tmp;
    tmp = d[2];
    d[2] = d[8];
    d[8] = tmp;
    tmp = d[3];
    d[3] = d[12];
    d[12] = tmp;
    tmp = d[6];
    d[6] = d[9];
    d[9] = tmp;
    tmp = d[7];
    d[7] = d[13];
    d[13] = tmp;
    tmp = d[11];
    d[11] = d[14];
    d[14] = tmp;
    return this;
  }

  // Inverse-transpose of the upper 3x3, returned column-major in a Float32Array(9).
  extractNormalMatrix3(): Float32Array {
    const d = this.data;
    const m00 = d[0];
    const m10 = d[1];
    const m20 = d[2];
    const m01 = d[4];
    const m11 = d[5];
    const m21 = d[6];
    const m02 = d[8];
    const m12 = d[9];
    const m22 = d[10];

    const c00 = m11 * m22 - m12 * m21;
    const c01 = m12 * m20 - m10 * m22;
    const c02 = m10 * m21 - m11 * m20;
    const c10 = m02 * m21 - m01 * m22;
    const c11 = m00 * m22 - m02 * m20;
    const c12 = m01 * m20 - m00 * m21;
    const c20 = m01 * m12 - m02 * m11;
    const c21 = m02 * m10 - m00 * m12;
    const c22 = m00 * m11 - m01 * m10;

    const det = m00 * c00 + m01 * c01 + m02 * c02;
    const out = new Float32Array(9);
    if (Math.abs(det) < 1e-20 || !Number.isFinite(det)) {
      out[0] = 1;
      out[4] = 1;
      out[8] = 1;
      return out;
    }
    const inv = 1 / det;
    out[0] = c00 * inv;
    out[1] = c10 * inv;
    out[2] = c20 * inv;
    out[3] = c01 * inv;
    out[4] = c11 * inv;
    out[5] = c21 * inv;
    out[6] = c02 * inv;
    out[7] = c12 * inv;
    out[8] = c22 * inv;
    return out;
  }
}

export function vec2(x = 0, y = 0): Vec2 {
  return new Vec2(x, y);
}

export function vec3(x: number | Vec3 | number[] = 0, y = 0, z = 0): Vec3 {
  if (Array.isArray(x)) {
    return new Vec3(x[0] ?? 0, x[1] ?? 0, x[2] ?? 0);
  }
  if (typeof x === "object") {
    return new Vec3(x.x, x.y, x.z);
  }
  return new Vec3(x, y, z);
}

export function vec4(x = 0, y = 0, z = 0, w = 0): Vec4 {
  return new Vec4(x, y, z, w);
}

export function quat(x = 0, y = 0, z = 0, w = 1): Quat {
  return new Quat(x, y, z, w);
}

export function mat4(): Mat4 {
  return new Mat4();
}

export interface Ray {
  origin: Vec3;
  direction: Vec3;
}

export interface AABB {
  min: Vec3;
  max: Vec3;
}

export function rayIntersectSphere(
  ray: Ray,
  center: Vec3,
  radius: number
): number | null {
  const ox = ray.origin.x - center.x;
  const oy = ray.origin.y - center.y;
  const oz = ray.origin.z - center.z;
  const dx = ray.direction.x;
  const dy = ray.direction.y;
  const dz = ray.direction.z;
  const a = dx * dx + dy * dy + dz * dz;
  if (a < 1e-20) return null;
  const b = 2 * (ox * dx + oy * dy + oz * dz);
  const c = ox * ox + oy * oy + oz * oz - radius * radius;
  const disc = b * b - 4 * a * c;
  if (disc < 0) return null;
  const sqrtDisc = Math.sqrt(disc);
  const inv2a = 1 / (2 * a);
  const t1 = (-b - sqrtDisc) * inv2a;
  const t2 = (-b + sqrtDisc) * inv2a;
  if (t1 >= 0) return t1;
  if (t2 >= 0) return t2;
  return null;
}

export function rayIntersectBox(ray: Ray, box: AABB): number | null {
  const ox = ray.origin.x;
  const oy = ray.origin.y;
  const oz = ray.origin.z;
  const dx = ray.direction.x;
  const dy = ray.direction.y;
  const dz = ray.direction.z;

  let tmin = -Infinity;
  let tmax = Infinity;
  let hasDirection = false;

  // X slab
  if (Math.abs(dx) < 1e-12) {
    if (ox < box.min.x || ox > box.max.x) return null;
  } else {
    hasDirection = true;
    let t1 = (box.min.x - ox) / dx;
    let t2 = (box.max.x - ox) / dx;
    if (t1 > t2) {
      const tmp = t1;
      t1 = t2;
      t2 = tmp;
    }
    if (t1 > tmin) tmin = t1;
    if (t2 < tmax) tmax = t2;
    if (tmin > tmax) return null;
  }

  // Y slab
  if (Math.abs(dy) < 1e-12) {
    if (oy < box.min.y || oy > box.max.y) return null;
  } else {
    hasDirection = true;
    let t1 = (box.min.y - oy) / dy;
    let t2 = (box.max.y - oy) / dy;
    if (t1 > t2) {
      const tmp = t1;
      t1 = t2;
      t2 = tmp;
    }
    if (t1 > tmin) tmin = t1;
    if (t2 < tmax) tmax = t2;
    if (tmin > tmax) return null;
  }

  // Z slab
  if (Math.abs(dz) < 1e-12) {
    if (oz < box.min.z || oz > box.max.z) return null;
  } else {
    hasDirection = true;
    let t1 = (box.min.z - oz) / dz;
    let t2 = (box.max.z - oz) / dz;
    if (t1 > t2) {
      const tmp = t1;
      t1 = t2;
      t2 = tmp;
    }
    if (t1 > tmin) tmin = t1;
    if (t2 < tmax) tmax = t2;
    if (tmin > tmax) return null;
  }

  if (!hasDirection) return null;
  if (tmax < 0) return null;
  if (tmin >= 0) return tmin;
  return tmax >= 0 ? tmax : null;
}

export function rayIntersectPlane(
  ray: Ray,
  planePoint: Vec3,
  planeNormal: Vec3
): number | null {
  const nx = planeNormal.x;
  const ny = planeNormal.y;
  const nz = planeNormal.z;
  const denom = ray.direction.x * nx + ray.direction.y * ny + ray.direction.z * nz;
  if (Math.abs(denom) < 1e-12) return null;
  const t =
    ((planePoint.x - ray.origin.x) * nx +
      (planePoint.y - ray.origin.y) * ny +
      (planePoint.z - ray.origin.z) * nz) /
    denom;
  return t >= 0 ? t : null;
}
