/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { DEG2RAD, Mat4, Quat, Vec3 } from "./math.ts";
import type { Ray } from "./math.ts";

export interface CameraOptions {
  fov?: number;
  near?: number;
  far?: number;
  aspect?: number;
  orthographic?: boolean;
  orthoSize?: number;
  position?: [number, number, number];
  target?: [number, number, number];
  up?: [number, number, number];
}

function unprojectPoint(
  invViewProj: Mat4,
  ndcX: number,
  ndcY: number,
  ndcZ: number
): Vec3 {
  const m = invViewProj.data;
  const x = m[0] * ndcX + m[4] * ndcY + m[8] * ndcZ + m[12];
  const y = m[1] * ndcX + m[5] * ndcY + m[9] * ndcZ + m[13];
  const z = m[2] * ndcX + m[6] * ndcY + m[10] * ndcZ + m[14];
  const w = m[3] * ndcX + m[7] * ndcY + m[11] * ndcZ + m[15];
  if (w !== 0 && w !== 1) {
    return new Vec3(x / w, y / w, z / w);
  }
  return new Vec3(x, y, z);
}

export class Camera {
  position: Vec3;
  orientation: Quat;
  fov: number;
  near: number;
  far: number;
  aspect: number;
  orthographic: boolean;
  orthoSize: number;

  private _view: Mat4;
  private _projection: Mat4;
  private _viewProjection: Mat4;

  private _viewVersion: number;
  private _projVersion: number;
  private _vpViewVersion: number;
  private _vpProjVersion: number;

  // Snapshots let direct field mutations (camera.position.set(...), camera.fov = ...)
  // invalidate the cached matrices as reliably as setter methods do.
  private readonly _viewSnap: number[];
  private readonly _projSnap: number[];

  constructor(opts: CameraOptions = {}) {
    this.fov = opts.fov ?? 67;
    this.near = opts.near ?? 0.05;
    this.far = opts.far ?? 1000;
    this.aspect = opts.aspect ?? 16 / 9;
    this.orthographic = opts.orthographic ?? false;
    this.orthoSize = opts.orthoSize ?? 5;

    const pos = opts.position ?? [0, 0, 0];
    this.position = new Vec3(pos[0], pos[1], pos[2]);
    this.orientation = new Quat();

    this._view = new Mat4();
    this._projection = new Mat4();
    this._viewProjection = new Mat4();
    this._viewVersion = 0;
    this._projVersion = 0;
    this._vpViewVersion = -1;
    this._vpProjVersion = -1;
    this._viewSnap = [NaN, NaN, NaN, NaN, NaN, NaN, NaN];
    this._projSnap = [NaN, NaN, NaN, NaN, NaN, NaN];

    if (opts.target) {
      const up = opts.up ?? [0, 1, 0];
      this.lookAt(opts.target[0], opts.target[1], opts.target[2], up[0], up[1], up[2]);
    }
  }

  setPosition(x: number, y: number, z: number): this {
    this.position.set(x, y, z);
    return this;
  }

  getPosition(): [number, number, number] {
    return [this.position.x, this.position.y, this.position.z];
  }

  getPositionVec(): Vec3 {
    return this.position.clone();
  }

  setOrientation(qx: number, qy: number, qz: number, qw: number): this;
  setOrientation(q: Quat): this;
  setOrientation(qx: number | Quat, qy?: number, qz?: number, qw?: number): this {
    if (typeof qx === "object") {
      this.orientation.set(qx.x, qx.y, qx.z, qx.w);
    } else {
      this.orientation.set(qx, qy ?? 0, qz ?? 0, qw ?? 1);
    }
    return this;
  }

  getOrientation(): [number, number, number, number] {
    return [
      this.orientation.x,
      this.orientation.y,
      this.orientation.z,
      this.orientation.w,
    ];
  }

  setEuler(yaw: number, pitch: number, roll = 0): this {
    this.orientation.fromEuler(yaw, pitch, roll);
    return this;
  }

  getEuler(): [number, number, number] {
    return this.orientation.toEuler();
  }

  lookAt(
    tx: number,
    ty: number,
    tz: number,
    upX = 0,
    upY = 1,
    upZ = 0
  ): this {
    const target = new Vec3(tx, ty, tz);
    const up = new Vec3(upX, upY, upZ);
    const view = new Mat4().lookAt(this.position, target, up);
    // The view matrix holds the inverse camera rotation; conjugate gives
    // the camera orientation (camera local -> world).
    this.orientation.fromMat4(view).conjugate();
    return this;
  }

