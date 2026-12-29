/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

// 3D rigid-body physics for love.d3, backed by the native `_d3physics` module
// (Jolt Physics). The native module is opened lazily on the first `newWorld()`
// call so merely creating `love.d3` never touches physics.

import { Mat4, Quat, Vec3, mat4 } from "./math.ts";

export type MotionType = "dynamic" | "kinematic" | "static";

export type ColliderShapeType =
  | "box"
  | "sphere"
  | "capsule"
  | "cylinder"
  | "convex"
  | "mesh";

export type JointType = "weld" | "ball" | "hinge" | "slider" | "distance" | "cone";

export type Vec3Input = Vec3 | [number, number, number] | { x: number; y: number; z: number };
export type QuatInput =
  | Quat
  | [number, number, number, number]
  | { x: number; y: number; z: number; w: number };
export type TagFilter = string | string[];

export interface World3DOptions {
  gravity?: [number, number, number] | Vec3;
  allowSleep?: boolean;
  tags?: string[];
  maxBodies?: number;
}

export interface ColliderOptions {
  motionType?: MotionType;
  isStatic?: boolean;
  isKinematic?: boolean;
  isSensor?: boolean;
  friction?: number;
  restitution?: number;
  mass?: number;
  linearDamping?: number;
  angularDamping?: number;
  gravityFactor?: number;
  gravityScale?: number;
  allowSleeping?: boolean;
  allowSleep?: boolean;
  tag?: string;
  userData?: any;
}

export interface RaycastHit {
  collider: Collider;
  point: Vec3;
  normal: Vec3;
  distance: number;
  fraction: number;
}

export interface ContactInfo {
  normal: Vec3;
  position: Vec3;
  depth: number;
}

export interface ContactCallback {
  (colliderA: Collider, colliderB: Collider, contact: ContactInfo): void;
}

export interface WorldCallbacks {
  enter?: ContactCallback | null;
  stay?: ContactCallback | null;
  exit?: ContactCallback | null;
}

export interface JointOptions {
  anchorA?: Vec3Input;
  anchorB?: Vec3Input;
  axis?: Vec3Input;
  minLimit?: number;
  maxLimit?: number;
  minDistance?: number;
  maxDistance?: number;
  halfConeAngle?: number;
}

const MAX_TAGS = 16;
const DEFAULT_RAYCAST_DISTANCE = 1000;
const UNIT_SCALE = new Vec3(1, 1, 1);
const IDENTITY_QUAT: [number, number, number, number] = [0, 0, 0, 1];

const nativePhysicsCache = new WeakMap<object, any>();

function getNativePhysics(love: any): any {
  if (love && (typeof love === "object" || typeof love === "function")) {
    const cached = nativePhysicsCache.get(love);
    if (cached) return cached;
  }

  let mod: any = null;
  let firstError: any = null;

  const tryOpen = (fn: any): void => {
    if (typeof fn !== "function") return;
    try {
      const candidate = fn.call(love, "_d3physics");
      if (candidate && typeof candidate.createWorld === "function") {
        mod = candidate;
      }
    } catch (err) {
      if (!firstError) firstError = err;
    }
  };

  tryOpen(love?._openModule);
  if (!mod) tryOpen(love?.openModule);

  if (!mod) {
    const detail = firstError instanceof Error ? `: ${firstError.message}` : "";
    throw new Error(
      "love.d3.physics requires the native _d3physics module " +
        "(love._openModule('_d3physics').createWorld)" +
        detail
    );
  }

  if (love && (typeof love === "object" || typeof love === "function")) {
    nativePhysicsCache.set(love, mod);
  }
  return mod;
}

function toVec3Tuple(input: any, y = 0, z = 0): [number, number, number] {
  if (Array.isArray(input) || ArrayBuffer.isView(input)) {
    const a = input as any;
    return [a[0] ?? 0, a[1] ?? 0, a[2] ?? 0];
  }
  if (input && typeof input === "object") {
    return [input.x ?? 0, input.y ?? 0, input.z ?? 0];
  }
  if (typeof input === "number") {
    return [input, y, z];
  }
  return [0, y, z];
}

function toQuatTuple(
  input: any,
  y = 0,
  z = 0,
  w = 1
): [number, number, number, number] {
  if (Array.isArray(input) || ArrayBuffer.isView(input)) {
    const a = input as any;
    return [a[0] ?? 0, a[1] ?? 0, a[2] ?? 0, a[3] ?? 1];
  }
  if (input && typeof input === "object") {
    return [input.x ?? 0, input.y ?? 0, input.z ?? 0, input.w ?? 1];
  }
  if (typeof input === "number") {
    return [input, y, z, w];
  }
  return [0, y, z, w];
}

function normalizeAxis(axis: [number, number, number]): [number, number, number] {
  const len = Math.hypot(axis[0], axis[1], axis[2]);
  if (len > 1e-12) {
    const inv = 1 / len;
    return [axis[0] * inv, axis[1] * inv, axis[2] * inv];
  }
  return axis;
}

