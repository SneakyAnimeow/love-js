/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

// TypeScript declarations for the `love.d3` 3D engine namespace:
// math primitives, cameras, immediate-mode rendering passes, PBR materials,
// lights and fog, procedural geometry, glTF/OBJ/STL models with skeletal
// animation, shadow mapping, and Jolt-backed 3D rigid-body physics.

import type {
  Texture,
  Canvas,
  Mesh,
  Shader,
  ImageData,
  CompressedImageData,
  ImageSettings,
  CanvasSettings,
  VertexUsage,
  CompareMode,
} from "./love-graphics-math.js";

// ---------------------------------------------------------------------------
// Math
// ---------------------------------------------------------------------------

/**
 * A 2D vector class used by 3D helpers and user code.
 * All arithmetic methods mutate the receiver and return `this` for chaining.
 */
export declare class D3Vec2 {
  /** Horizontal component. */
  x: number;
  /** Vertical component. */
  y: number;

  /** Creates a 2D vector with the given components (defaults to `0, 0`). */
  constructor(x?: number, y?: number);
  /** Sets both components in place. */
  set(x: number, y: number): this;
  /** Returns a new copy of this vector. */
  clone(): D3Vec2;
  /** Copies another vector's components into this one. */
  copy(v: D3Vec2): this;
  /** Component-wise addition (`this += v`). */
  add(v: D3Vec2): this;
  /** Component-wise subtraction (`this -= v`). */
  sub(v: D3Vec2): this;
  /** Component-wise multiplication (`this *= v`). */
  mul(v: D3Vec2): this;
  /** Component-wise division (`this /= v`). */
  div(v: D3Vec2): this;
  /** Multiplies both components by a scalar. */
  scale(s: number): this;
  /** Returns the dot product with another vector. */
  dot(v: D3Vec2): number;
  /** Returns the Euclidean length. */
  length(): number;
  /** Returns the squared Euclidean length. */
  lengthSq(): number;
  /** Normalizes this vector in place (zero-length vectors are unchanged). */
  normalize(): this;
  /** Linearly interpolates toward `v` by `t` in place. */
  lerp(v: D3Vec2, t: number): this;
  /** Returns the Euclidean distance to `v`. */
  distance(v: D3Vec2): number;
  /** Returns the components as a `[x, y]` tuple. */
  toArray(): [number, number];
}

/** A mutable 3D vector class with right-handed coordinate helpers. */
export declare class D3Vec3 {
  /** X component. */
  x: number;
  /** Y component (up). */
  y: number;
  /** Z component (back; `-Z` is forward). */
  z: number;

  /** Creates a 3D vector with the given components (defaults to `0, 0, 0`). */
  constructor(x?: number, y?: number, z?: number);
  /** Sets the components from numbers, or copies all components from another vector. */
  set(x: number, y?: number, z?: number): this;
  /** Copies all components from another vector. */
  set(v: D3Vec3): this;
  /** Returns a new copy of this vector. */
  clone(): D3Vec3;
  /** Copies another vector's components into this one. */
  copy(v: D3Vec3): this;
  /** Component-wise addition (`this += v`). */
  add(v: D3Vec3): this;
  /** Component-wise subtraction (`this -= v`). */
  sub(v: D3Vec3): this;
  /** Component-wise multiplication (`this *= v`). */
  mul(v: D3Vec3): this;
  /** Multiplies all components by a scalar. */
  scale(s: number): this;
  /** Negates all components. */
  negate(): this;
  /** Returns the dot product with another vector. */
  dot(v: D3Vec3): number;
  /** Sets this vector to the cross product `this × v`. */
  cross(v: D3Vec3): this;
  /** Returns the Euclidean length. */
  length(): number;
  /** Returns the squared Euclidean length. */
  lengthSq(): number;
  /** Normalizes this vector in place (zero-length vectors are unchanged). */
  normalize(): this;
  /** Returns the Euclidean distance to `v`. */
  distance(v: D3Vec3): number;
  /** Linearly interpolates toward `v` by `t` in place. */
  lerp(v: D3Vec3, t: number): this;
  /** Transforms this vector as a point by a 4x4 matrix, dividing by `w`. */
  transformMat4(m: D3Mat4): this;
  /** Rotates this vector by a unit quaternion in place. */
  transformQuat(q: D3Quat): this;
  /** Returns the components as a `[x, y, z]` tuple (alias of `toArray`). */
  unpack(): [number, number, number];
  /** Returns the components as a `[x, y, z]` tuple. */
  toArray(): [number, number, number];
}

/** A mutable 4-component vector class. */
export declare class D3Vec4 {
  /** X component. */
  x: number;
  /** Y component. */
  y: number;
  /** Z component. */
  z: number;
  /** W component. */
  w: number;

  /** Creates a 4D vector with the given components (defaults to `0, 0, 0, 0`). */
  constructor(x?: number, y?: number, z?: number, w?: number);
  /** Sets all four components in place. */
  set(x: number, y: number, z: number, w: number): this;
  /** Returns a new copy of this vector. */
  clone(): D3Vec4;
  /** Copies another vector's components into this one. */
  copy(v: D3Vec4): this;
  /** Component-wise addition (`this += v`). */
  add(v: D3Vec4): this;
  /** Component-wise subtraction (`this -= v`). */
  sub(v: D3Vec4): this;
  /** Multiplies all components by a scalar. */
  scale(s: number): this;
  /** Returns the dot product with another vector. */
  dot(v: D3Vec4): number;
  /** Returns the Euclidean length. */
  length(): number;
  /** Normalizes this vector in place (zero-length vectors are unchanged). */
  normalize(): this;
  /** Linearly interpolates toward `v` by `t` in place. */
  lerp(v: D3Vec4, t: number): this;
  /** Returns the components as a `[x, y, z, w]` tuple. */
  toArray(): [number, number, number, number];
}

/**
 * A unit quaternion used for 3D rotations.
 * Euler angles use intrinsic YXZ order (`R = Ry(yaw) * Rx(pitch) * Rz(roll)`).
 */
export declare class D3Quat {
  /** X component of the imaginary part. */
  x: number;
  /** Y component of the imaginary part. */
  y: number;
  /** Z component of the imaginary part. */
  z: number;
  /** W (real) component. */
  w: number;

  /** Creates a quaternion (identity `0, 0, 0, 1` by default). */
  constructor(x?: number, y?: number, z?: number, w?: number);
  /** Sets all four components in place. */
  set(x: number, y: number, z: number, w: number): this;
  /** Resets this quaternion to the identity rotation. */
  identity(): this;
  /** Returns a new copy of this quaternion. */
  clone(): D3Quat;
  /** Copies another quaternion's components into this one. */
  copy(q: D3Quat): this;
  /** Sets this quaternion from an axis and an angle in radians. */
  fromAxisAngle(ax: number, ay: number, az: number, angleRad: number): this;
  /** Sets this quaternion from intrinsic YXZ Euler angles (radians). */
  fromEuler(yaw: number, pitch: number, roll: number): this;
  /** Extracts `[yaw, pitch, roll]` Euler angles in radians. */
  toEuler(): [number, number, number];
  /** Sets this quaternion from the rotation part of a matrix (normalized). */
  fromMat4(m: D3Mat4): this;
  /** Multiplies by another quaternion: `this = this * q` (Hamilton product). */
  mul(q: D3Quat): this;
  /** Conjugates this quaternion in place (inverse for unit quaternions). */
  conjugate(): this;
  /** Inverts this quaternion in place (falls back to identity if zero). */
  invert(): this;
  /** Normalizes this quaternion in place (zero-length becomes identity). */
  normalize(): this;
  /** Returns the dot product with another quaternion. */
  dot(q: D3Quat): number;
  /** Spherically interpolates toward `q` by `t` in place. */
  slerp(q: D3Quat, t: number): this;
  /** Returns a new vector rotated by this quaternion. */
  rotateVec3(v: D3Vec3): D3Vec3;
  /** Returns the components as a `[x, y, z, w]` tuple (alias of `toArray`). */
  unpack(): [number, number, number, number];
  /** Returns the components as a `[x, y, z, w]` tuple. */
  toArray(): [number, number, number, number];
}

/**
 * A 4x4 matrix stored column-major in a `Float32Array(16)`.
 * All transform methods post-multiply the current matrix and return `this`.
 */
export declare class D3Mat4 {
  /** Column-major matrix storage (16 floats). */
  readonly data: Float32Array;

  /** Creates an identity 4x4 matrix. */
  constructor();
  /** Resets this matrix to identity. */
  identity(): this;
  /** Returns a new copy of this matrix. */
  clone(): D3Mat4;
  /** Copies another matrix's elements into this one. */
  copy(m: D3Mat4): this;
  /** Writes up to 16 values into the matrix's underlying storage. */
  set(...values: number[]): this;
  /** Returns the 16 elements as a plain number array. */
  toArray(): number[];
  /** Post-multiplies by `b`: `this = this * b`. */
  mul(b: D3Mat4): this;
  /** Sets this matrix to `a * b`. */
  multiplyMatrices(a: D3Mat4, b: D3Mat4): this;
  /** Post-multiplies by a translation matrix. */
  translate(x: number, y: number, z: number): this;
  /** Post-multiplies by a rotation around an arbitrary axis (angle in radians). */
  rotate(angleRad: number, ax: number, ay: number, az: number): this;
  /** Post-multiplies by a rotation from a quaternion. */
  rotateQuat(q: D3Quat): this;
  /** Post-multiplies by a scale matrix (uniform if `sy`/`sz` are omitted). */
  scale(sx: number, sy?: number, sz?: number): this;
  /** Builds a TRS matrix from position, rotation and scale. */
  compose(pos: D3Vec3, rot: D3Quat, scl: D3Vec3): this;
  /** Sets this matrix to a right-handed perspective projection (fovY in radians). */
  perspective(fovYRad: number, aspect: number, near: number, far: number): this;
  /** Sets this matrix to a right-handed orthographic projection. */
  orthographic(
    left: number,
    right: number,
    bottom: number,
    top: number,
    near: number,
    far: number
  ): this;
  /** Sets this matrix to a view matrix looking from `eye` toward `target`. */
  lookAt(eye: D3Vec3, target: D3Vec3, up?: D3Vec3): this;
  /** Inverts this matrix in place (resets to identity if singular). */
  invert(): this;
  /** Transposes this matrix in place. */
  transpose(): this;
  /** Returns the inverse-transpose of the upper 3x3 as column-major `Float32Array(9)`. */
  extractNormalMatrix3(): Float32Array;
}

