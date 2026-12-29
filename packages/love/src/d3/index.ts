/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import {
  Vec2,
  Vec3,
  Vec4,
  Quat,
  Mat4,
  vec2,
  vec3,
  vec4,
  quat,
  mat4,
  degToRad,
  radToDeg,
  rayIntersectBox,
  rayIntersectSphere,
  rayIntersectPlane,
} from "./math.ts";
import {
  Camera,
  OrbitController,
  FPSController,
} from "./camera.ts";
import type { CameraOptions, OrbitControllerOptions, FPSControllerOptions } from "./camera.ts";
import { ShaderCache } from "./shaders.ts";
import { Material } from "./material.ts";
import type { MaterialOptions } from "./material.ts";
import { LightManager } from "./lights.ts";
import { Pass } from "./pass.ts";
import type { RenderPassOptions } from "./pass.ts";
import { Model, VERTEX_FORMAT_3D_SKINNED, MAX_SKIN_JOINTS } from "./model.ts";
import type { ParsedModelData, PlayAnimationOptions } from "./model.ts";
import { ShadowMap } from "./shadows.ts";
import type { ShadowMapOptions, ShadowPassHelper } from "./shadows.ts";
import { createD3PhysicsModule, World3D, Collider, Joint } from "./physics.ts";
import {
  VERTEX_FORMAT_3D,
  createBoxGeometry,
  createSphereGeometry,
  createPlaneGeometry,
  createQuadGeometry,
  createCylinderGeometry,
  createConeGeometry,
  createCapsuleGeometry,
  createTorusGeometry,
  createSkyboxCubeGeometry,
  createLoveMeshFromGeometry,
  PrimitiveMeshCache,
} from "./primitives.ts";
import type { GeometryData } from "./primitives.ts";

function isCameraLike(v: any): boolean {
  return (
    !!v &&
    typeof v === "object" &&
    typeof v.getViewProjectionMatrix === "function" &&
    typeof v.getViewMatrix === "function"
  );
}

function normalizeVertices(input: any): { vertices: Float32Array; vertexCount: number } {
  if (!input) {
    throw new Error("newMesh: expected vertex data or a GeometryData object.");
  }

  // GeometryData-like object.
  if (
    typeof input === "object" &&
    !Array.isArray(input) &&
    !ArrayBuffer.isView(input) &&
    input.vertices !== undefined
  ) {
    return normalizeVertices(input.vertices);
  }

  if (input instanceof Float32Array) {
    if (input.length % 8 !== 0) {
      throw new Error("newMesh: vertex data length must be a multiple of 8 (pos3, uv2, normal3).");
    }
    return { vertices: input, vertexCount: input.length / 8 };
  }

  if (ArrayBuffer.isView(input)) {
    const arr = Float32Array.from(input as any);
    if (arr.length % 8 !== 0) {
      throw new Error("newMesh: vertex data length must be a multiple of 8 (pos3, uv2, normal3).");
    }
    return { vertices: arr, vertexCount: arr.length / 8 };
  }

  if (Array.isArray(input)) {
    if (input.length === 0) {
      return { vertices: new Float32Array(0), vertexCount: 0 };
    }

    const first = input[0];
    if (typeof first === "number") {
      if (input.length % 8 !== 0) {
        throw new Error("newMesh: vertex data length must be a multiple of 8 (pos3, uv2, normal3).");
      }
      return { vertices: new Float32Array(input), vertexCount: input.length / 8 };
    }

    if (Array.isArray(first) || ArrayBuffer.isView(first)) {
      const flat: number[] = [];
      for (const row of input) {
        if (typeof row === "number") {
          flat.push(row);
          continue;
        }
        if (!Array.isArray(row) && !ArrayBuffer.isView(row)) {
          throw new Error("newMesh: invalid vertex row.");
        }
        const vals = Array.from(row as any) as number[];
        if (vals.length === 3) {
          // Position-only row: pad uv and normal.
          flat.push(vals[0], vals[1], vals[2], 0, 0, 0, 0, 1);
        } else if (vals.length === 5) {
          flat.push(vals[0], vals[1], vals[2], vals[3], vals[4], 0, 0, 1);
        } else if (vals.length >= 8) {
          flat.push(
            vals[0],
            vals[1],
            vals[2],
            vals[3],
            vals[4],
            vals[5],
            vals[6],
            vals[7]
          );
        } else {
          throw new Error(
            "newMesh: each vertex row must have 3, 5, or 8 components (pos3, uv2, normal3)."
          );
        }
      }
      return { vertices: new Float32Array(flat), vertexCount: flat.length / 8 };
    }
  }

  throw new Error("newMesh: unsupported vertex data format.");
}