function isGeometryLike(input: any): boolean {
  return (
    !!input &&
    typeof input === "object" &&
    !Array.isArray(input) &&
    !ArrayBuffer.isView(input) &&
    input.vertices !== undefined
  );
}

// GeometryData stores 8 floats per vertex (position3, uv2, normal3).
function extractPositions8(vertices: any): Float32Array {
  const src =
    vertices instanceof Float32Array
      ? vertices
      : ArrayBuffer.isView(vertices) || Array.isArray(vertices)
        ? Float32Array.from(vertices as any)
        : new Float32Array(0);
  const count = Math.floor(src.length / 8);
  const out = new Float32Array(count * 3);
  for (let i = 0; i < count; i++) {
    const s = i * 8;
    const d = i * 3;
    out[d] = src[s];
    out[d + 1] = src[s + 1];
    out[d + 2] = src[s + 2];
  }
  return out;
}

function toFloat32Array(input: any, label: string): Float32Array {
  if (input instanceof Float32Array) return input;
  if (ArrayBuffer.isView(input)) return Float32Array.from(input as any);
  if (Array.isArray(input)) return Float32Array.from(input as number[]);
  throw new Error(`${label}: expected a Float32Array or number array.`);
}

function toUint32Array(input: any, label: string): Uint32Array {
  if (input instanceof Uint32Array) return input;
  if (ArrayBuffer.isView(input)) return Uint32Array.from(input as any);
  if (Array.isArray(input)) return Uint32Array.from(input as number[]);
  throw new Error(`${label}: indices must be a Uint32Array or number array.`);
}

function applyJointOptions(spec: any, opts?: JointOptions): void {
  if (!opts) return;
  if (opts.anchorA !== undefined) {
    spec.anchorA = toVec3Tuple(opts.anchorA);
  }
  if (opts.anchorB !== undefined) {
    spec.anchorB = toVec3Tuple(opts.anchorB);
  }
  if (opts.axis !== undefined) {
    spec.axis = normalizeAxis(toVec3Tuple(opts.axis));
  }
  if (opts.minLimit !== undefined) spec.minLimit = opts.minLimit;
  if (opts.maxLimit !== undefined) spec.maxLimit = opts.maxLimit;
  if (opts.minDistance !== undefined) spec.minDistance = opts.minDistance;
  if (opts.maxDistance !== undefined) spec.maxDistance = opts.maxDistance;
  if (opts.halfConeAngle !== undefined) spec.halfConeAngle = opts.halfConeAngle;
}

/**
 * A 3D rigid body / collision shape belonging to a {@link World3D}.
 */
export class Collider {
  readonly id: number;
  readonly world: World3D;
  readonly shapeType: ColliderShapeType;

  private _destroyed = false;
  private _userData: any;

  constructor(
    world: World3D,
    id: number,
    shapeType: ColliderShapeType,
    userData?: any
  ) {
    this.world = world;
    this.id = id;
    this.shapeType = shapeType;
    this._userData = userData;
  }

  private _n(): any {
    if (this._destroyed) {
      throw new Error(`Collider ${this.id} has been destroyed.`);
    }
    return this.world._getNative();
  }

  _markDestroyed(): void {
    this._destroyed = true;
  }

  isDestroyed(): boolean {
    return this._destroyed || this.world.isDestroyed();
  }

  destroy(): void {
    if (this._destroyed) return;
    const worldAlive = !this.world.isDestroyed();
    this._destroyed = true;
    if (worldAlive) {
      this.world._removeCollider(this);
    }
  }

  // --- Pose & transforms ---

  getPosition(): Vec3 {
    const p = this._n().getBodyPosition(this.id);
    return new Vec3(p?.[0] ?? 0, p?.[1] ?? 0, p?.[2] ?? 0);
  }

  setPosition(x: number, y: number, z: number): this;
  setPosition(v: Vec3 | [number, number, number]): this;
  setPosition(
    x: number | Vec3 | [number, number, number],
    y = 0,
    z = 0
  ): this {
    const n = this._n();
    const [px, py, pz] = toVec3Tuple(x, y, z);
    n.setBodyPosition(this.id, px, py, pz, true);
    return this;
  }

  getOrientation(): Quat {
    const q = this._n().getBodyOrientation(this.id);
    return new Quat(q?.[0] ?? 0, q?.[1] ?? 0, q?.[2] ?? 0, q?.[3] ?? 1);
  }

  setOrientation(qx: number, qy: number, qz: number, qw: number): this;
  setOrientation(q: Quat | [number, number, number, number]): this;
  setOrientation(
    qx: number | Quat | [number, number, number, number],
    qy = 0,
    qz = 0,
    qw = 1
  ): this {
    const n = this._n();
    const [x, y, z, w] = toQuatTuple(qx, qy, qz, qw);
    n.setBodyOrientation(this.id, x, y, z, w, true);
    return this;
  }

  getPose(): { position: Vec3; orientation: Quat } {
    return {
      position: this.getPosition(),
      orientation: this.getOrientation(),
    };
  }