  move(dx: number, dy: number, dz: number): this {
    this.position.x += dx;
    this.position.y += dy;
    this.position.z += dz;
    return this;
  }

  moveLocal(right: number, up: number, forward: number): this {
    const r = this.getRight().scale(right);
    const u = this.getUp().scale(up);
    const f = this.getForward().scale(forward);
    this.position.x += r.x + u.x + f.x;
    this.position.y += r.y + u.y + f.y;
    this.position.z += r.z + u.z + f.z;
    return this;
  }

  getForward(): Vec3 {
    return new Vec3(0, 0, -1).transformQuat(this.orientation);
  }

  getRight(): Vec3 {
    return new Vec3(1, 0, 0).transformQuat(this.orientation);
  }

  getUp(): Vec3 {
    return new Vec3(0, 1, 0).transformQuat(this.orientation);
  }

  setFov(fovDegrees: number): this {
    this.fov = fovDegrees;
    return this;
  }

  getFov(): number {
    return this.fov;
  }

  setClip(near: number, far: number): this {
    this.near = near;
    this.far = far;
    return this;
  }

  getClip(): [number, number] {
    return [this.near, this.far];
  }

  setAspect(aspect: number): this {
    this.aspect = aspect;
    return this;
  }

  getAspect(): number {
    return this.aspect;
  }

  setOrthographic(enabled: boolean, orthoSize?: number): this {
    this.orthographic = enabled;
    if (orthoSize !== undefined) {
      this.orthoSize = orthoSize;
    }
    return this;
  }

  isOrthographic(): boolean {
    return this.orthographic;
  }

  private ensureView(): void {
    const p = this.position;
    const q = this.orientation;
    const s = this._viewSnap;
    if (
      p.x === s[0] &&
      p.y === s[1] &&
      p.z === s[2] &&
      q.x === s[3] &&
      q.y === s[4] &&
      q.z === s[5] &&
      q.w === s[6]
    ) {
      return;
    }

    let qx = q.x;
    let qy = q.y;
    let qz = q.z;
    let qw = q.w;
    const qlen = Math.hypot(qx, qy, qz, qw);
    if (qlen > 0) {
      qx /= qlen;
      qy /= qlen;
      qz /= qlen;
      qw /= qlen;
    } else {
      qx = 0;
      qy = 0;
      qz = 0;
      qw = 1;
    }

    const r00 = 1 - 2 * (qy * qy + qz * qz);
    const r01 = 2 * (qx * qy - qw * qz);
    const r02 = 2 * (qx * qz + qw * qy);
    const r10 = 2 * (qx * qy + qw * qz);
    const r11 = 1 - 2 * (qx * qx + qz * qz);
    const r12 = 2 * (qy * qz - qw * qx);
    const r20 = 2 * (qx * qz - qw * qy);
    const r21 = 2 * (qy * qz + qw * qx);
    const r22 = 1 - 2 * (qx * qx + qy * qy);

    const d = this._view.data;
    // View rotation = R^T.
    d[0] = r00;
    d[1] = r01;
    d[2] = r02;
    d[3] = 0;
    d[4] = r10;
    d[5] = r11;
    d[6] = r12;
    d[7] = 0;
    d[8] = r20;
    d[9] = r21;
    d[10] = r22;
    d[11] = 0;
    d[12] = -(r00 * p.x + r10 * p.y + r20 * p.z);
    d[13] = -(r01 * p.x + r11 * p.y + r21 * p.z);
    d[14] = -(r02 * p.x + r12 * p.y + r22 * p.z);
    d[15] = 1;

    s[0] = p.x;
    s[1] = p.y;
    s[2] = p.z;
    s[3] = q.x;
    s[4] = q.y;
    s[5] = q.z;
    s[6] = q.w;
    this._viewVersion++;
  }