/** A 3D ray consisting of an origin and a direction vector. */
export interface D3Ray {
  /** Ray origin in world space. */
  origin: D3Vec3;
  /** Normalized or arbitrary ray direction. */
  direction: D3Vec3;
}

/** An axis-aligned bounding box defined by minimum and maximum corners. */
export interface D3AABB {
  /** Minimum corner of the box. */
  min: D3Vec3;
  /** Maximum corner of the box. */
  max: D3Vec3;
}

/** The `love.d3.math` namespace containing math constructors and ray helpers. */
export interface D3MathModule {
  /** 2D vector constructor. */
  Vec2: typeof D3Vec2;
  /** 3D vector constructor. */
  Vec3: typeof D3Vec3;
  /** 4D vector constructor. */
  Vec4: typeof D3Vec4;
  /** Quaternion constructor. */
  Quat: typeof D3Quat;
  /** 4x4 matrix constructor. */
  Mat4: typeof D3Mat4;
  /** Creates a new 2D vector. */
  vec2(x?: number, y?: number): D3Vec2;
  /** Creates a new 3D vector from components, an existing vector, or an array. */
  vec3(x?: number | D3Vec3 | ReadonlyArray<number>, y?: number, z?: number): D3Vec3;
  /** Creates a new 4D vector from components. */
  vec4(x?: number, y?: number, z?: number, w?: number): D3Vec4;
  /** Creates a new quaternion from components. */
  quat(x?: number, y?: number, z?: number, w?: number): D3Quat;
  /** Creates a new identity 4x4 matrix. */
  mat4(): D3Mat4;
  /** Converts degrees to radians. */
  degToRad(deg: number): number;
  /** Converts radians to degrees. */
  radToDeg(rad: number): number;
  /** Intersects a ray with a sphere, returning the hit distance `t` or `null`. */
  rayIntersectSphere(ray: D3Ray, center: D3Vec3, radius: number): number | null;
  /** Intersects a ray with an AABB, returning the hit distance `t` or `null`. */
  rayIntersectBox(ray: D3Ray, box: D3AABB): number | null;
  /** Intersects a ray with a plane, returning the hit distance `t` or `null`. */
  rayIntersectPlane(ray: D3Ray, planePoint: D3Vec3, planeNormal: D3Vec3): number | null;
}

// ---------------------------------------------------------------------------
// Cameras & controllers
// ---------------------------------------------------------------------------

/** Options accepted by the {@link D3Camera} constructor. */
export interface D3CameraOptions {
  /** Vertical field of view in degrees (default `67`). */
  fov?: number;
  /** Near clip plane distance (default `0.05`). */
  near?: number;
  /** Far clip plane distance (default `1000`). */
  far?: number;
  /** Viewport aspect ratio (width / height, default `16 / 9`). */
  aspect?: number;
  /** Use an orthographic projection when `true` (default `false`). */
  orthographic?: boolean;
  /** Half-height of the orthographic frustum (default `5`). */
  orthoSize?: number;
  /** Initial camera world position (default `[0, 0, 0]`). */
  position?: [number, number, number];
  /** Initial look-at target; when provided the camera faces it. */
  target?: [number, number, number];
  /** World up vector used with `target` (default `[0, 1, 0]`). */
  up?: [number, number, number];
}

/** A perspective or orthographic 3D camera with cached view/projection matrices. */
export declare class D3Camera {
  /** Camera world position. Mutating `position` invalidates cached matrices. */
  position: D3Vec3;
  /** Camera world orientation quaternion. Mutating it invalidates cached matrices. */
  orientation: D3Quat;
  /** Vertical field of view in degrees. */
  fov: number;
  /** Near clip plane distance. */
  near: number;
  /** Far clip plane distance. */
  far: number;
  /** Viewport aspect ratio (width / height). */
  aspect: number;
  /** Whether the camera uses an orthographic projection. */
  orthographic: boolean;
  /** Half-height of the orthographic frustum. */
  orthoSize: number;

  /** Creates a camera from optional settings. */
  constructor(opts?: D3CameraOptions);
  /** Sets the world position from three numbers. */
  setPosition(x: number, y: number, z: number): this;
  /** Returns the world position as a `[x, y, z]` tuple. */
  getPosition(): [number, number, number];
  /** Returns a copy of the camera position as a {@link D3Vec3}. */
  getPositionVec(): D3Vec3;
  /** Sets the orientation from quaternion components. */
  setOrientation(qx: number, qy: number, qz: number, qw: number): this;
  /** Sets the orientation from a quaternion instance. */
  setOrientation(q: D3Quat): this;
  /** Returns the orientation as a `[x, y, z, w]` tuple. */
  getOrientation(): [number, number, number, number];
  /** Sets the orientation from intrinsic YXZ Euler angles (radians). */
  setEuler(yaw: number, pitch: number, roll?: number): this;
  /** Returns `[yaw, pitch, roll]` Euler angles in radians. */
  getEuler(): [number, number, number];
  /** Orients the camera to look at a world-space point with an optional up axis. */
  lookAt(
    tx: number,
    ty: number,
    tz: number,
    upX?: number,
    upY?: number,
    upZ?: number
  ): this;
  /** Translates the camera in world space. */
  move(dx: number, dy: number, dz: number): this;
  /** Translates the camera along its local right/up/forward axes. */
  moveLocal(right: number, up: number, forward: number): this;
  /** Returns the camera's local forward direction (`-Z`) in world space. */
  getForward(): D3Vec3;
  /** Returns the camera's local right direction (`+X`) in world space. */
  getRight(): D3Vec3;
  /** Returns the camera's local up direction (`+Y`) in world space. */
  getUp(): D3Vec3;
  /** Sets the vertical field of view in degrees. */
  setFov(fovDegrees: number): this;
  /** Returns the vertical field of view in degrees. */
  getFov(): number;
  /** Sets the near and far clip distances. */
  setClip(near: number, far: number): this;
  /** Returns `[near, far]` clip distances. */
  getClip(): [number, number];
  /** Sets the viewport aspect ratio. */
  setAspect(aspect: number): this;
  /** Returns the aspect ratio. */
  getAspect(): number;
  /** Enables or disables orthographic projection (optionally updating `orthoSize`). */
  setOrthographic(enabled: boolean, orthoSize?: number): this;
  /** Returns `true` when orthographic projection is enabled. */
  isOrthographic(): boolean;
  /** Returns the cached column-major view matrix. */
  getViewMatrix(): D3Mat4;
  /** Returns the cached projection matrix, optionally overriding the aspect ratio. */
  getProjectionMatrix(aspectOverride?: number): D3Mat4;
  /** Returns the cached projection * view matrix, optionally overriding aspect. */
  getViewProjectionMatrix(aspectOverride?: number): D3Mat4;
  /** Builds a world-space pick ray from screen coordinates in a viewport. */
  screenToWorldRay(
    screenX: number,
    screenY: number,
    viewportW: number,
    viewportH: number
  ): D3Ray;
  /** Projects a world-space point to `[screenX, screenY, ndcZ]` in a viewport. */
  worldToScreen(
    wx: number,
    wy: number,
    wz: number,
    viewportW: number,
    viewportH: number
  ): [number, number, number];
  /** Copies the camera pose to `love.audio` as listener position/orientation. */
  syncAudioListener(love: unknown): void;
}

/** Options accepted by the {@link D3OrbitController} constructor. */
export interface D3OrbitControllerOptions {
  /** Orbit pivot point in world space (default `[0, 0, 0]`). */
  target?: [number, number, number];
  /** Distance from the target (default `5`). */
  distance?: number;
  /** Horizontal orbit angle in radians (default `0`). */
  azimuth?: number;
  /** Vertical orbit angle in radians (default `0`, clamped near ±PI/2). */
  elevation?: number;
  /** Minimum allowed distance (default `0.1`). */
  minDistance?: number;
  /** Maximum allowed distance (default `1000`). */
  maxDistance?: number;
  /** Mouse-drag sensitivity (default `0.005`). */
  sensitivity?: number;
  /** Mouse-wheel zoom speed (default `0.1`). */
  zoomSpeed?: number;
}

/** An orbit-style camera controller driven by mouse drag and wheel input. */
export declare class D3OrbitController {
  /** Camera controlled by this controller. */
  camera: D3Camera;
  /** Orbit pivot point. */
  target: D3Vec3;
  /** Current distance from the pivot. */
  distance: number;
  /** Horizontal orbit angle in radians. */
  azimuth: number;
  /** Vertical orbit angle in radians. */
  elevation: number;
  /** Minimum allowed distance. */
  minDistance: number;
  /** Maximum allowed distance. */
  maxDistance: number;
  /** Mouse-drag sensitivity. */
  sensitivity: number;
  /** Mouse-wheel zoom speed. */
  zoomSpeed: number;

  /** Creates a controller for a camera with optional settings. */
  constructor(camera: D3Camera, opts?: D3OrbitControllerOptions);
  /** Sets the orbit pivot from three numbers. */
  setTarget(x: number, y: number, z: number): this;
  /** Returns the orbit pivot as a `[x, y, z]` tuple. */
  getTarget(): [number, number, number];
  /** Sets the distance from the target (clamped to min/max). */
  setDistance(d: number): this;
  /** Updates azimuth/elevation from a mouse movement delta (ignored when not dragging). */
  onMouseMoved(dx: number, dy: number, isDragging?: boolean): this;
  /** Zooms in/out from a mouse wheel delta. */
  onWheelMoved(wheelY: number): this;
  /** Applies the orbit position and look-at orientation to the camera. */
  update(dt?: number): this;
}

/** Options accepted by the {@link D3FPSController} constructor. */
export interface D3FPSControllerOptions {
  /** Movement speed in units per second (default `5`). */
  speed?: number;
  /** Speed multiplier while holding Shift (default `2`). */
  sprintMultiplier?: number;
  /** Mouse look sensitivity (default `0.0025`). */
  sensitivity?: number;
  /** Maximum absolute pitch angle in radians (default `PI / 2 - 0.01`). */
  maxPitch?: number;
}

/** A first-person camera controller supporting mouse look and WASD movement. */
export declare class D3FPSController {
  /** Camera controlled by this controller. */
  camera: D3Camera;
  /** Movement speed in units per second. */
  speed: number;
  /** Speed multiplier while sprinting. */
  sprintMultiplier: number;
  /** Mouse look sensitivity. */
  sensitivity: number;
  /** Maximum absolute pitch angle in radians. */
  maxPitch: number;
  /** Current yaw angle in radians. */
  yaw: number;
  /** Current pitch angle in radians. */
  pitch: number;