  setPose(pos: Vec3Input, quat: QuatInput): this;
  setPose(pose: { position: Vec3Input; orientation: QuatInput }): this;
  setPose(posOrPose: any, quat?: any): this {
    const n = this._n();
    let pos: Vec3Input;
    let ori: QuatInput;

    if (
      quat === undefined &&
      posOrPose &&
      typeof posOrPose === "object" &&
      !Array.isArray(posOrPose) &&
      !ArrayBuffer.isView(posOrPose) &&
      posOrPose.position !== undefined
    ) {
      pos = posOrPose.position;
      ori = posOrPose.orientation ?? IDENTITY_QUAT;
    } else {
      if (quat === undefined) {
        throw new Error("Collider.setPose: expected a position and orientation.");
      }
      pos = posOrPose;
      ori = quat;
    }

    const [px, py, pz] = toVec3Tuple(pos);
    const [qx, qy, qz, qw] = toQuatTuple(ori);
    n.setBodyPosition(this.id, px, py, pz, true);
    n.setBodyOrientation(this.id, qx, qy, qz, qw, true);
    return this;
  }

  getTransform(): Mat4 {
    const pose = this.getPose();
    return mat4().compose(pose.position, pose.orientation, UNIT_SCALE);
  }

  // --- Velocities & forces ---

  getLinearVelocity(): Vec3 {
    const v = this._n().getBodyLinearVelocity(this.id);
    return new Vec3(v?.[0] ?? 0, v?.[1] ?? 0, v?.[2] ?? 0);
  }

  setLinearVelocity(vx: number, vy: number, vz: number): this;
  setLinearVelocity(v: Vec3 | [number, number, number]): this;
  setLinearVelocity(
    vx: number | Vec3 | [number, number, number],
    vy = 0,
    vz = 0
  ): this {
    const n = this._n();
    const [x, y, z] = toVec3Tuple(vx, vy, vz);
    n.setBodyLinearVelocity(this.id, x, y, z);
    return this;
  }

  getAngularVelocity(): Vec3 {
    const w = this._n().getBodyAngularVelocity(this.id);
    return new Vec3(w?.[0] ?? 0, w?.[1] ?? 0, w?.[2] ?? 0);
  }

  setAngularVelocity(wx: number, wy: number, wz: number): this;
  setAngularVelocity(w: Vec3 | [number, number, number]): this;
  setAngularVelocity(
    wx: number | Vec3 | [number, number, number],
    wy = 0,
    wz = 0
  ): this {
    const n = this._n();
    const [x, y, z] = toVec3Tuple(wx, wy, wz);
    n.setBodyAngularVelocity(this.id, x, y, z);
    return this;
  }

  applyForce(
    fx: number,
    fy: number,
    fz: number,
    px?: number,
    py?: number,
    pz?: number
  ): this {
    const n = this._n();
    if (px !== undefined) {
      n.applyForce(this.id, fx, fy, fz, px, py ?? 0, pz ?? 0);
    } else {
      n.applyForce(this.id, fx, fy, fz);
    }
    return this;
  }

  applyImpulse(
    ix: number,
    iy: number,
    iz: number,
    px?: number,
    py?: number,
    pz?: number
  ): this {
    const n = this._n();
    if (px !== undefined) {
      n.applyImpulse(this.id, ix, iy, iz, px, py ?? 0, pz ?? 0);
    } else {
      n.applyImpulse(this.id, ix, iy, iz);
    }
    return this;
  }

  applyTorque(tx: number, ty: number, tz: number): this {
    this._n().applyTorque(this.id, tx, ty, tz);
    return this;
  }

  applyAngularImpulse(ix: number, iy: number, iz: number): this {
    this._n().applyAngularImpulse(this.id, ix, iy, iz);
    return this;
  }

  // --- Motion type ---

  getMotionType(): MotionType {
    const type = this._n().getBodyMotionType(this.id);
    return type === "kinematic" || type === "static" ? type : "dynamic";
  }

  setMotionType(type: MotionType): this {
    this._n().setBodyMotionType(this.id, type);
    return this;
  }

  isKinematic(): boolean {
    return this.getMotionType() === "kinematic";
  }

  setKinematic(enabled: boolean): this {
    if (enabled) return this.setMotionType("kinematic");
    if (this.getMotionType() === "kinematic") return this.setMotionType("dynamic");
    return this;
  }

  isStatic(): boolean {
    return this.getMotionType() === "static";
  }

  setStatic(enabled: boolean): this {
    if (enabled) return this.setMotionType("static");
    if (this.getMotionType() === "static") return this.setMotionType("dynamic");
    return this;
  }

  // --- Material / body properties ---

  isSensor(): boolean {
    return Boolean(this._n().isBodySensor(this.id));
  }

  setSensor(isSensor: boolean): this {
    this._n().setBodySensor(this.id, Boolean(isSensor));
    return this;
  }

  getFriction(): number {
    return this._n().getBodyFriction(this.id);
  }

  setFriction(friction: number): this {
    this._n().setBodyFriction(this.id, friction);
    return this;
  }

  getRestitution(): number {
    return this._n().getBodyRestitution(this.id);
  }