  private ensureProjection(): void {
    const s = this._projSnap;
    if (
      this.fov === s[0] &&
      this.near === s[1] &&
      this.far === s[2] &&
      this.aspect === s[3] &&
      (this.orthographic ? 1 : 0) === s[4] &&
      this.orthoSize === s[5]
    ) {
      return;
    }
    const aspect = this.aspect > 0 ? this.aspect : 1;
    if (this.orthographic) {
      const halfH = this.orthoSize;
      const halfW = halfH * aspect;
      this._projection.orthographic(-halfW, halfW, -halfH, halfH, this.near, this.far);
    } else {
      this._projection.perspective(this.fov * DEG2RAD, aspect, this.near, this.far);
    }
    s[0] = this.fov;
    s[1] = this.near;
    s[2] = this.far;
    s[3] = this.aspect;
    s[4] = this.orthographic ? 1 : 0;
    s[5] = this.orthoSize;
    this._projVersion++;
  }

  getViewMatrix(): Mat4 {
    this.ensureView();
    return this._view;
  }

  getProjectionMatrix(aspectOverride?: number): Mat4 {
    if (aspectOverride !== undefined) {
      this.aspect = aspectOverride;
    }
    this.ensureProjection();
    return this._projection;
  }

  getViewProjectionMatrix(aspectOverride?: number): Mat4 {
    if (aspectOverride !== undefined) {
      this.aspect = aspectOverride;
    }
    this.ensureView();
    this.ensureProjection();
    if (
      this._vpViewVersion !== this._viewVersion ||
      this._vpProjVersion !== this._projVersion
    ) {
      this._viewProjection.multiplyMatrices(this._projection, this._view);
      this._vpViewVersion = this._viewVersion;
      this._vpProjVersion = this._projVersion;
    }
    return this._viewProjection;
  }

  screenToWorldRay(
    screenX: number,
    screenY: number,
    viewportW: number,
    viewportH: number
  ): Ray {
    const nx = viewportW > 0 ? (screenX / viewportW) * 2 - 1 : 0;
    const ny = viewportH > 0 ? 1 - (screenY / viewportH) * 2 : 0;
    const invViewProj = this.getViewProjectionMatrix().clone().invert();
    const nearPoint = unprojectPoint(invViewProj, nx, ny, -1);
    const farPoint = unprojectPoint(invViewProj, nx, ny, 1);
    const direction = new Vec3(
      farPoint.x - nearPoint.x,
      farPoint.y - nearPoint.y,
      farPoint.z - nearPoint.z
    );
    if (direction.lengthSq() < 1e-20) {
      direction.copy(this.getForward());
    } else {
      direction.normalize();
    }
    return { origin: nearPoint, direction };
  }

  worldToScreen(
    wx: number,
    wy: number,
    wz: number,
    viewportW: number,
    viewportH: number
  ): [number, number, number] {
    const m = this.getViewProjectionMatrix().data;
    const cx = m[0] * wx + m[4] * wy + m[8] * wz + m[12];
    const cy = m[1] * wx + m[5] * wy + m[9] * wz + m[13];
    const cz = m[2] * wx + m[6] * wy + m[10] * wz + m[14];
    const cw = m[3] * wx + m[7] * wy + m[11] * wz + m[15];
    const invW = cw !== 0 ? 1 / cw : 1;
    const ndcX = cx * invW;
    const ndcY = cy * invW;
    const ndcZ = cz * invW;
    return [
      (ndcX * 0.5 + 0.5) * viewportW,
      (0.5 - ndcY * 0.5) * viewportH,
      ndcZ,
    ];
  }

  syncAudioListener(love: any): void {
    const audio = love?.audio;
    if (!audio) return;
    const p = this.position;
    if (typeof audio.setPosition === "function") {
      audio.setPosition(p.x, p.y, p.z);
    }
    if (typeof audio.setOrientation === "function") {
      const f = this.getForward();
      const u = this.getUp();
      audio.setOrientation(f.x, f.y, f.z, u.x, u.y, u.z);
    }
  }
}

export interface OrbitControllerOptions {
  target?: [number, number, number];
  distance?: number;
  azimuth?: number;
  elevation?: number;
  minDistance?: number;
  maxDistance?: number;
  sensitivity?: number;
  zoomSpeed?: number;
}

export class OrbitController {
  camera: Camera;
  target: Vec3;
  distance: number;
  azimuth: number;
  elevation: number;
  minDistance: number;
  maxDistance: number;
  sensitivity: number;
  zoomSpeed: number;