function normalizeIndices(indices: any, vertexCount: number): Uint32Array {
  if (indices === undefined || indices === null) {
    const seq = new Uint32Array(vertexCount);
    for (let i = 0; i < vertexCount; i++) seq[i] = i;
    return seq;
  }

  let arr: number[];
  if (ArrayBuffer.isView(indices)) {
    arr = Array.from(indices as any) as number[];
  } else if (Array.isArray(indices)) {
    arr = indices as number[];
  } else {
    throw new Error("newMesh: indices must be an array or typed array.");
  }

  if (arr.length === 0) return new Uint32Array(0);

  // Accept both 0-based (GeometryData) and LÖVE-style 1-based index lists.
  let min = Infinity;
  let max = -Infinity;
  for (const v of arr) {
    if (v < min) min = v;
    if (v > max) max = v;
  }
  if (min >= 1 && max >= vertexCount) {
    arr = arr.map((v) => v - 1);
  }

  return Uint32Array.from(arr);
}

/**
 * Creates the `love.d3` namespace.
 *
 * Everything GPU-related (shaders, meshes, canvases) is allocated lazily on
 * first use, so constructing the module is safe before any GPU work occurs.
 */
export function createD3Module(love: any): any {
  const shaders = new ShaderCache(love);
  const meshes = new PrimitiveMeshCache(love);
  const lights = new LightManager();

  let activeCamera: Camera | null = null;

  const passPool: Pass[] = [];
  const activePassStack: Pass[] = [];

  function acquirePass(): Pass {
    for (const pass of passPool) {
      if (!pass.isActive()) return pass;
    }
    const pass = new Pass(love, shaders, meshes, lights);
    passPool.push(pass);
    return pass;
  }

  function newCamera(opts?: CameraOptions): Camera {
    if (opts) return new Camera(opts);
    return new Camera({
      fov: 60,
      position: [0, 1.5, 4.2],
      target: [0, 0.2, 0],
    });
  }

  function getCamera(): Camera {
    if (!activeCamera) activeCamera = newCamera();
    return activeCamera;
  }

  function setCamera(cam: Camera | null): Camera | null {
    activeCamera = cam;
    return cam;
  }

  function newOrbitController(camOrOpts?: any, opts?: OrbitControllerOptions): OrbitController {
    if (camOrOpts && !isCameraLike(camOrOpts) && opts === undefined) {
      return new OrbitController(getCamera(), camOrOpts);
    }
    return new OrbitController((camOrOpts as Camera) ?? getCamera(), opts ?? {});
  }

  function newFPSController(camOrOpts?: any, opts?: FPSControllerOptions): FPSController {
    if (camOrOpts && !isCameraLike(camOrOpts) && opts === undefined) {
      return new FPSController(getCamera(), camOrOpts);
    }
    return new FPSController((camOrOpts as Camera) ?? getCamera(), opts ?? {});
  }

  function newMaterial(opts?: MaterialOptions): Material {
    return new Material(opts);
  }

  function newModel(source: any, opts?: { baseDir?: string; parseData?: ParsedModelData }): Model {
    return new Model(love, source, opts);
  }

  function newShadowMap(opts?: ShadowMapOptions): ShadowMap {
    return new ShadowMap(love, opts, meshes);
  }

  function renderShadows(
    shadowMap: ShadowMap,
    lightDirOrFn: [number, number, number] | ((shadowPass: ShadowPassHelper) => void),
    maybeFn?: (shadowPass: ShadowPassHelper) => void
  ): void {
    let dir: [number, number, number];
    let fn: (shadowPass: ShadowPassHelper) => void;
    if (typeof lightDirOrFn === "function") {
      const activeLights = lights.getLights();
      const firstDir = activeLights.find((l) => l.type === "directional" && l.enabled);
      dir = firstDir ? firstDir.direction : [-0.5, -1.0, -0.6];
      fn = lightDirOrFn;
    } else {
      dir = lightDirOrFn;
      fn = maybeFn!;
    }
    shadowMap.render(dir, fn);
  }

  function newMesh(geomOrVerts: any, indicesArg?: any, usageArg?: string): any {
    let usage = usageArg ?? "static";
    let indices = indicesArg;
    if (typeof indicesArg === "string") {
      usage = indicesArg;
      indices = undefined;
    }

    const isGeometryData =
      !!geomOrVerts &&
      typeof geomOrVerts === "object" &&
      !Array.isArray(geomOrVerts) &&
      !ArrayBuffer.isView(geomOrVerts) &&
      geomOrVerts.vertices !== undefined;

    const { vertices, vertexCount } = normalizeVertices(geomOrVerts);

    let sourceIndices: any;
    if (indices !== undefined) {
      sourceIndices = indices;
    } else if (isGeometryData && geomOrVerts.indices !== undefined) {
      sourceIndices = geomOrVerts.indices;
    } else {
      sourceIndices = undefined;
    }

    const geom: GeometryData = {
      vertices,
      indices: normalizeIndices(sourceIndices, vertexCount),
      vertexCount,
    };
    return createLoveMeshFromGeometry(love, geom, usage);
  }

  function newCubeImage(faces: any, settings?: any): any {
    const gfx = love.graphics;
    if (!gfx || typeof gfx.newCubeImage !== "function") {
      throw new Error("love.graphics.newCubeImage is not available in this build.");
    }
    return settings ? gfx.newCubeImage(faces, settings) : gfx.newCubeImage(faces);
  }

  function newRenderTarget(w: number, h: number, opts?: any): any {
    const gfx = love.graphics;
    const settings: any = { dpiscale: 1, readable: true, ...(opts ?? {}) };
    delete settings.depth;
    delete settings.stencil;
    return gfx.newCanvas(w, h, settings);
  }

  function render(...args: any[]): any {
    let camera: Camera | null = null;
    let options: RenderPassOptions | undefined;
    let fn: ((pass: Pass) => any) | null = null;

    if (args.length === 1 && typeof args[0] === "function") {
      fn = args[0];
    } else if (args.length === 2) {
      if (typeof args[1] === "function") {
        fn = args[1];
        if (isCameraLike(args[0])) camera = args[0];
        else options = args[0] ?? undefined;
      }
    } else if (args.length >= 3) {
      if (isCameraLike(args[0])) camera = args[0];
      options = args[1] ?? undefined;
      if (typeof args[2] === "function") fn = args[2];
    }

    if (!fn) {
      throw new TypeError("love.d3.render expects a callback function.");
    }

    const pass = acquirePass();
    pass.begin(camera ?? getCamera(), options);
    try {
      return fn(pass);
    } finally {
      pass.end();
    }
  }

  function beginPass(cameraOrOptions?: any, opts?: RenderPassOptions): Pass {
    let camera: Camera;
    let options: RenderPassOptions | undefined;
    if (cameraOrOptions == null) {
      camera = getCamera();
      options = opts;
    } else if (isCameraLike(cameraOrOptions)) {
      camera = cameraOrOptions;
      options = opts;
    } else {
      camera = getCamera();
      options = cameraOrOptions;
    }

    const pass = acquirePass();
    pass.begin(camera, options);
    activePassStack.push(pass);
    return pass;
  }

  function endPass(): void {
    const pass = activePassStack.pop();
    if (pass) pass.end();
  }

  const mathApi = {
    Vec2,
    Vec3,
    Vec4,
    Quat,
    Mat4,
    vec2,
    vec3,
    vec4,
    quat,
    mat4,
    degToRad,
    radToDeg,
    rayIntersectBox,
    rayIntersectSphere,
    rayIntersectPlane,
  };

  const physicsApi = createD3PhysicsModule(love);

  const d3: any = {
    // Math
    math: mathApi,
    physics: physicsApi,
    World3D,
    Collider,
    Joint,
    Vec2,
    Vec3,
    Vec4,
    Quat,
    Mat4,
    vec2,
    vec3,
    vec4,
    quat,
    mat4,
    degToRad,
    radToDeg,
    rayIntersectBox,
    rayIntersectSphere,
    rayIntersectPlane,

    // Cameras & controllers
    Camera,
    OrbitController,
    FPSController,
    newCamera,
    getCamera,
    setCamera,
    newOrbitController,
    newFPSController,

    // Rendering
    Pass,
    Material,
    Model,
    ShadowMap,
    ShaderCache,
    newMaterial,
    newModel,
    newShadowMap,
    renderShadows,
    newMesh,
    newCubeImage,
    newRenderTarget,
    render,
    beginPass,
    endPass,

    // Lighting & fog
    setAmbientLight: (...args: any[]) => {
      (lights.setAmbientLight as any)(...args);
      return d3;
    },
    addDirectionalLight: (...args: any[]) => (lights.addDirectionalLight as any)(...args),
    addPointLight: (...args: any[]) => (lights.addPointLight as any)(...args),
    addSpotLight: (...args: any[]) => (lights.addSpotLight as any)(...args),
    removeLight: (lightOrId: any) => lights.removeLight(lightOrId),
    clearLights: () => {
      lights.clearLights();
      return d3;
    },
    getLights: () => lights.getLights(),
    setFog: (...args: any[]) => {
      (lights.setFog as any)(...args);
      return d3;
    },
    clearFog: () => {
      lights.clearFog();
      return d3;
    },

    // Primitives & geometry
    VERTEX_FORMAT_3D,
    VERTEX_FORMAT_3D_SKINNED,
    MAX_SKIN_JOINTS,
    createBoxGeometry,
    createSphereGeometry,
    createPlaneGeometry,
    createQuadGeometry,
    createCylinderGeometry,
    createConeGeometry,
    createCapsuleGeometry,
    createTorusGeometry,
    createSkyboxCubeGeometry,
    createLoveMeshFromGeometry,

    // Cleanup
    dispose: () => {
      shaders.dispose();
      meshes.dispose();
      for (const pass of passPool) pass.dispose();
      passPool.length = 0;
      activePassStack.length = 0;
    },
  };

  return d3;
}