  setRestitution(restitution: number): this {
    this._n().setBodyRestitution(this.id, restitution);
    return this;
  }

  getMass(): number {
    return this._n().getBodyMass(this.id);
  }

  setMass(mass: number): this {
    this._n().setBodyMass(this.id, mass);
    return this;
  }

  getGravityScale(): number {
    return this._n().getBodyGravityFactor(this.id);
  }

  setGravityScale(scale: number): this {
    this._n().setBodyGravityFactor(this.id, scale);
    return this;
  }

  getLinearDamping(): number {
    return this._n().getBodyLinearDamping(this.id);
  }

  setLinearDamping(damping: number): this {
    this._n().setBodyLinearDamping(this.id, damping);
    return this;
  }

  getAngularDamping(): number {
    return this._n().getBodyAngularDamping(this.id);
  }

  setAngularDamping(damping: number): this {
    this._n().setBodyAngularDamping(this.id, damping);
    return this;
  }

  isAwake(): boolean {
    return Boolean(this._n().isBodyAwake(this.id));
  }

  setAwake(awake: boolean): this {
    this._n().setBodyAwake(this.id, Boolean(awake));
    return this;
  }

  getTag(): string {
    const id = this._n().getBodyTag(this.id);
    return this.world._tagNameForId(id);
  }

  setTag(tagName: string): this {
    const n = this._n();
    const tagId = this.world._resolveOrRegisterTag(tagName);
    n.setBodyTag(this.id, tagId);
    return this;
  }

  getUserData(): any {
    return this._userData;
  }

  setUserData(data: any): this {
    this._userData = data;
    return this;
  }
}

/**
 * A constraint connecting two colliders in a {@link World3D}.
 */
export class Joint {
  readonly id: number;
  readonly type: JointType;
  readonly colliderA: Collider;
  readonly colliderB: Collider;
  readonly world: World3D;

  private _destroyed = false;

  constructor(
    world: World3D,
    id: number,
    type: JointType,
    colliderA: Collider,
    colliderB: Collider
  ) {
    this.world = world;
    this.id = id;
    this.type = type;
    this.colliderA = colliderA;
    this.colliderB = colliderB;
  }

  _markDestroyed(): void {
    this._destroyed = true;
  }

  isDestroyed(): boolean {
    return this._destroyed || this.world.isDestroyed();
  }

  destroy(): void {
    if (this._destroyed) return;
    const worldAlive = !this.world.isDestroyed();
    this._destroyed = true;
    if (worldAlive) {
      this.world._removeJoint(this);
    }
  }
}

/**
 * A 3D physics world containing colliders, joints, tags and contact events.
 */
export class World3D {
  readonly love: any;

  onEnter: ContactCallback | null = null;
  onStay: ContactCallback | null = null;
  onExit: ContactCallback | null = null;

  private _native: any;
  private _destroyed = false;

  private _colliders: Map<number, Collider> = new Map();
  private _joints: Map<number, Joint> = new Map();

  private _tagNames: string[] = [];
  private _tagIds: Map<string, number> = new Map();

  constructor(love: any, opts?: World3DOptions) {
    this.love = love;

    const nativeOpts: any = {};
    if (opts?.gravity !== undefined) {
      nativeOpts.gravity = toVec3Tuple(opts.gravity);
    }
    if (opts?.allowSleep !== undefined) {
      nativeOpts.allowSleep = Boolean(opts.allowSleep);
    }
    if (opts?.maxBodies !== undefined) {
      nativeOpts.maxBodies = opts.maxBodies;
    }

    const nativeModule = getNativePhysics(love);
    const nativeWorld =
      Object.keys(nativeOpts).length > 0
        ? nativeModule.createWorld(nativeOpts)
        : nativeModule.createWorld();

    if (!nativeWorld || typeof nativeWorld.step !== "function") {
      throw new Error("love.d3.physics: _d3physics.createWorld() returned an invalid world.");
    }
    this._native = nativeWorld;

    // Tag 0 is always "default".
    this._tagNames.push("default");
    this._tagIds.set("default", 0);

    if (opts?.tags) {
      for (const name of opts.tags) {
        if (typeof name === "string") this._resolveOrRegisterTag(name);
      }
    }
  }

  _getNative(): any {
    this._assertAlive();
    return this._native;
  }

  _assertAlive(): void {
    if (this._destroyed) {
      throw new Error("World3D has been destroyed.");
    }
  }

  _resolveOrRegisterTag(name: string): number {
    const key = typeof name === "string" && name.length > 0 ? name : "default";
    const existing = this._tagIds.get(key);
    if (existing !== undefined) return existing;
    if (this._tagNames.length >= MAX_TAGS) {
      throw new Error(
        `World3D: cannot register tag "${key}" (maximum of ${MAX_TAGS} tags reached).`
      );
    }
    const id = this._tagNames.length;
    this._tagNames.push(key);
    this._tagIds.set(key, id);
    return id;
  }

  _tagNameForId(id: number): string {
    return this._tagNames[id] ?? "default";
  }