  /** Creates a controller for a camera with optional settings. */
  constructor(camera: D3Camera, opts?: D3FPSControllerOptions);
  /** Updates yaw/pitch from a mouse movement delta and applies orientation. */
  onMouseMoved(dx: number, dy: number): this;
  /** Advances camera movement from keyboard state held on the `love` instance. */
  update(dt: number, love?: unknown): this;
}

// ---------------------------------------------------------------------------
// Materials, lights, passes & geometry
// ---------------------------------------------------------------------------

/** Face culling mode used by render passes and shadow maps. */
export type D3CullMode = "back" | "front" | "none";

/** RGBA color tuple where alpha is optional and defaults to `1`. */
export type D3RGBA = [number, number, number, number?];

/** Options accepted by the {@link D3Material} constructor. */
export interface D3MaterialOptions {
  /** Base RGBA color; alias of `color`, takes precedence when both are set. */
  baseColor?: D3RGBA;
  /** Base RGBA color alias for `baseColor`. */
  color?: D3RGBA;
  /** Metalness factor in `[0, 1]` (default `0`). */
  metallic?: number;
  /** Surface roughness in `[0, 1]` (default `0.6`). */
  roughness?: number;
  /** Emissive RGB color added to the final lit color (default `[0, 0, 0]`). */
  emissive?: [number, number, number];
  /** Optional base color texture (default `null`). */
  texture?: Texture | null;
  /** When `true`, renders with the unlit shader (default `false`). */
  unlit?: boolean;
  /** Alpha test threshold; fragments below it are discarded (default `0`). */
  alphaCutoff?: number;
  /** Disables back-face culling for this material (default `false`). */
  doubleSided?: boolean;
  /** Enables wireframe rendering for this material (default `false`). */
  wireframe?: boolean;
  /** Custom shader override for this material (default `null`). */
  shader?: Shader | null;
}

/** Surface description used when drawing 3D meshes and primitives. */
export declare class D3Material {
  /** Base RGBA color in `[0, 1]` range. */
  baseColor: [number, number, number, number];
  /** Metalness factor in `[0, 1]`. */
  metallic: number;
  /** Surface roughness in `[0, 1]`. */
  roughness: number;
  /** Emissive RGB color. */
  emissive: [number, number, number];
  /** Optional base color texture. */
  texture: Texture | null;
  /** Whether the material uses the unlit shader. */
  unlit: boolean;
  /** Alpha test cutoff (0 disables alpha testing). */
  alphaCutoff: number;
  /** Whether back-face culling is disabled. */
  doubleSided: boolean;
  /** Whether wireframe rendering is enabled. */
  wireframe: boolean;
  /** Optional custom shader override. */
  shader: Shader | null;

  /** Creates a material from optional settings. */
  constructor(options?: D3MaterialOptions);
  /** Sets the base color. */
  setColor(r: number, g: number, b: number, a?: number): this;
  /** Sets or clears the base color texture. */
  setTexture(img: Texture | null): this;
  /** Sets the metalness factor. */
  setMetallic(m: number): this;
  /** Sets the surface roughness. */
  setRoughness(r: number): this;
  /** Sets the emissive color. */
  setEmissive(r: number, g: number, b: number): this;
  /** Enables or disables unlit shading. */
  setUnlit(enabled: boolean): this;
  /** Sets the alpha test cutoff. */
  setAlphaCutoff(cutoff: number): this;
  /** Enables or disables double-sided rendering. */
  setDoubleSided(enabled: boolean): this;
  /** Returns an independent copy of this material. */
  clone(): D3Material;
}

/** Light types supported by the 3D lighting manager. */
export type D3LightType = "directional" | "point" | "spot";

/** Options accepted by light creation helpers. */
export interface D3LightOptions {
  /** Light position for point and spot lights (default `[0, 0, 0]`). */
  position?: [number, number, number];
  /** Travel direction for directional and spot lights (default `[0, -1, 0]`). */
  direction?: [number, number, number];
  /** Light RGB color (default `[1, 1, 1]`). */
  color?: [number, number, number];
  /** Light intensity multiplier (default `1`). */
  intensity?: number;
  /** Attenuation range for point/spot lights (default `10`). */
  range?: number;
  /** Spot cone inner angle in degrees (default `20`). */
  innerAngle?: number;
  /** Spot cone outer angle in degrees (default `30`). */
  outerAngle?: number;
  /** Whether the light contributes to shading (default `true`). */
  enabled?: boolean;
}

/** A runtime light entry managed by the 3D lighting system. */
export interface D3Light {
  /** Unique numeric light identifier. */
  id: number;
  /** Kind of light. */
  type: D3LightType;
  /** World position (used by point/spot lights). */
  position: [number, number, number];
  /** Travel direction (used by directional/spot lights). */
  direction: [number, number, number];
  /** RGB color. */
  color: [number, number, number];
  /** Intensity multiplier. */
  intensity: number;
  /** Attenuation range (point/spot lights). */
  range: number;
  /** Spot cone inner angle in degrees. */
  innerAngle: number;
  /** Spot cone outer angle in degrees. */
  outerAngle: number;
  /** Whether the light is enabled. */
  enabled: boolean;
}

/** Current fog configuration state. */
export interface D3FogConfig {
  /** Whether fog is enabled. */
  enabled: boolean;
  /** Fog RGB color. */
  color: [number, number, number];
  /** Distance where fog begins. */
  start: number;
  /** Distance where fog reaches full density. */
  end: number;
}

/** Options accepted by `setFog()` to configure distance fog. */
export interface D3FogOptions {
  /** Whether fog is enabled (defaults to `true`). */
  enabled?: boolean;
  /** Fog RGB color. */
  color?: [number, number, number];
  /** Distance where fog begins. */
  start?: number;
  /** Distance where fog reaches full density. */
  end?: number;
}

/**
 * Collects and uploads dynamic lights, hemisphere ambient light, and fog.
 * Defaults to a studio key light and hemisphere ambient until customized.
 */
export declare class D3LightManager {
  /** Hemisphere sky ambient RGB color. */
  ambientSky: [number, number, number];
  /** Hemisphere ground ambient RGB color. */
  ambientGround: [number, number, number];
  /** Current fog configuration. */
  fog: D3FogConfig;
  /** Default directional studio key light used when no custom lights exist. */
  readonly defaultKeyLight: D3Light;

  /** Creates a light manager with default studio lighting. */
  constructor();
  /** Adds a directional light from an options object. */
  addDirectionalLight(options?: D3LightOptions): D3Light;
  /** Adds a directional light from direction, color, and intensity. */
  addDirectionalLight(
    direction?: [number, number, number],
    color?: [number, number, number],
    intensity?: number
  ): D3Light;
  /** Adds a point light from an options object. */
  addPointLight(options?: D3LightOptions): D3Light;
  /** Adds a point light from position, color, intensity, and range. */
  addPointLight(
    position?: [number, number, number],
    color?: [number, number, number],
    intensity?: number,
    range?: number
  ): D3Light;
  /** Adds a spot light from an options object. */
  addSpotLight(options?: D3LightOptions): D3Light;
  /** Adds a spot light from position, direction, color, intensity, range, and cone angles. */
  addSpotLight(
    position?: [number, number, number],
    direction?: [number, number, number],
    color?: [number, number, number],
    intensity?: number,
    range?: number,
    innerAngle?: number,
    outerAngle?: number
  ): D3Light;
  /** Removes a light by instance or numeric id; returns `true` when removed. */
  removeLight(lightOrId: number | D3Light): boolean;
  /** Removes all custom lights. */
  clearLights(): void;
  /** Restores the default studio lighting preset. */
  resetLights(): void;
  /** Returns the active list of lights (or the default key light). */
  getLights(): D3Light[];
  /** Sets hemisphere ambient colors from sky and optional ground arrays. */
  setAmbientLight(sky: number[], ground?: number[]): this;
  /** Sets hemisphere ambient colors from individual sky components. */
  setAmbientLight(skyR: number, skyG: number, skyB: number): this;
  /** Sets hemisphere ambient colors from sky and ground components. */
  setAmbientLight(
    skyR: number,
    skyG: number,
    skyB: number,
    groundR: number,
    groundG: number,
    groundB: number
  ): this;
  /** Configures fog from an options object. */
  setFog(config?: D3FogOptions): this;
  /** Configures fog with an RGB color and optional start/end distances. */
  setFog(color: [number, number, number], start?: number, end?: number): this;
  /** Configures fog with explicit RGB and start/end distances. */
  setFog(r: number, g: number, b: number, start: number, end: number): this;
  /** Configures fog with start/end distances only. */
  setFog(start: number, end?: number): this;
  /** Disables fog. */
  clearFog(): void;
  /** Uploads lights, ambient terms, and fog uniforms to a shader. */
  applyToShader(shader: Shader | null): void;
}

/** Color input accepted by skybox gradient options. */
export type D3Color3 = [number, number, number] | { r: number; g: number; b: number };

/** Options accepted by `pass.skybox()` for procedural or cubemap skies. */
export interface D3SkyboxOptions {
  /** Cubemap texture used for the sky, when available. */
  cubemap?: Texture | null;
  /** Alias for `cubemap`. */
  cube?: Texture | null;
  /** Zenith (top) gradient color. */
  zenith?: D3Color3;
  /** Horizon gradient color. */
  horizon?: D3Color3;
  /** Ground (bottom) gradient color. */
  ground?: D3Color3;
  /** Sun direction used for procedural sun bloom. */
  sunDir?: D3Color3;
  /** Sun RGB color used for procedural sun bloom. */
  sunColor?: D3Color3;
}

/** Options accepted by `pass.billboard()`. */
export interface D3BillboardOptions {
  /** Use spherical (camera-facing) billboarding when `true`; cylindrical otherwise. */
  spherical?: boolean;
  /** Optional alpha cutoff for the billboard texture. */
  alphaCutoff?: number;
}

/** A render target wrapper or canvas accepted by render passes. */
export interface D3RenderTarget {
  /** Canvas to render into. */
  canvas: Canvas;
  /** Whether to attach a depth buffer (default `true`). */
  depth?: boolean;
}