  constructor(camera: Camera, opts: OrbitControllerOptions = {}) {
    this.camera = camera;
    const t = opts.target ?? [0, 0, 0];
    this.target = new Vec3(t[0], t[1], t[2]);
    this.distance = opts.distance ?? 5;
    this.azimuth = opts.azimuth ?? 0;
    this.elevation = opts.elevation ?? 0;
    this.minDistance = opts.minDistance ?? 0.1;
    this.maxDistance = opts.maxDistance ?? 1000;
    this.sensitivity = opts.sensitivity ?? 0.005;
    this.zoomSpeed = opts.zoomSpeed ?? 0.1;
    this.distance = this.clampDistance(this.distance);
    this.elevation = this.clampElevation(this.elevation);
    this.update();
  }

  private clampDistance(d: number): number {
    if (d < this.minDistance) return this.minDistance;
    if (d > this.maxDistance) return this.maxDistance;
    return d;
  }

  private clampElevation(e: number): number {
    const limit = Math.PI / 2 - 0.01;
    if (e > limit) return limit;
    if (e < -limit) return -limit;
    return e;
  }

  setTarget(x: number, y: number, z: number): this {
    this.target.set(x, y, z);
    return this;
  }

  getTarget(): [number, number, number] {
    return [this.target.x, this.target.y, this.target.z];
  }

  setDistance(d: number): this {
    this.distance = this.clampDistance(d);
    return this;
  }

  onMouseMoved(dx: number, dy: number, isDragging?: boolean): this {
    if (isDragging === false) return this;
    this.azimuth -= dx * this.sensitivity;
    this.elevation = this.clampElevation(this.elevation + dy * this.sensitivity);
    return this;
  }

  onWheelMoved(wheelY: number): this {
    this.distance = this.clampDistance(
      this.distance * Math.exp(-wheelY * this.zoomSpeed)
    );
    return this;
  }

  update(_dt?: number): this {
    const cosE = Math.cos(this.elevation);
    const x = this.target.x + this.distance * cosE * Math.sin(this.azimuth);
    const y = this.target.y + this.distance * Math.sin(this.elevation);
    const z = this.target.z + this.distance * cosE * Math.cos(this.azimuth);
    this.camera
      .setPosition(x, y, z)
      .lookAt(this.target.x, this.target.y, this.target.z);
    return this;
  }
}

export interface FPSControllerOptions {
  speed?: number;
  sprintMultiplier?: number;
  sensitivity?: number;
  maxPitch?: number;
}

export class FPSController {
  camera: Camera;
  speed: number;
  sprintMultiplier: number;
  sensitivity: number;
  maxPitch: number;
  yaw: number;
  pitch: number;

  constructor(camera: Camera, opts: FPSControllerOptions = {}) {
    this.camera = camera;
    this.speed = opts.speed ?? 5;
    this.sprintMultiplier = opts.sprintMultiplier ?? 2;
    this.sensitivity = opts.sensitivity ?? 0.0025;
    this.maxPitch = opts.maxPitch ?? Math.PI / 2 - 0.01;
    const euler = camera.getEuler();
    this.yaw = euler[0];
    this.pitch = euler[1];
  }

  onMouseMoved(dx: number, dy: number): this {
    this.yaw -= dx * this.sensitivity;
    this.pitch -= dy * this.sensitivity;
    if (this.pitch > this.maxPitch) this.pitch = this.maxPitch;
    if (this.pitch < -this.maxPitch) this.pitch = -this.maxPitch;
    this.camera.setEuler(this.yaw, this.pitch, 0);
    return this;
  }

  update(dt: number, love: any): this {
    const keyboard = love?.keyboard;
    if (
      !keyboard ||
      typeof keyboard.isDown !== "function" ||
      !Number.isFinite(dt) ||
      dt <= 0
    ) {
      return this;
    }
    const down = (key: string): boolean => keyboard.isDown(key) === true;

    let forward = 0;
    let right = 0;
    let up = 0;
    if (down("w") || down("up")) forward += 1;
    if (down("s") || down("down")) forward -= 1;
    if (down("d") || down("right")) right += 1;
    if (down("a") || down("left")) right -= 1;
    if (down("space")) up += 1;
    if (down("lctrl") || down("rctrl")) up -= 1;

    if (forward === 0 && right === 0 && up === 0) return this;

    const len = Math.hypot(right, up, forward);
    if (len > 1) {
      right /= len;
      up /= len;
      forward /= len;
    }
    const sprint = down("lshift") ? this.sprintMultiplier : 1;
    const dist = this.speed * sprint * dt;
    this.camera.moveLocal(right * dist, up * dist, forward * dist);
    return this;
  }
}