  private _tagMaskFromFilter(tagFilter?: TagFilter): number | undefined {
    if (tagFilter === undefined || tagFilter === null) return undefined;
    const names = Array.isArray(tagFilter) ? tagFilter : [tagFilter];
    let mask = 0;
    for (const name of names) {
      const id = this._tagIds.get(name);
      if (id !== undefined) mask |= 1 << id;
    }
    return mask;
  }

  // --- Events & stepping ---

  setCallbacks(callbacks: WorldCallbacks): this {
    this._assertAlive();
    if (!callbacks) return this;
    if (callbacks.enter !== undefined) this.onEnter = callbacks.enter;
    if (callbacks.stay !== undefined) this.onStay = callbacks.stay;
    if (callbacks.exit !== undefined) this.onExit = callbacks.exit;
    return this;
  }

  update(dt: number, collisionSteps?: number): this {
    const n = this._getNative();
    if (!Number.isFinite(dt) || dt <= 0) return this;

    if (collisionSteps === undefined) {
      n.step(dt);
    } else {
      n.step(dt, collisionSteps);
    }

    const events = n.drainEvents();
    if (events && events.length > 0) {
      for (const ev of events) {
        if (this._destroyed) break;
        const a = this._colliders.get(ev.bodyA);
        const b = this._colliders.get(ev.bodyB);
        if (!a || !b || a.isDestroyed() || b.isDestroyed()) continue;

        const contact: ContactInfo = {
          normal: new Vec3(ev.nx ?? 0, ev.ny ?? 0, ev.nz ?? 0),
          position: new Vec3(ev.px ?? 0, ev.py ?? 0, ev.pz ?? 0),
          depth: ev.depth ?? 0,
        };

        if (ev.type === "enter") {
          this.onEnter?.(a, b, contact);
        } else if (ev.type === "stay") {
          this.onStay?.(a, b, contact);
        } else if (ev.type === "exit") {
          this.onExit?.(a, b, contact);
        }
      }
    }
    return this;
  }

  // --- Gravity ---

  getGravity(): Vec3 {
    const g = this._getNative().getGravity();
    return new Vec3(g?.[0] ?? 0, g?.[1] ?? 0, g?.[2] ?? 0);
  }

  setGravity(x: number, y: number, z: number): this;
  setGravity(v: Vec3 | [number, number, number]): this;
  setGravity(
    x: number | Vec3 | [number, number, number],
    y = 0,
    z = 0
  ): this {
    const n = this._getNative();
    const [gx, gy, gz] = toVec3Tuple(x, y, z);
    n.setGravity(gx, gy, gz);
    return this;
  }

  // --- Tag collision matrix ---

  disableCollisionBetween(tagA: string, tagB: string): this {
    const n = this._getNative();
    const a = this._resolveOrRegisterTag(tagA);
    const b = this._resolveOrRegisterTag(tagB);
    n.setTagCollision(a, b, false);
    return this;
  }

  enableCollisionBetween(tagA: string, tagB: string): this {
    const n = this._getNative();
    const a = this._resolveOrRegisterTag(tagA);
    const b = this._resolveOrRegisterTag(tagB);
    n.setTagCollision(a, b, true);
    return this;
  }

  isCollisionEnabledBetween(tagA: string, tagB: string): boolean {
    const n = this._getNative();
    const a = this._resolveOrRegisterTag(tagA);
    const b = this._resolveOrRegisterTag(tagB);
    return Boolean(n.getTagCollision(a, b));
  }

  // --- Collider creation ---

  private _applyColliderOptions(spec: any, opts?: ColliderOptions): void {
    if (!opts) return;

    if (opts.motionType !== undefined) {
      spec.motionType = opts.motionType;
    } else if (opts.isStatic === true) {
      spec.motionType = "static";
    } else if (opts.isKinematic === true) {
      spec.motionType = "kinematic";
    }

    if (opts.isSensor !== undefined) spec.isSensor = Boolean(opts.isSensor);
    if (opts.friction !== undefined) spec.friction = opts.friction;
    if (opts.restitution !== undefined) spec.restitution = opts.restitution;
    if (opts.mass !== undefined) spec.mass = opts.mass;
    if (opts.linearDamping !== undefined) spec.linearDamping = opts.linearDamping;
    if (opts.angularDamping !== undefined) spec.angularDamping = opts.angularDamping;

    const gravityFactor = opts.gravityFactor ?? opts.gravityScale;
    if (gravityFactor !== undefined) spec.gravityFactor = gravityFactor;

    const allowSleeping = opts.allowSleeping ?? opts.allowSleep;
    if (allowSleeping !== undefined) spec.allowSleeping = Boolean(allowSleeping);

    if (opts.tag !== undefined) {
      spec.tag = this._resolveOrRegisterTag(opts.tag);
    }
  }

  private _createCollider(
    shapeType: ColliderShapeType,
    position: [number, number, number] | null,
    extra: any,
    opts?: ColliderOptions
  ): Collider {
    const n = this._getNative();
    const spec: any = { shape: shapeType };
    if (position !== null) {
      spec.x = position[0];
      spec.y = position[1];
      spec.z = position[2];
    }
    Object.assign(spec, extra);
    this._applyColliderOptions(spec, opts);

    const id = n.addBody(spec);
    const collider = new Collider(this, id, shapeType, opts?.userData);
    this._colliders.set(id, collider);
    return collider;
  }