/** Options accepted by `pass.begin()`, `love.d3.render()`, and `beginPass()`. */
export interface D3RenderPassOptions {
  /** Optional render target canvas (or `{ canvas, depth }` wrapper). */
  target?: Canvas | D3RenderTarget | null;
  /** Clear the depth buffer on begin (default `true`). */
  clearDepth?: boolean;
  /** Clear color, or `false` to skip color clearing. */
  clearColor?: D3RGBA | false;
  /** Apply ACES filmic tonemapping in built-in shaders (default `true`). */
  tonemap?: boolean;
  /** Override the horizontal/vertical flip for render targets (default automatic). */
  flipY?: boolean;
  /** Shadow map sampled by PBR shaders during this pass. */
  shadowMap?: D3ShadowMap | null;
}

/**
 * Immediate-mode 3D rendering pass with a transform stack and LÖVE state
 * management. Every draw call resolves its own material/shader and uploads
 * model, view-projection, normal, lighting, and fog uniforms.
 */
export declare class D3Pass {
  /** Owning love instance. */
  readonly love: unknown;
  /** Shader cache shared with the 3D module. */
  readonly shaders: D3ShaderCache;
  /** Cached primitive mesh library. */
  readonly meshes: D3PrimitiveMeshCache;
  /** Light manager applied to each draw call. */
  lights: D3LightManager;