  newBoxCollider(
    x: number,
    y: number,
    z: number,
    width = 1,
    height = width,
    depth = height,
    opts?: ColliderOptions
  ): Collider {
    // Width/height/depth are full dimensions; Jolt uses half-extents.
    return this._createCollider(
      "box",
      [x, y, z],
      {
        hx: width * 0.5,
        hy: height * 0.5,
        hz: depth * 0.5,
      },
      opts
    );
  }

  newSphereCollider(
    x: number,
    y: number,
    z: number,
    radius = 0.5,
    opts?: ColliderOptions
  ): Collider {
    return this._createCollider("sphere", [x, y, z], { radius }, opts);
  }

  newCapsuleCollider(
    x: number,
    y: number,
    z: number,
    radius = 0.5,
    length = 1,
    opts?: ColliderOptions
  ): Collider {
    return this._createCollider(
      "capsule",
      [x, y, z],
      {
        radius,
        halfHeight: length * 0.5,
      },
      opts
    );
  }

  newCylinderCollider(
    x: number,
    y: number,
    z: number,
    radius = 0.5,
    length = 1,
    opts?: ColliderOptions
  ): Collider {
    return this._createCollider(
      "cylinder",
      [x, y, z],
      {
        radius,
        halfHeight: length * 0.5,
      },
      opts
    );
  }

  newConvexCollider(
    x: number,
    y: number,
    z: number,
    pointsOrGeometry: Float32Array | number[] | { vertices: Float32Array },
    opts?: ColliderOptions
  ): Collider {
    if (pointsOrGeometry === undefined || pointsOrGeometry === null) {
      throw new Error(
        "World3D.newConvexCollider: expected points or a geometry with vertices."
      );
    }

    const points = isGeometryLike(pointsOrGeometry)
      ? extractPositions8((pointsOrGeometry as any).vertices)
      : toFloat32Array(pointsOrGeometry, "World3D.newConvexCollider");

    return this._createCollider("convex", [x, y, z], { points }, opts);
  }

  newMeshCollider(
    verticesOrGeom:
      | Float32Array
      | number[]
      | { vertices: Float32Array; indices?: Uint32Array },
    indicesOrOpts?: Uint32Array | number[] | ColliderOptions,
    opts?: ColliderOptions
  ): Collider {
    if (verticesOrGeom === undefined || verticesOrGeom === null) {
      throw new Error(
        "World3D.newMeshCollider: expected vertices, indices, or a geometry."
      );
    }

    let options = opts;
    let explicitIndices: Uint32Array | null = null;

    if (indicesOrOpts !== undefined && indicesOrOpts !== null) {
      if (Array.isArray(indicesOrOpts) || ArrayBuffer.isView(indicesOrOpts)) {
        explicitIndices = toUint32Array(
          indicesOrOpts,
          "World3D.newMeshCollider"
        );
      } else if (typeof indicesOrOpts === "object") {
        if (options === undefined) options = indicesOrOpts as ColliderOptions;
      }
    }

    let vertices: Float32Array;
    let indices: Uint32Array | null = explicitIndices;

    if (isGeometryLike(verticesOrGeom)) {
      const geom = verticesOrGeom as { vertices: Float32Array; indices?: Uint32Array };
      vertices = extractPositions8(geom.vertices);
      if (!indices && geom.indices !== undefined) {
        indices = toUint32Array(geom.indices, "World3D.newMeshCollider");
      }
    } else {
      vertices = toFloat32Array(verticesOrGeom, "World3D.newMeshCollider");
    }

    if (!indices || indices.length === 0) {
      throw new Error(
        "World3D.newMeshCollider: triangle indices are required (pass a geometry with indices or a Uint32Array)."
      );
    }

    const meshOpts: ColliderOptions = { ...(options ?? {}) };
    if (meshOpts.motionType === undefined) {
      meshOpts.motionType = "static";
    }

    return this._createCollider(
      "mesh",
      null,
      { vertices, indices },
      meshOpts
    );
  }

  // --- Joint creation ---

  private _createJoint(
    type: JointType,
    colliderA: Collider,
    colliderB: Collider,
    spec: any
  ): Joint {
    const n = this._getNative();
    if (!(colliderA instanceof Collider) || !(colliderB instanceof Collider)) {
      throw new TypeError("World3D joint factories require two Collider instances.");
    }
    if (colliderA.world !== this || colliderB.world !== this) {
      throw new Error("World3D: both colliders must belong to this world.");
    }
    if (colliderA.isDestroyed() || colliderB.isDestroyed()) {
      throw new Error("World3D: cannot create a joint with a destroyed collider.");
    }

    const fullSpec: any = {
      type,
      bodyA: colliderA.id,
      bodyB: colliderB.id,
      ...spec,
    };

    const id = n.addJoint(fullSpec);
    const joint = new Joint(this, id, type, colliderA, colliderB);
    this._joints.set(id, joint);
    return joint;
  }

  newWeldJoint(a: Collider, b: Collider, opts?: JointOptions): Joint {
    const spec: any = { type: "weld" };
    applyJointOptions(spec, opts);
    return this._createJoint("weld", a, b, spec);
  }

  newBallJoint(
    a: Collider,
    b: Collider,
    anchor?: [number, number, number] | Vec3,
    opts?: JointOptions
  ): Joint {
    const spec: any = { type: "ball" };
    applyJointOptions(spec, opts);
    if (anchor !== undefined) {
      const p = toVec3Tuple(anchor);
      spec.anchorA = p;
      spec.anchorB = p;
    }
    return this._createJoint("ball", a, b, spec);
  }

  newHingeJoint(
    a: Collider,
    b: Collider,
    anchor: [number, number, number] | Vec3,
    axis: [number, number, number] | Vec3,
    opts?: JointOptions
  ): Joint {
    const spec: any = { type: "hinge" };
    applyJointOptions(spec, opts);
    const p = toVec3Tuple(anchor);
    spec.anchorA = p;
    spec.anchorB = p;
    spec.axis = normalizeAxis(toVec3Tuple(axis));
    return this._createJoint("hinge", a, b, spec);
  }

  newSliderJoint(
    a: Collider,
    b: Collider,
    axis: [number, number, number] | Vec3,
    opts?: JointOptions
  ): Joint {
    const spec: any = { type: "slider" };
    applyJointOptions(spec, opts);
    spec.axis = normalizeAxis(toVec3Tuple(axis));
    return this._createJoint("slider", a, b, spec);
  }

  newDistanceJoint(
    a: Collider,
    b: Collider,
    anchorA?: [number, number, number] | Vec3,
    anchorB?: [number, number, number] | Vec3,
    opts?: JointOptions
  ): Joint {
    const spec: any = { type: "distance" };
    applyJointOptions(spec, opts);
    if (anchorA !== undefined) spec.anchorA = toVec3Tuple(anchorA);
    if (anchorB !== undefined) spec.anchorB = toVec3Tuple(anchorB);
    return this._createJoint("distance", a, b, spec);
  }

  newConeJoint(
    a: Collider,
    b: Collider,
    anchor: [number, number, number] | Vec3,
    axis: [number, number, number] | Vec3,
    halfConeAngle: number,
    opts?: JointOptions
  ): Joint {
    const spec: any = { type: "cone" };
    applyJointOptions(spec, opts);
    const p = toVec3Tuple(anchor);
    spec.anchorA = p;
    spec.anchorB = p;
    spec.axis = normalizeAxis(toVec3Tuple(axis));
    spec.halfConeAngle = halfConeAngle;
    return this._createJoint("cone", a, b, spec);
  }

  // --- Queries ---

  private _makeRaycastHit(
    hit: any,
    originX: number,
    originY: number,
    originZ: number,
    tagMask: number | undefined
  ): RaycastHit | null {
    if (!hit) return null;
    const collider = this._colliders.get(hit.bodyId);
    if (!collider || collider.isDestroyed()) return null;
    if (tagMask !== undefined) {
      const tagId = this._native.getBodyTag(collider.id);
      if ((tagMask & (1 << tagId)) === 0) return null;
    }

    const point = new Vec3(hit.x ?? 0, hit.y ?? 0, hit.z ?? 0);
    const normal = new Vec3(hit.nx ?? 0, hit.ny ?? 0, hit.nz ?? 0);
    const fraction = hit.fraction ?? 0;
    const distance = Math.hypot(
      point.x - originX,
      point.y - originY,
      point.z - originZ
    );
    return { collider, point, normal, distance, fraction };
  }

  raycast(
    ox: number,
    oy: number,
    oz: number,
    dx: number,
    dy: number,
    dz: number,
    maxDist?: number,
    tagFilter?: TagFilter
  ): RaycastHit | null {
    const n = this._getNative();
    const tagMask = this._tagMaskFromFilter(tagFilter);
    if (tagMask === 0) return null;

    const dist =
      maxDist === undefined && tagMask !== undefined
        ? DEFAULT_RAYCAST_DISTANCE
        : maxDist;

    let result: any;
    if (dist === undefined) {
      result = n.raycast(ox, oy, oz, dx, dy, dz);
    } else if (tagMask === undefined) {
      result = n.raycast(ox, oy, oz, dx, dy, dz, dist);
    } else {
      result = n.raycast(ox, oy, oz, dx, dy, dz, dist, tagMask);
    }

    return this._makeRaycastHit(result, ox, oy, oz, tagMask);
  }