  /** Creates a pass bound to a love instance with optional shared helpers. */
  constructor(
    love: unknown,
    shaders?: D3ShaderCache,
    meshes?: D3PrimitiveMeshCache,
    lights?: D3LightManager
  );
  /** Returns `true` while this pass is between `begin()` and `end()`. */
  isActive(): boolean;
  /** Begins the pass, pushes LÖVE state, clears buffers, and configures 3D render state. */
  begin(camera: D3Camera, options?: D3RenderPassOptions): this;
  /** Ends the pass and restores LÖVE state. */
  end(): this;
  /** Releases grid meshes owned by this pass. */
  dispose(): void;
  /** Pushes a copy of the current transform onto the transform stack. */
  push(): this;
  /** Pops the current transform from the transform stack. */
  pop(): this;
  /** Resets the top transform to identity. */
  origin(): this;
  /** Translates the top transform. */
  translate(x: number, y: number, z?: number): this;
  /** Rotates the top transform by an angle/axis or quaternion. */
  rotate(angleOrQuat: number | D3Quat, ax?: number, ay?: number, az?: number): this;
  /** Scales the top transform. */
  scale(sx: number, sy?: number, sz?: number): this;
  /** Post-multiplies the top transform by a matrix. */
  transform(mat: D3Mat4): this;
  /** Returns a copy of the current top transform. */
  getTransform(): D3Mat4;
  /** Sets the current draw color from an RGBA tuple. */
  setColor(color: D3RGBA): this;
  /** Sets the current draw color from components. */
  setColor(r: number, g?: number, b?: number, a?: number): this;
  /** Returns the current draw color as `[r, g, b, a]`. */
  getColor(): [number, number, number, number];
  /** Sets the active material (or resets to the default material when `null`). */
  setMaterial(mat: D3Material | null): this;
  /** Returns the active material. */
  getMaterial(): D3Material;
  /** Overrides the texture used by subsequent draw calls (`null` clears the override). */
  setTexture(img: Texture | null): this;
  /** Overrides the shader used by subsequent draw calls (`null` clears the override). */
  setShader(shader: Shader | null): this;
  /** Sets or clears the shadow map applied to subsequent draw calls. */
  setShadowMap(shadowMap: D3ShadowMap | null): this;
  /** Enables or disables wireframe rendering. */
  setWireframe(enabled: boolean): this;
  /** Sets the mesh face culling mode. */
  setCullMode(mode: D3CullMode): this;
  /** Sets the depth comparison function and depth write flag. */
  setDepthMode(compare: CompareMode, write?: boolean): this;
  /** Replaces the current view matrix from a position and optional orientation. */
  setViewPose(
    x: number,
    y: number,
    z: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  /** Overrides the projection matrix (or restores the camera projection when `null`). */
  setProjection(mat: D3Mat4 | null): this;
  /** Draws the cached unit box with optional size, height/depth, and rotation. */
  box(
    x?: number,
    y?: number,
    z?: number,
    w?: number,
    h?: number,
    d?: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  /** Draws a cube with uniform size and optional rotation. */
  cube(
    x?: number,
    y?: number,
    z?: number,
    size?: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  /** Draws a sphere at the given position and radius. */
  sphere(x?: number, y?: number, z?: number, radius?: number): this;
  /** Draws a horizontal ground plane with optional rotation. */
  plane(
    x?: number,
    y?: number,
    z?: number,
    w?: number,
    d?: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  /** Draws a cylinder with optional rotation. */
  cylinder(
    x?: number,
    y?: number,
    z?: number,
    radius?: number,
    height?: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  /** Draws a capsule with optional rotation. */
  capsule(
    x?: number,
    y?: number,
    z?: number,
    radius?: number,
    length?: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  /** Draws a cone with optional rotation. */
  cone(
    x?: number,
    y?: number,
    z?: number,
    radius?: number,
    height?: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  /** Draws a torus with optional rotation. */
  torus(
    x?: number,
    y?: number,
    z?: number,
    radius?: number,
    tube?: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  /** Draws a camera-facing or cylindrical billboard quad textured with an image. */
  billboard(
    texture: Texture | null,
    x: number,
    y: number,
    z: number,
    w?: number,
    h?: number,
    options?: D3BillboardOptions
  ): this;
  /** Draws a textured quad sprite with optional rotation. */
  sprite(
    texture: Texture | null,
    x: number,
    y: number,
    z: number,
    w?: number,
    h?: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  /** Draws a procedural gradient skybox or a cubemap sky. */
  skybox(skyOrOptions?: Texture | D3SkyboxOptions | null): this;
  /** Draws a reference grid on the XZ plane at height `y`. */
  grid(size?: number, divisions?: number, y?: number): this;
  /** Draws a LÖVE Mesh with the current material and optional transform. */
  mesh(
    loveMesh: Mesh,
    x?: number,
    y?: number,
    z?: number,
    sx?: number,
    sy?: number,
    sz?: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  /** Draws a mesh using the pass transform conventions. */
  draw(
    drawable: Mesh,
    x?: number,
    y?: number,
    z?: number,
    sx?: number,
    sy?: number,
    sz?: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  /** Draws a texture as a sprite/billboard quad. */
  draw(
    drawable: Texture,
    x?: number,
    y?: number,
    z?: number,
    w?: number,
    h?: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  /** Draws a loaded model including its hierarchy, materials, and skinning. */
  draw(
    drawable: D3Model,
    x?: number,
    y?: number,
    z?: number,
    sx?: number,
    sy?: number,
    sz?: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): this;
  /** Draws a custom drawable (object with `draw`, `render`, or `parts`). */
  draw(drawable: unknown, x?: number, y?: number, z?: number, ...rest: unknown[]): this;
}

// ---------------------------------------------------------------------------
// Shaders & primitive geometry
// ---------------------------------------------------------------------------

/** Identifies a built-in 3D shader in the shader cache. */
export type D3ShaderKind = "pbr" | "unlit" | "skybox";

/** Lazily compiles and caches the built-in PBR, unlit, and skybox shaders. */
export declare class D3ShaderCache {
  /** Creates a shader cache bound to a love instance. */
  constructor(love: unknown);
  /** Returns (and lazily compiles) the PBR shader. */
  getPBR(): Shader;
  /** Returns (and lazily compiles) the unlit shader. */
  getUnlit(): Shader;
  /** Returns (and lazily compiles) the skybox shader. */
  getSkybox(): Shader;
  /** Returns the built-in shader for the given kind. */
  get(kind: D3ShaderKind): Shader;
  /** Releases all cached shaders. */
  dispose(): void;
}

/** Vertex attribute format descriptor used by 3D LÖVE meshes. */
export type D3VertexFormat = Array<[string, string, number]>;

/** Interleaved vertex/index buffers produced by the primitive generators. */
export interface D3GeometryData {
  /** 8 floats per vertex: position (3), texcoord (2), normal (3). */
  vertices: Float32Array;
  /** 0-based triangle index list. */
  indices: Uint32Array;
  /** Number of vertices in `vertices`. */
  vertexCount: number;
}

/** Names of the built-in procedural primitive meshes. */
export type D3PrimitiveKind =
  | "box"
  | "sphere"
  | "plane"
  | "quad"
  | "cylinder"
  | "cone"
  | "capsule"
  | "torus"
  | "skybox";

/** Caches LÖVE meshes created from built-in procedural primitives. */
export declare class D3PrimitiveMeshCache {
  /** Creates a primitive mesh cache bound to a love instance. */
  constructor(love?: unknown, usage?: VertexUsage);
  /** Returns (creating on first use) the cached LÖVE mesh for a primitive kind. */
  get(kind: D3PrimitiveKind, love?: unknown): Mesh;
  /** Releases all cached meshes. */
  dispose(): void;
}

/** A vertex row accepted by `newMesh`: flat numbers, or per-vertex component tuples. */
export type D3VertexRow = readonly number[] | ArrayBufferView;

/** Vertex data accepted by `newMesh` in flat or row form. */
export type D3MeshVerticesInput =
  | Float32Array
  | ArrayBufferView
  | ReadonlyArray<number>
  | ReadonlyArray<D3VertexRow>;

/** Index data accepted by `newMesh`. */
export type D3IndicesInput = ReadonlyArray<number> | ArrayBufferView;

/** A geometry-like object accepted by `newMesh` and physics collider factories. */
export interface D3GeometryLike {
  /** Vertex data in any supported layout. */
  vertices: D3MeshVerticesInput;
  /** Optional triangle indices (0-based or LÖVE-style 1-based). */
  indices?: D3IndicesInput;
}

// ---------------------------------------------------------------------------
// Models & animation
// ---------------------------------------------------------------------------

/** A single parsed primitive inside a mesh. */
export interface D3ParsedPrimitive {
  /** Interleaved 8-float vertex data (position, uv, normal). */
  vertices: Float32Array;
  /** Optional 4-joint indices per vertex. */
  joints: Float32Array | null;
  /** Optional 4-joint weights per vertex. */
  weights: Float32Array | null;
  /** Triangle indices. */
  indices: Uint32Array;
  /** Index into the model's material list, or `-1` for default. */
  materialIndex: number;
  /** Local-space bounding box minimum. */
  min: [number, number, number];
  /** Local-space bounding box maximum. */
  max: [number, number, number];
}

/** A parsed mesh containing one or more primitives. */
export interface D3ParsedMesh {
  /** Mesh name. */
  name: string;
  /** Primitives belonging to this mesh. */
  primitives: D3ParsedPrimitive[];
}

/** A parsed PBR material description. */
export interface D3ParsedMaterial {
  /** Material name. */
  name: string;
  /** Base RGBA color. */
  baseColor: [number, number, number, number];
  /** Metalness factor. */
  metallic: number;
  /** Surface roughness. */
  roughness: number;
  /** Emissive RGB color. */
  emissive: [number, number, number];
  /** Alpha test cutoff. */
  alphaCutoff: number;
  /** Whether the material is double-sided. */
  doubleSided: boolean;
  /** Whether the material is unlit. */
  unlit: boolean;
  /** Index into the texture list for base color, or `-1`. */
  baseColorTextureIndex: number;
  /** Index into the texture list for normal maps, or `-1`. */
  normalTextureIndex: number;
  /** Index into the texture list for metallic/roughness maps, or `-1`. */
  metallicRoughnessTextureIndex: number;
  /** Index into the texture list for emissive maps, or `-1`. */
  emissiveTextureIndex: number;
  /** Index into the texture list for ambient occlusion maps, or `-1`. */
  aoTextureIndex: number;
}

/** A parsed texture entry from a model file. */
export interface D3ParsedTexture {
  /** Texture name. */
  name: string;
  /** Optional external or data URI. */
  uri?: string | null;
  /** Optional MIME type for embedded data. */
  mimeType?: string | null;
  /** Optional embedded image bytes. */
  data?: Uint8Array | ArrayBufferView | null;
}

/** A parsed scene-graph node. */
export interface D3ParsedNode {
  /** Node name. */
  name: string;
  /** Parent node index, or `-1` for a root node. */
  parent: number;
  /** Child node indices. */
  children: number[];
  /** Mesh index attached to this node, or `-1`. */
  meshIndex: number;
  /** Skin index attached to this node, or `-1`. */
  skinIndex: number;
  /** Local translation. */
  translation: [number, number, number];
  /** Local rotation quaternion `[x, y, z, w]`. */
  rotation: [number, number, number, number];
  /** Local scale. */
  scale: [number, number, number];
  /** Optional 4x4 local matrix override. */
  matrix: Float32Array | number[] | null;
}

/** A parsed skin connecting joint nodes to inverse bind matrices. */
export interface D3ParsedSkin {
  /** Skin name. */
  name: string;
  /** Node indices for each joint. */
  joints: number[];
  /** Inverse bind matrices, 16 floats per joint. */
  inverseBindMatrices: Float32Array;
}

/** A parsed animation channel targeting a node property. */
export interface D3ParsedAnimChannel {
  /** Target node index. */
  targetNode: number;
  /** Animated property. */
  path: "translation" | "rotation" | "scale";
  /** Keyframe interpolation mode. */
  interpolation: "linear" | "step" | "cubicspline";
  /** Keyframe timestamps in seconds. */
  times: Float32Array;
  /** Keyframe values (3 or 4 components per key). */
  values: Float32Array;
}

/** A parsed animation clip. */
export interface D3ParsedAnimation {
  /** Animation name. */
  name: string;
  /** Clip duration in seconds. */
  duration: number;
  /** Channels driving node properties. */
  channels: D3ParsedAnimChannel[];
}

/** Pre-parsed model data accepted by `newModel`/`Model` options. */
export interface D3ParsedModelData {
  /** Parsed meshes. */
  meshes: D3ParsedMesh[];
  /** Parsed materials. */
  materials: D3ParsedMaterial[];
  /** Parsed textures. */
  textures: D3ParsedTexture[];
  /** Parsed scene nodes. */
  nodes: D3ParsedNode[];
  /** Indices of root nodes. */
  rootNodes: number[];
  /** Parsed skins. */
  skins: D3ParsedSkin[];
  /** Parsed animations. */
  animations: D3ParsedAnimation[];
  /** Overall model bounding box. */
  bounds: { min: [number, number, number]; max: [number, number, number] };
}

/** Options accepted by `model.playAnimation()`. */
export interface D3PlayAnimationOptions {
  /** Loop the animation when it reaches the end (default `true`). */
  loop?: boolean;
  /** Playback speed multiplier (default `1`). */
  speed?: number;
  /** Initial playback time in seconds (default `0`). */
  time?: number;
}

/** Options accepted by `love.d3.newModel()` and the {@link D3Model} constructor. */
export interface D3ModelOptions {
  /** Base directory used to resolve relative texture URIs. */
  baseDir?: string;
  /** Pre-parsed model data to bypass the native parser. */
  parseData?: D3ParsedModelData;
}

/** Local transform of a model node. */
export interface D3NodeTransform {
  /** Local position. */
  position: D3Vec3;
  /** Local rotation. */
  rotation: D3Quat;
  /** Local scale. */
  scale: D3Vec3;
}

/** A model-space bounding box. */
export interface D3BoundingBox {
  /** Minimum corner. */
  min: D3Vec3;
  /** Maximum corner. */
  max: D3Vec3;
}

/** A primitive ready to be drawn from a model draw call. */
export interface D3ModelDrawPrimitive {
  /** LÖVE mesh for this primitive. */
  mesh: Mesh;
  /** Material assigned to this primitive. */
  material: D3Material;
  /** Skin index, or `-1` when not skinned. */
  skinIndex: number;
  /** Whether GPU skinning is active for this primitive. */
  isSkinned: boolean;
}

/** A single draw call emitted by {@link D3Model.getDrawCalls}. */
export interface D3ModelDrawCall {
  /** World transform of the node owning the primitive. */
  worldMatrix: D3Mat4;
  /** Primitive mesh and material to draw. */
  primitive: D3ModelDrawPrimitive;
  /** Joint matrices when skinned, otherwise `null`. */
  jointMatrices: Float32Array | null;
}

/**
 * A loaded 3D model with a node hierarchy, materials, GPU meshes, skeletal
 * skinning, and keyframe animation playback.
 */
export declare class D3Model {
  /** Owning love instance. */
  readonly love: unknown;

  /** Creates a model from a file path, bytes, or pre-parsed data. */
  constructor(
    love: unknown,
    source: string | Uint8Array | ArrayBuffer | ArrayBufferView,
    options?: D3ModelOptions
  );
  /** Returns the number of nodes in the model hierarchy. */
  getNodeCount(): number;
  /** Returns a node's name by index (empty string if out of range). */
  getNodeName(index: number): string;
  /** Returns a node index by exact or case-insensitive name, or `-1`. */
  getNodeIndex(name: string): number;
  /** Returns a copy of a node's local transform; throws if the node is missing. */
  getNodeTransform(nameOrIdx: string | number): D3NodeTransform;
  /** Sets a node's local transform components; invalidates cached transforms. */
  setNodeTransform(
    nameOrIdx: string | number,
    position?: [number, number, number] | D3Vec3,
    rotation?: [number, number, number, number] | D3Quat,
    scale?: [number, number, number] | D3Vec3
  ): this;
  /** Restores every node to its rest-pose transform. */
  resetNodeTransforms(): this;
  /** Returns a copy of the model-space bounding box. */
  getBoundingBox(): D3BoundingBox;
  /** Returns a copy of the model's material list. */
  getMaterials(): D3Material[];
  /** Returns the number of animation clips. */
  getAnimationCount(): number;
  /** Returns all animation clip names. */
  getAnimationNames(): string[];
  /** Returns the duration of an animation by name or index (0 if missing). */
  getAnimationDuration(nameOrIdx: string | number): number;
  /** Starts (or switches to) an animation clip with optional loop/speed/time. */
  playAnimation(nameOrIdx: string | number, opts?: D3PlayAnimationOptions): this;
  /** Stops playback without resetting the current animation time. */
  stopAnimation(): this;
  /** Seeks the current animation to a specific time and applies it. */
  setAnimationTime(time: number): this;
  /** Returns the current animation time in seconds. */
  getAnimationTime(): number;
  /** Returns `true` while an animation is playing. */
  isPlayingAnimation(): boolean;
  /** Advances animation playback and updates node/skin transforms. */
  update(dt: number): this;
  /** Returns the flattened joint matrices for a skin, or `null` when missing. */
  getSkinJointMatrices(skinIndex: number): Float32Array | null;
  /** Returns all draw calls with resolved world transforms and skin matrices. */
  getDrawCalls(): D3ModelDrawCall[];
  /** Releases all GPU meshes and textures owned by the model. */
  dispose(): void;
}

// ---------------------------------------------------------------------------
// Shadows
// ---------------------------------------------------------------------------

/** Options accepted by the {@link D3ShadowMap} constructor. */
export interface D3ShadowMapOptions {
  /** Depth map resolution in pixels (default `1024`). */
  resolution?: number;
  /** Orthographic light frustum size in world units (default `20`). */
  size?: number;
  /** Light-space near clip distance (default `0.5`). */
  near?: number;
  /** Light-space far clip distance (default `80`). */
  far?: number;
  /** Depth comparison bias (default `0.0025`). */
  bias?: number;
  /** Normal-offset bias (default `0.02`). */
  normalBias?: number;
  /** Center of the shadow-casting region (default `[0, 0, 0]`). */
  center?: [number, number, number];
  /** Cull mode used while rendering casters (default `"front"`). */
  cullMode?: D3CullMode;
}

/** Per-render helper handed to the `drawCasters` callback of `ShadowMap.render()`. */
export declare class D3ShadowPassHelper {
  /** Owning love instance. */
  readonly love: unknown;
  /** Shadow map currently being rendered. */
  readonly shadowMap: D3ShadowMap;

  /** Creates a shadow pass helper for one render invocation. */
  constructor(
    love: unknown,
    shadowMap: D3ShadowMap,
    shader: Shader,
    meshes: D3PrimitiveMeshCache
  );
  /** Draws a LÖVE mesh with an optional model matrix and joint matrices. */
  drawMesh(
    loveMesh: Mesh,
    modelMat4: D3Mat4,
    jointMatrices?: Float32Array | number[] | null
  ): void;
  /** Draws every primitive of a model, optionally pre-multiplied by a matrix. */
  drawModel(model: D3Model, modelMat4?: D3Mat4): void;
  /** Draws a box caster, optionally rotated by quaternion components or instance. */
  box(
    x?: number,
    y?: number,
    z?: number,
    w?: number,
    h?: number,
    d?: number,
    qx?: number | D3Quat,
    qy?: number,
    qz?: number,
    qw?: number
  ): void;
  /** Draws a sphere caster at the given position and radius. */
  sphere(x?: number, y?: number, z?: number, radius?: number): void;
}

/**
 * Orthographic directional shadow map with depth-only rendering and LÖVE
 * state save/restore. GPU resources are allocated lazily on first use.
 */
export declare class D3ShadowMap {
  /** Owning love instance. */
  readonly love: unknown;
  /** Depth map resolution in pixels. */
  resolution: number;
  /** Orthographic light frustum size in world units. */
  size: number;
  /** Light-space near clip distance. */
  near: number;
  /** Light-space far clip distance. */
  far: number;
  /** Depth comparison bias. */
  bias: number;
  /** Normal-offset bias. */
  normalBias: number;
  /** Center of the shadow-casting region. */
  center: [number, number, number];
  /** Cull mode used while rendering casters. */
  cullMode: D3CullMode;

  /** Creates a shadow map bound to a love instance with optional settings. */
  constructor(love: unknown, opts?: D3ShadowMapOptions, meshes?: D3PrimitiveMeshCache);
  /** Sets the center of the shadow-casting region. */
  setCenter(x: number, y: number, z: number): this;
  /** Sets the orthographic light frustum size. */
  setSize(size: number): this;
  /** Sets the depth bias and optional normal-offset bias. */
  setBias(bias: number, normalBias?: number): this;
  /** Returns (creating on first use) the readable depth Canvas. */
  getDepthCanvas(): Canvas;
  /** Returns the current light view-projection matrix. */
  getLightViewProj(): D3Mat4;
  /** Recomputes the light view-projection matrix from a light travel direction. */
  computeLightMatrix(lightDir: [number, number, number]): D3Mat4;
  /** Renders shadow casters into the depth map using the given light direction. */
  render(
    lightDir: [number, number, number],
    drawCasters: (shadowPass: D3ShadowPassHelper) => void
  ): void;
  /** Uploads shadow sampling uniforms and the depth map to a shader. */
  applyToShader(shader: Shader | null): void;
  /** Disables shadow sampling on a shader. */
  disableOnShader(shader: Shader | null): void;
  /** Releases the depth canvas, shader, and owned primitive meshes. */
  dispose(): void;
}

// ---------------------------------------------------------------------------
// 3D physics
// ---------------------------------------------------------------------------

/** Motion type of a 3D rigid body. */
export type D3MotionType = "dynamic" | "kinematic" | "static";

/** Collision shape types supported by 3D physics colliders. */
export type D3ColliderShapeType =
  | "box"
  | "sphere"
  | "capsule"
  | "cylinder"
  | "convex"
  | "mesh";

/** Joint constraint types supported by 3D physics worlds. */
export type D3JointType = "weld" | "ball" | "hinge" | "slider" | "distance" | "cone";

/** A 3D vector input accepted by physics APIs. */
export type D3Vec3Input = D3Vec3 | [number, number, number] | { x: number; y: number; z: number };

/** A quaternion input accepted by physics APIs. */
export type D3QuatInput =
  | D3Quat
  | [number, number, number, number]
  | { x: number; y: number; z: number; w: number };

/** A tag name or list of tag names used to filter physics queries and collisions. */
export type D3TagFilter = string | string[];

/** Options accepted by `physics.newWorld()` and {@link D3World}. */
export interface D3WorldOptions {
  /** Gravity vector (default determined by native physics backend, typically `[0, -9.81, 0]`). */
  gravity?: [number, number, number] | D3Vec3;
  /** Whether bodies are allowed to sleep (default `true`). */
  allowSleep?: boolean;
  /** Initial collision tag names to register (tag `"default"` always exists). */
  tags?: string[];
  /** Maximum number of bodies supported by the world. */
  maxBodies?: number;
}

/** Options accepted when creating a 3D physics collider. */
export interface D3ColliderOptions {
  /** Explicit motion type; overrides `isStatic`/`isKinematic`. */
  motionType?: D3MotionType;
  /** Shorthand for `motionType: "static"`. */
  isStatic?: boolean;
  /** Shorthand for `motionType: "kinematic"`. */
  isKinematic?: boolean;
  /** When `true`, the collider detects overlaps but does not physically collide. */
  isSensor?: boolean;
  /** Surface friction coefficient. */
  friction?: number;
  /** Bounciness/restitution coefficient. */
  restitution?: number;
  /** Explicit body mass (computed from shape when omitted). */
  mass?: number;
  /** Linear velocity damping factor. */
  linearDamping?: number;
  /** Angular velocity damping factor. */
  angularDamping?: number;
  /** Gravity scale factor applied to this body. */
  gravityFactor?: number;
  /** Alias for `gravityFactor`. */
  gravityScale?: number;
  /** Whether the body may sleep. */
  allowSleeping?: boolean;
  /** Alias for `allowSleeping`. */
  allowSleep?: boolean;
  /** Collision tag name (auto-registered up to the world tag limit). */
  tag?: string;
  /** Arbitrary user data stored on the collider instance. */
  userData?: unknown;
}

/** Optional parameters common to 3D joint factories. */
export interface D3JointOptions {
  /** Anchor point on collider A. */
  anchorA?: D3Vec3Input;
  /** Anchor point on collider B. */
  anchorB?: D3Vec3Input;
  /** Joint axis (normalized internally). */
  axis?: D3Vec3Input;
  /** Lower angular/linear limit. */
  minLimit?: number;
  /** Upper angular/linear limit. */
  maxLimit?: number;
  /** Minimum distance for distance joints. */
  minDistance?: number;
  /** Maximum distance for distance joints. */
  maxDistance?: number;
  /** Half cone angle in radians for cone joints. */
  halfConeAngle?: number;
}

/** A collider's world pose. */
export interface D3Pose {
  /** World position. */
  position: D3Vec3;
  /** World orientation. */
  orientation: D3Quat;
}

/** A raycast hit reported by a 3D physics world. */
export interface D3RaycastHit {
  /** Collider that was hit. */
  collider: D3Collider;
  /** Hit point in world space. */
  point: D3Vec3;
  /** Surface normal at the hit point. */
  normal: D3Vec3;
  /** Distance from the ray origin to the hit point. */
  distance: number;
  /** Normalized ray fraction in `[0, 1]`. */
  fraction: number;
}

/** Contact information passed to physics contact callbacks. */
export interface D3ContactInfo {
  /** Contact normal. */
  normal: D3Vec3;
  /** Contact position in world space. */
  position: D3Vec3;
  /** Penetration depth. */
  depth: number;
}

/** Callback invoked for physics contact events. */
export interface D3ContactCallback {
  (colliderA: D3Collider, colliderB: D3Collider, contact: D3ContactInfo): void;
}

/** Contact event callbacks configured on a 3D physics world. */
export interface D3WorldCallbacks {
  /** Called when two colliders begin touching. */
  enter?: D3ContactCallback | null;
  /** Called while two colliders remain in contact. */
  stay?: D3ContactCallback | null;
  /** Called when two colliders stop touching. */
  exit?: D3ContactCallback | null;
}

/** A 3D rigid body / collision shape belonging to a {@link D3World}. */
export declare class D3Collider {
  /** Numeric body id assigned by the physics world. */
  readonly id: number;
  /** World that owns this collider. */
  readonly world: D3World;
  /** Shape type used to create this collider. */
  readonly shapeType: D3ColliderShapeType;

  /** Creates a collider wrapper (normally done by `D3World` factories). */
  constructor(world: D3World, id: number, shapeType: D3ColliderShapeType, userData?: unknown);
  /** Returns `true` if this collider or its world has been destroyed. */
  isDestroyed(): boolean;
  /** Removes this collider (and attached joints) from its world. */
  destroy(): void;
  /** Returns a copy of the current world position. */
  getPosition(): D3Vec3;
  /** Sets the world position from components. */
  setPosition(x: number, y: number, z: number): this;
  /** Sets the world position from a vector or tuple. */
  setPosition(v: D3Vec3 | [number, number, number]): this;
  /** Returns a copy of the current world orientation. */
  getOrientation(): D3Quat;
  /** Sets the world orientation from quaternion components. */
  setOrientation(qx: number, qy: number, qz: number, qw: number): this;
  /** Sets the world orientation from a quaternion or tuple. */
  setOrientation(q: D3Quat | [number, number, number, number]): this;
  /** Returns the current position and orientation. */
  getPose(): D3Pose;
  /** Sets position and orientation from separate inputs. */
  setPose(pos: D3Vec3Input, quat: D3QuatInput): this;
  /** Sets position and orientation from a pose object. */
  setPose(pose: { position: D3Vec3Input; orientation?: D3QuatInput }): this;
  /** Returns a model matrix composed from the body's pose with unit scale. */
  getTransform(): D3Mat4;
  /** Returns a copy of the linear velocity. */
  getLinearVelocity(): D3Vec3;
  /** Sets the linear velocity from components. */
  setLinearVelocity(vx: number, vy: number, vz: number): this;
  /** Sets the linear velocity from a vector or tuple. */
  setLinearVelocity(v: D3Vec3 | [number, number, number]): this;
  /** Returns a copy of the angular velocity. */
  getAngularVelocity(): D3Vec3;
  /** Sets the angular velocity from components. */
  setAngularVelocity(wx: number, wy: number, wz: number): this;
  /** Sets the angular velocity from a vector or tuple. */
  setAngularVelocity(w: D3Vec3 | [number, number, number]): this;
  /** Applies a force, optionally at a world-space point. */
  applyForce(
    fx: number,
    fy: number,
    fz: number,
    px?: number,
    py?: number,
    pz?: number
  ): this;
  /** Applies an impulse, optionally at a world-space point. */
  applyImpulse(
    ix: number,
    iy: number,
    iz: number,
    px?: number,
    py?: number,
    pz?: number
  ): this;
  /** Applies a torque. */
  applyTorque(tx: number, ty: number, tz: number): this;
  /** Applies an angular impulse. */
  applyAngularImpulse(ix: number, iy: number, iz: number): this;
  /** Returns the body's motion type. */
  getMotionType(): D3MotionType;
  /** Sets the body's motion type. */
  setMotionType(type: D3MotionType): this;
  /** Returns `true` if the body is kinematic. */
  isKinematic(): boolean;
  /** Enables/disables kinematic motion. */
  setKinematic(enabled: boolean): this;
  /** Returns `true` if the body is static. */
  isStatic(): boolean;
  /** Enables/disables static motion. */
  setStatic(enabled: boolean): this;
  /** Returns `true` if the collider is a sensor. */
  isSensor(): boolean;
  /** Enables/disables sensor behavior. */
  setSensor(isSensor: boolean): this;
  /** Returns the friction coefficient. */
  getFriction(): number;
  /** Sets the friction coefficient. */
  setFriction(friction: number): this;
  /** Returns the restitution coefficient. */
  getRestitution(): number;
  /** Sets the restitution coefficient. */
  setRestitution(restitution: number): this;
  /** Returns the body mass. */
  getMass(): number;
  /** Sets the body mass. */
  setMass(mass: number): this;
  /** Returns the gravity scale factor. */
  getGravityScale(): number;
  /** Sets the gravity scale factor. */
  setGravityScale(scale: number): this;
  /** Returns the linear damping factor. */
  getLinearDamping(): number;
  /** Sets the linear damping factor. */
  setLinearDamping(damping: number): this;
  /** Returns the angular damping factor. */
  getAngularDamping(): number;
  /** Sets the angular damping factor. */
  setAngularDamping(damping: number): this;
  /** Returns `true` if the body is awake. */
  isAwake(): boolean;
  /** Wakes or puts the body to sleep. */
  setAwake(awake: boolean): this;
  /** Returns the collider's collision tag name. */
  getTag(): string;
  /** Sets the collider's collision tag name (auto-registering it). */
  setTag(tagName: string): this;
  /** Returns the arbitrary user data attached to this collider. */
  getUserData<T = unknown>(): T;
  /** Sets arbitrary user data on this collider. */
  setUserData(data: unknown): this;
}

/** A constraint connecting two colliders in a {@link D3World}. */
export declare class D3Joint {
  /** Numeric joint id assigned by the physics world. */
  readonly id: number;
  /** Joint constraint type. */
  readonly type: D3JointType;
  /** First connected collider. */
  readonly colliderA: D3Collider;
  /** Second connected collider. */
  readonly colliderB: D3Collider;
  /** World that owns this joint. */
  readonly world: D3World;

  /** Creates a joint wrapper (normally done by `D3World` factories). */
  constructor(
    world: D3World,
    id: number,
    type: D3JointType,
    colliderA: D3Collider,
    colliderB: D3Collider
  );
  /** Returns `true` if this joint or its world has been destroyed. */
  isDestroyed(): boolean;
  /** Removes this joint from its world. */
  destroy(): void;
}

/** A 3D physics world containing colliders, joints, tags, and contact events. */
export declare class D3World {
  /** Owning love instance. */
  readonly love: unknown;
  /** Contact callback fired when two colliders begin touching. */
  onEnter: D3ContactCallback | null;
  /** Contact callback fired while two colliders remain touching. */
  onStay: D3ContactCallback | null;
  /** Contact callback fired when two colliders stop touching. */
  onExit: D3ContactCallback | null;

  /** Creates a physics world (lazily opening the native `_d3physics` module). */
  constructor(love: unknown, opts?: D3WorldOptions);
  /** Assigns contact callbacks, leaving omitted keys unchanged. */
  setCallbacks(callbacks: D3WorldCallbacks): this;
  /** Advances the simulation by `dt` seconds and dispatches contact events. */
  update(dt: number, collisionSteps?: number): this;
  /** Returns a copy of the world gravity vector. */
  getGravity(): D3Vec3;
  /** Sets gravity from components. */
  setGravity(x: number, y: number, z: number): this;
  /** Sets gravity from a vector or tuple. */
  setGravity(v: D3Vec3 | [number, number, number]): this;
  /** Disables collisions between two tag groups. */
  disableCollisionBetween(tagA: string, tagB: string): this;
  /** Enables collisions between two tag groups. */
  enableCollisionBetween(tagA: string, tagB: string): this;
  /** Returns whether collisions between two tag groups are enabled. */
  isCollisionEnabledBetween(tagA: string, tagB: string): boolean;
  /** Creates a box collider using full width/height/depth dimensions. */
  newBoxCollider(
    x: number,
    y: number,
    z: number,
    width?: number,
    height?: number,
    depth?: number,
    opts?: D3ColliderOptions
  ): D3Collider;
  /** Creates a sphere collider. */
  newSphereCollider(
    x: number,
    y: number,
    z: number,
    radius?: number,
    opts?: D3ColliderOptions
  ): D3Collider;
  /** Creates a capsule collider using a total length. */
  newCapsuleCollider(
    x: number,
    y: number,
    z: number,
    radius?: number,
    length?: number,
    opts?: D3ColliderOptions
  ): D3Collider;
  /** Creates a cylinder collider using a total length. */
  newCylinderCollider(
    x: number,
    y: number,
    z: number,
    radius?: number,
    length?: number,
    opts?: D3ColliderOptions
  ): D3Collider;
  /** Creates a convex hull collider from points or a geometry object. */
  newConvexCollider(
    x: number,
    y: number,
    z: number,
    pointsOrGeometry: Float32Array | number[] | { vertices: Float32Array } | D3GeometryLike,
    opts?: D3ColliderOptions
  ): D3Collider;
  /** Creates a triangle-mesh collider from vertices/geometry and triangle indices. */
  newMeshCollider(
    verticesOrGeom:
      | Float32Array
      | number[]
      | { vertices: Float32Array; indices?: Uint32Array }
      | D3GeometryLike,
    indicesOrOpts?: Uint32Array | number[] | D3ColliderOptions,
    opts?: D3ColliderOptions
  ): D3Collider;
  /** Creates a weld joint locking two colliders together. */
  newWeldJoint(a: D3Collider, b: D3Collider, opts?: D3JointOptions): D3Joint;
  /** Creates a ball joint with an optional shared anchor point. */
  newBallJoint(
    a: D3Collider,
    b: D3Collider,
    anchor?: [number, number, number] | D3Vec3,
    opts?: D3JointOptions
  ): D3Joint;
  /** Creates a hinge joint around an anchor point and axis. */
  newHingeJoint(
    a: D3Collider,
    b: D3Collider,
    anchor: [number, number, number] | D3Vec3,
    axis: [number, number, number] | D3Vec3,
    opts?: D3JointOptions
  ): D3Joint;
  /** Creates a slider joint along an axis. */
  newSliderJoint(
    a: D3Collider,
    b: D3Collider,
    axis: [number, number, number] | D3Vec3,
    opts?: D3JointOptions
  ): D3Joint;
  /** Creates a distance joint with optional anchors. */
  newDistanceJoint(
    a: D3Collider,
    b: D3Collider,
    anchorA?: [number, number, number] | D3Vec3,
    anchorB?: [number, number, number] | D3Vec3,
    opts?: D3JointOptions
  ): D3Joint;
  /** Creates a cone joint around an anchor point and axis. */
  newConeJoint(
    a: D3Collider,
    b: D3Collider,
    anchor: [number, number, number] | D3Vec3,
    axis: [number, number, number] | D3Vec3,
    halfConeAngle: number,
    opts?: D3JointOptions
  ): D3Joint;
  /** Casts a ray and returns the nearest hit, or `null` when nothing is hit. */
  raycast(
    ox: number,
    oy: number,
    oz: number,
    dx: number,
    dy: number,
    dz: number,
    maxDist?: number,
    tagFilter?: D3TagFilter
  ): D3RaycastHit | null;
  /** Casts a ray and returns all hits along the ray. */
  raycastAll(
    ox: number,
    oy: number,
    oz: number,
    dx: number,
    dy: number,
    dz: number,
    maxDist?: number,
    tagFilter?: D3TagFilter
  ): D3RaycastHit[];
  /** Returns all colliders overlapping a sphere. */
  overlapSphere(
    x: number,
    y: number,
    z: number,
    radius: number,
    tagFilter?: D3TagFilter
  ): D3Collider[];
  /** Returns all colliders overlapping an oriented box. */
  overlapBox(
    x: number,
    y: number,
    z: number,
    width: number,
    height: number,
    depth: number,
    orientation?: D3QuatInput | D3TagFilter,
    tagFilter?: D3TagFilter
  ): D3Collider[];
  /** Returns a snapshot array of all live colliders. */
  getColliders(): D3Collider[];
  /** Returns the number of live colliders. */
  getColliderCount(): number;
  /** Returns `true` once `destroy()` has been called. */
  isDestroyed(): boolean;
  /** Destroys the native world and marks all colliders/joints destroyed. */
  destroy(): void;
}

/** The `love.d3.physics` namespace backed by the native `_d3physics` module. */
export interface D3PhysicsModule {
  /** 3D physics world class (runtime `World3D`). */
  World: typeof D3World;
  /** 3D physics collider class. */
  Collider: typeof D3Collider;
  /** 3D physics joint class. */
  Joint: typeof D3Joint;
  /** Creates a new 3D physics world (opens the native module lazily). */
  newWorld(opts?: D3WorldOptions): D3World;
}

// ---------------------------------------------------------------------------
// Main love.d3 module
// ---------------------------------------------------------------------------

/** Options accepted by `love.d3.newRenderTarget()`. */
export type D3RenderTargetOptions = CanvasSettings;

/** One face source accepted by `love.d3.newCubeImage()`. */
export type D3CubeImageFace = string | ImageData | CompressedImageData;

/** Cube face list or single source accepted by `love.d3.newCubeImage()`. */
export type D3CubeImageFaces = ReadonlyArray<D3CubeImageFace> | D3CubeImageFace;

/** The complete `love.d3` namespace exposed on the love module. */
export interface LoveD3Module {
  // --- Math namespace & aliases ---
  /** Math constructors and ray intersection helpers. */
  math: D3MathModule;
  /** 3D rigid-body physics namespace. */
  physics: D3PhysicsModule;
  /** 3D physics world class (alias of `physics.World`). */
  World3D: typeof D3World;
  /** 3D physics collider class (alias of `physics.Collider`). */
  Collider: typeof D3Collider;
  /** 3D physics joint class (alias of `physics.Joint`). */
  Joint: typeof D3Joint;
  /** 2D vector constructor. */
  Vec2: typeof D3Vec2;
  /** 3D vector constructor. */
  Vec3: typeof D3Vec3;
  /** 4D vector constructor. */
  Vec4: typeof D3Vec4;
  /** Quaternion constructor. */
  Quat: typeof D3Quat;
  /** 4x4 matrix constructor. */
  Mat4: typeof D3Mat4;
  /** Creates a new 2D vector. */
  vec2(x?: number, y?: number): D3Vec2;
  /** Creates a new 3D vector from components, a vector, or an array. */
  vec3(x?: number | D3Vec3 | ReadonlyArray<number>, y?: number, z?: number): D3Vec3;
  /** Creates a new 4D vector from components. */
  vec4(x?: number, y?: number, z?: number, w?: number): D3Vec4;
  /** Creates a new quaternion from components. */
  quat(x?: number, y?: number, z?: number, w?: number): D3Quat;
  /** Creates a new identity 4x4 matrix. */
  mat4(): D3Mat4;
  /** Converts degrees to radians. */
  degToRad(deg: number): number;
  /** Converts radians to degrees. */
  radToDeg(rad: number): number;
  /** Intersects a ray with a sphere, returning the hit distance or `null`. */
  rayIntersectSphere(ray: D3Ray, center: D3Vec3, radius: number): number | null;
  /** Intersects a ray with an AABB, returning the hit distance or `null`. */
  rayIntersectBox(ray: D3Ray, box: D3AABB): number | null;
  /** Intersects a ray with a plane, returning the hit distance or `null`. */
  rayIntersectPlane(ray: D3Ray, planePoint: D3Vec3, planeNormal: D3Vec3): number | null;

  // --- Cameras & controllers ---
  /** Camera class. */
  Camera: typeof D3Camera;
  /** Orbit camera controller class. */
  OrbitController: typeof D3OrbitController;
  /** First-person camera controller class. */
  FPSController: typeof D3FPSController;
  /** Creates a new camera (with sensible 3D defaults when no options are given). */
  newCamera(opts?: D3CameraOptions): D3Camera;
  /** Returns the active camera, creating a default one on first use. */
  getCamera(): D3Camera;
  /** Sets the active camera (or clears it with `null`) and returns it. */
  setCamera(cam: D3Camera | null): D3Camera | null;
  /** Creates an orbit controller for a specific camera. */
  newOrbitController(camera: D3Camera, opts?: D3OrbitControllerOptions): D3OrbitController;
  /** Creates an orbit controller for the active camera. */
  newOrbitController(opts?: D3OrbitControllerOptions): D3OrbitController;
  /** Creates an FPS controller for a specific camera. */
  newFPSController(camera: D3Camera, opts?: D3FPSControllerOptions): D3FPSController;
  /** Creates an FPS controller for the active camera. */
  newFPSController(opts?: D3FPSControllerOptions): D3FPSController;

  // --- Rendering ---
  /** Render pass class. */
  Pass: typeof D3Pass;
  /** PBR material class. */
  Material: typeof D3Material;
  /** 3D model class. */
  Model: typeof D3Model;
  /** Shadow map class. */
  ShadowMap: typeof D3ShadowMap;
  /** Built-in shader cache class. */
  ShaderCache: typeof D3ShaderCache;
  /** Creates a new material with optional settings. */
  newMaterial(opts?: D3MaterialOptions): D3Material;
  /** Loads a 3D model from a path, bytes, or pre-parsed data. */
  newModel(
    source: string | Uint8Array | ArrayBuffer | ArrayBufferView,
    opts?: D3ModelOptions
  ): D3Model;
  /** Creates a shadow map with optional settings. */
  newShadowMap(opts?: D3ShadowMapOptions): D3ShadowMap;
  /** Renders shadow casters using an explicit directional light. */
  renderShadows(
    shadowMap: D3ShadowMap,
    lightDir: [number, number, number],
    drawCasters: (shadowPass: D3ShadowPassHelper) => void
  ): void;
  /** Renders shadow casters using the first enabled directional light. */
  renderShadows(
    shadowMap: D3ShadowMap,
    drawCasters: (shadowPass: D3ShadowPassHelper) => void
  ): void;
  /** Creates a LÖVE mesh from geometry data or vertex arrays. */
  newMesh(
    geomOrVerts: D3GeometryData | D3GeometryLike | D3MeshVerticesInput,
    indices?: D3IndicesInput,
    usage?: VertexUsage
  ): Mesh;
  /** Creates a LÖVE mesh from geometry data or vertex arrays with a usage hint. */
  newMesh(
    geomOrVerts: D3GeometryData | D3GeometryLike | D3MeshVerticesInput,
    usage?: VertexUsage
  ): Mesh;
  /** Creates a cube image for use as a skybox texture. */
  newCubeImage(faces: D3CubeImageFaces, settings?: ImageSettings): Texture;
  /** Creates a readable render target canvas with 3D-friendly defaults. */
  newRenderTarget(w: number, h: number, opts?: D3RenderTargetOptions): Canvas;
  /** Runs a render callback with the active camera and default options. */
  render<T>(fn: (pass: D3Pass) => T): T;
  /** Runs a render callback with a specific camera. */
  render<T>(camera: D3Camera, fn: (pass: D3Pass) => T): T;
  /** Runs a render callback with custom pass options. */
  render<T>(options: D3RenderPassOptions | undefined, fn: (pass: D3Pass) => T): T;
  /** Runs a render callback with a specific camera and custom pass options. */
  render<T>(
    camera: D3Camera,
    options: D3RenderPassOptions | undefined,
    fn: (pass: D3Pass) => T
  ): T;
  /** Begins a pass with the active camera and optional options; returns the pass. */
  beginPass(options?: D3RenderPassOptions): D3Pass;
  /** Begins a pass with a specific camera and optional options; returns the pass. */
  beginPass(camera?: D3Camera | null, options?: D3RenderPassOptions): D3Pass;
  /** Ends the most recently begun pass. */
  endPass(): void;

  // --- Lighting & fog ---
  /** Sets hemisphere ambient colors and returns the d3 module for chaining. */
  setAmbientLight(sky: number[], ground?: number[]): LoveD3Module;
  /** Sets hemisphere ambient colors from sky components. */
  setAmbientLight(skyR: number, skyG: number, skyB: number): LoveD3Module;
  /** Sets hemisphere ambient colors from sky and ground components. */
  setAmbientLight(
    skyR: number,
    skyG: number,
    skyB: number,
    groundR: number,
    groundG: number,
    groundB: number
  ): LoveD3Module;
  /** Adds a directional light from an options object. */
  addDirectionalLight(options?: D3LightOptions): D3Light;
  /** Adds a directional light from direction, color, and intensity. */
  addDirectionalLight(
    direction?: [number, number, number],
    color?: [number, number, number],
    intensity?: number
  ): D3Light;
  /** Adds a point light from an options object. */
  addPointLight(options?: D3LightOptions): D3Light;
  /** Adds a point light from position, color, intensity, and range. */
  addPointLight(
    position?: [number, number, number],
    color?: [number, number, number],
    intensity?: number,
    range?: number
  ): D3Light;
  /** Adds a spot light from an options object. */
  addSpotLight(options?: D3LightOptions): D3Light;
  /** Adds a spot light from position, direction, color, intensity, range, and cone angles. */
  addSpotLight(
    position?: [number, number, number],
    direction?: [number, number, number],
    color?: [number, number, number],
    intensity?: number,
    range?: number,
    innerAngle?: number,
    outerAngle?: number
  ): D3Light;
  /** Removes a light by instance or id; returns `true` when removed. */
  removeLight(lightOrId: number | D3Light): boolean;
  /** Removes all custom lights and returns the d3 module for chaining. */
  clearLights(): LoveD3Module;
  /** Returns the active list of lights. */
  getLights(): D3Light[];
  /** Configures fog and returns the d3 module for chaining. */
  setFog(config?: D3FogOptions): LoveD3Module;
  /** Configures fog with an RGB color and optional start/end distances. */
  setFog(color: [number, number, number], start?: number, end?: number): LoveD3Module;
  /** Configures fog with explicit RGB and start/end distances. */
  setFog(r: number, g: number, b: number, start: number, end: number): LoveD3Module;
  /** Configures fog with start/end distances only. */
  setFog(start: number, end?: number): LoveD3Module;
  /** Disables fog and returns the d3 module for chaining. */
  clearFog(): LoveD3Module;

  // --- Primitives & geometry ---
  /** Vertex attribute format for unskinned 3D meshes (position, uv, normal). */
  VERTEX_FORMAT_3D: D3VertexFormat;
  /** Vertex attribute format for skinned 3D meshes (position, uv, normal, joints, weights). */
  VERTEX_FORMAT_3D_SKINNED: D3VertexFormat;
  /** Maximum number of skin joints supported by the GPU skinning shader. */
  MAX_SKIN_JOINTS: number;
  /** Generates box geometry with full width, height, and depth. */
  createBoxGeometry(w?: number, h?: number, d?: number): D3GeometryData;
  /** Generates UV-sphere geometry. */
  createSphereGeometry(radius?: number, segments?: number, rings?: number): D3GeometryData;
  /** Generates a subdivided XZ ground plane. */
  createPlaneGeometry(w?: number, d?: number, subdivX?: number, subdivZ?: number): D3GeometryData;
  /** Generates a vertical XY quad facing +Z. */
  createQuadGeometry(w?: number, h?: number): D3GeometryData;
  /** Generates a cylinder or truncated cone geometry. */
  createCylinderGeometry(
    radiusTop?: number,
    radiusBottom?: number,
    height?: number,
    segments?: number,
    capped?: boolean
  ): D3GeometryData;
  /** Generates a cone geometry. */
  createConeGeometry(
    radius?: number,
    height?: number,
    segments?: number,
    capped?: boolean
  ): D3GeometryData;
  /** Generates a capsule geometry. */
  createCapsuleGeometry(
    radius?: number,
    length?: number,
    segments?: number,
    rings?: number
  ): D3GeometryData;
  /** Generates a torus geometry. */
  createTorusGeometry(
    radius?: number,
    tube?: number,
    radialSegments?: number,
    tubularSegments?: number
  ): D3GeometryData;
  /** Generates an inward-facing cube geometry for skybox rendering. */
  createSkyboxCubeGeometry(): D3GeometryData;
  /** Converts geometry data into a LÖVE Mesh with a vertex map. */
  createLoveMeshFromGeometry(
    love: unknown,
    geom: D3GeometryData,
    usage?: VertexUsage
  ): Mesh;

  // --- Cleanup ---
  /** Releases cached shaders, primitive meshes, passes, and render state. */
  dispose(): void;
}