  raycastAll(
    ox: number,
    oy: number,
    oz: number,
    dx: number,
    dy: number,
    dz: number,
    maxDist?: number,
    tagFilter?: TagFilter
  ): RaycastHit[] {
    const n = this._getNative();
    const tagMask = this._tagMaskFromFilter(tagFilter);
    if (tagMask === 0) return [];

    const dist =
      maxDist === undefined && tagMask !== undefined
        ? DEFAULT_RAYCAST_DISTANCE
        : maxDist;

    let results: any;
    if (dist === undefined) {
      results = n.raycastAll(ox, oy, oz, dx, dy, dz);
    } else if (tagMask === undefined) {
      results = n.raycastAll(ox, oy, oz, dx, dy, dz, dist);
    } else {
      results = n.raycastAll(ox, oy, oz, dx, dy, dz, dist, tagMask);
    }

    const hits: RaycastHit[] = [];
    if (results && results.length > 0) {
      for (const raw of results) {
        const hit = this._makeRaycastHit(raw, ox, oy, oz, tagMask);
        if (hit) hits.push(hit);
      }
    }
    return hits;
  }

  private _mapOverlapIds(
    ids: any,
    tagMask: number | undefined
  ): Collider[] {
    const out: Collider[] = [];
    if (!ids || ids.length === 0) return out;
    const seen = new Set<number>();
    for (const id of ids) {
      if (seen.has(id)) continue;
      seen.add(id);
      const collider = this._colliders.get(id);
      if (!collider || collider.isDestroyed()) continue;
      if (tagMask !== undefined) {
        const tagId = this._native.getBodyTag(collider.id);
        if ((tagMask & (1 << tagId)) === 0) continue;
      }
      out.push(collider);
    }
    return out;
  }

  overlapSphere(
    x: number,
    y: number,
    z: number,
    radius: number,
    tagFilter?: TagFilter
  ): Collider[] {
    const n = this._getNative();
    const tagMask = this._tagMaskFromFilter(tagFilter);
    if (tagMask === 0) return [];
    const ids =
      tagMask === undefined
        ? n.overlapSphere(x, y, z, radius)
        : n.overlapSphere(x, y, z, radius, tagMask);
    return this._mapOverlapIds(ids, tagMask);
  }

  overlapBox(
    x: number,
    y: number,
    z: number,
    width: number,
    height: number,
    depth: number,
    orientation?: QuatInput | TagFilter,
    tagFilter?: TagFilter
  ): Collider[] {
    const n = this._getNative();

    let quat: [number, number, number, number] = IDENTITY_QUAT;
    let filter: TagFilter | undefined = tagFilter;

    if (
      typeof orientation === "string" ||
      (Array.isArray(orientation) &&
        (orientation.length === 0 || typeof orientation[0] === "string"))
    ) {
      filter = orientation as TagFilter;
    } else if (orientation !== undefined && orientation !== null) {
      quat = toQuatTuple(orientation);
    }

    const tagMask = this._tagMaskFromFilter(filter);
    if (tagMask === 0) return [];

    const hx = width * 0.5;
    const hy = height * 0.5;
    const hz = depth * 0.5;

    const ids =
      tagMask === undefined
        ? n.overlapBox(x, y, z, hx, hy, hz, quat[0], quat[1], quat[2], quat[3])
        : n.overlapBox(
            x,
            y,
            z,
            hx,
            hy,
            hz,
            quat[0],
            quat[1],
            quat[2],
            quat[3],
            tagMask
          );
    return this._mapOverlapIds(ids, tagMask);
  }

  // --- Bookkeeping / lifecycle ---

  getColliders(): Collider[] {
    this._assertAlive();
    return Array.from(this._colliders.values());
  }

  getColliderCount(): number {
    this._assertAlive();
    return this._colliders.size;
  }

  _removeCollider(collider: Collider): void {
    if (this._destroyed) return;
    if (this._colliders.get(collider.id) !== collider) return;
    this._colliders.delete(collider.id);

    const attachedJointIds: number[] = [];
    for (const [jointId, joint] of this._joints) {
      if (joint.colliderA === collider || joint.colliderB === collider) {
        joint._markDestroyed();
        attachedJointIds.push(jointId);
      }
    }
    for (const jointId of attachedJointIds) {
      this._joints.delete(jointId);
      this._native.removeJoint(jointId);
    }

    this._native.removeBody(collider.id);
  }

  _removeJoint(joint: Joint): void {
    if (this._destroyed) return;
    if (this._joints.get(joint.id) !== joint) return;
    this._joints.delete(joint.id);
    this._native.removeJoint(joint.id);
  }

  isDestroyed(): boolean {
    return this._destroyed;
  }

  destroy(): void {
    if (this._destroyed) return;
    this._destroyed = true;

    for (const collider of this._colliders.values()) {
      collider._markDestroyed();
    }
    this._colliders.clear();

    for (const joint of this._joints.values()) {
      joint._markDestroyed();
    }
    this._joints.clear();

    this._native.destroy();
  }
}

/**
 * Creates the `love.d3.physics` namespace. Does not open the native
 * `_d3physics` module until `newWorld()` is called.
 */
export function createD3PhysicsModule(love: any): {
  World: typeof World3D;
  Collider: typeof Collider;
  Joint: typeof Joint;
  newWorld: (opts?: World3DOptions) => World3D;
} {
  return {
    World: World3D,
    Collider,
    Joint,
    newWorld(opts?: World3DOptions): World3D {
      return new World3D(love, opts);
    },
  };
}
