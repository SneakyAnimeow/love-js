/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

import { describe, it, expect } from "vitest";
import { execFileSync } from "node:child_process";
import { mkdtempSync, writeFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";

const WORKSPACE_ROOT = resolve(import.meta.dirname, "..");

/**
 * Builds a minimal valid glTF 2.0 binary (.glb) containing:
 * - A 1x1 red quad mesh with 2 triangles
 * - A PBR metallic-roughness material (baseColor = [1, 0.2, 0.1, 1])
 * - A 1-joint skin + keyframe translation animation ("MoveRight", 0 -> 1s: x from 0 to 2)
 */
function buildTestGlb(): Buffer {
  // Positions (4 verts x 3 floats = 48 bytes)
  const positions = new Float32Array([
    -0.5, -0.5, 0,
     0.5, -0.5, 0,
     0.5,  0.5, 0,
    -0.5,  0.5, 0,
  ]);
  // Normals (4 verts x 3 floats = 48 bytes)
  const normals = new Float32Array([
    0, 0, 1,
    0, 0, 1,
    0, 0, 1,
    0, 0, 1,
  ]);
  // UVs (4 verts x 2 floats = 32 bytes)
  const uvs = new Float32Array([
    0, 0,
    1, 0,
    1, 1,
    0, 1,
  ]);
  // Joints (4 verts x 4 uint8 = 16 bytes)
  const joints = new Uint8Array([
    0, 0, 0, 0,
    0, 0, 0, 0,
    0, 0, 0, 0,
    0, 0, 0, 0,
  ]);
  // Weights (4 verts x 4 floats = 64 bytes)
  const weights = new Float32Array([
    1, 0, 0, 0,
    1, 0, 0, 0,
    1, 0, 0, 0,
    1, 0, 0, 0,
  ]);
  // Indices (6 uint16 = 12 bytes)
  const indices = new Uint16Array([0, 1, 2, 0, 2, 3]);
  // Inverse bind matrix (1 mat4 = 64 bytes, identity)
  const ibm = new Float32Array([
    1, 0, 0, 0,
    0, 1, 0, 0,
    0, 0, 1, 0,
    0, 0, 0, 1,
  ]);
  // Animation times (2 floats = 8 bytes): 0.0s, 1.0s
  const animTimes = new Float32Array([0.0, 1.0]);
  // Animation translations (2 vec3 = 24 bytes): [0,0,0] -> [2,0,0]
  const animVals = new Float32Array([0, 0, 0, 2, 0, 0]);

  const chunks: Buffer[] = [];
  const views: Array<{ buffer: number; byteOffset: number; byteLength: number }> = [];
  let offset = 0;

  function addView(arr: ArrayBufferView): number {
    // 4-byte align
    const pad = (4 - (offset % 4)) % 4;
    if (pad > 0) {
      chunks.push(Buffer.alloc(pad));
      offset += pad;
    }
    const buf = Buffer.from(arr.buffer, arr.byteOffset, arr.byteLength);
    const idx = views.length;
    views.push({ buffer: 0, byteOffset: offset, byteLength: buf.length });
    chunks.push(buf);
    offset += buf.length;
    return idx;
  }

  const posView = addView(positions);
  const normView = addView(normals);
  const uvView = addView(uvs);
  const jointView = addView(joints);
  const weightView = addView(weights);
  const idxView = addView(indices);
  const ibmView = addView(ibm);
  const timeView = addView(animTimes);
  const valView = addView(animVals);

  // Pad BIN chunk to 4-byte boundary
  const binPad = (4 - (offset % 4)) % 4;
  if (binPad > 0) {
    chunks.push(Buffer.alloc(binPad));
    offset += binPad;
  }
  const binBuf = Buffer.concat(chunks);

  const gltf = {
    asset: { version: "2.0" },
    scene: 0,
    scenes: [{ nodes: [0, 1] }],
    nodes: [
      { name: "QuadMeshNode", mesh: 0, skin: 0 },
      { name: "RootBone", translation: [0, 0, 0] },
    ],
    skins: [
      { name: "SimpleSkin", joints: [1], inverseBindMatrices: 6 },
    ],
    materials: [
      {
        name: "RedMat",
        pbrMetallicRoughness: {
          baseColorFactor: [1.0, 0.15, 0.1, 1.0],
          metallicFactor: 0.1,
          roughnessFactor: 0.5,
        },
        doubleSided: true,
      },
    ],
    meshes: [
      {
        name: "QuadMesh",
        primitives: [
          {
            attributes: {
              POSITION: 0,
              NORMAL: 1,
              TEXCOORD_0: 2,
              JOINTS_0: 3,
              WEIGHTS_0: 4,
            },
            indices: 5,
            material: 0,
          },
        ],
      },
    ],
    animations: [
      {
        name: "MoveRight",
        channels: [{ sampler: 0, target: { node: 1, path: "translation" } }],
        samplers: [{ input: 7, interpolation: "LINEAR", output: 8 }],
      },
    ],
    accessors: [
      { bufferView: posView, componentType: 5126, count: 4, type: "VEC3", min: [-0.5, -0.5, 0], max: [0.5, 0.5, 0] },
      { bufferView: normView, componentType: 5126, count: 4, type: "VEC3" },
      { bufferView: uvView, componentType: 5126, count: 4, type: "VEC2" },
      { bufferView: jointView, componentType: 5121, count: 4, type: "VEC4" },
      { bufferView: weightView, componentType: 5126, count: 4, type: "VEC4" },
      { bufferView: idxView, componentType: 5123, count: 6, type: "SCALAR" },
      { bufferView: ibmView, componentType: 5126, count: 1, type: "MAT4" },
      { bufferView: timeView, componentType: 5126, count: 2, type: "SCALAR", min: [0], max: [1] },
      { bufferView: valView, componentType: 5126, count: 2, type: "VEC3" },
    ],
    bufferViews: views,
    buffers: [{ byteLength: binBuf.length }],
  };

  let jsonBuf = Buffer.from(JSON.stringify(gltf), "utf8");
  const jsonPad = (4 - (jsonBuf.length % 4)) % 4;
  if (jsonPad > 0) {
    jsonBuf = Buffer.concat([jsonBuf, Buffer.alloc(jsonPad, 0x20)]);
  }

  const totalLength = 12 + 8 + jsonBuf.length + 8 + binBuf.length;
  const header = Buffer.alloc(12);
  header.writeUInt32LE(0x46546c67, 0); // "glTF"
  header.writeUInt32LE(2, 4);
  header.writeUInt32LE(totalLength, 8);

  const jsonHeader = Buffer.alloc(8);
  jsonHeader.writeUInt32LE(jsonBuf.length, 0);
  jsonHeader.writeUInt32LE(0x4e4f534a, 4); // "JSON"

  const binHeader = Buffer.alloc(8);
  binHeader.writeUInt32LE(binBuf.length, 0);
  binHeader.writeUInt32LE(0x004e4942, 4); // "BIN\0"

  return Buffer.concat([header, jsonHeader, jsonBuf, binHeader, binBuf]);
}

function buildTestBinaryStl(): Buffer {
  const buf = Buffer.alloc(84 + 50);
  buf.write("love-js test STL", 0, "ascii");
  buf.writeUInt32LE(1, 80); // 1 triangle
  // normal (0, 0, 1)
  buf.writeFloatLE(0, 84);
  buf.writeFloatLE(0, 88);
  buf.writeFloatLE(1, 92);
  // v0 (-1, -1, 0), v1 (1, -1, 0), v2 (0, 1, 0)
  buf.writeFloatLE(-1, 96); buf.writeFloatLE(-1, 100); buf.writeFloatLE(0, 104);
  buf.writeFloatLE(1, 108); buf.writeFloatLE(-1, 112); buf.writeFloatLE(0, 116);
  buf.writeFloatLE(0, 120); buf.writeFloatLE(1, 124);  buf.writeFloatLE(0, 128);
  buf.writeUInt16LE(0, 132);
  return buf;
}

describe("Phase 7 (3D Phases 2 & 3): Native C++ glTF/OBJ/STL Model Loader, Skeletal Animation & Shadow Mapping", () => {
  it("loads GLB (skinned + animated), OBJ+MTL, and binary STL via C++ cgltf/fast_obj and renders directional shadows on GPU", () => {
    const tmpDir = mkdtempSync(join(tmpdir(), "lovejs-d3-p23-"));
    try {
      writeFileSync(join(tmpDir, "skinned.glb"), buildTestGlb());
      writeFileSync(join(tmpDir, "tri.stl"), buildTestBinaryStl());
      writeFileSync(
        join(tmpDir, "tri.mtl"),
        "newmtl GreenMtl\nKd 0.1 0.9 0.2\nd 1.0\n",
        "utf8"
      );
      writeFileSync(
        join(tmpDir, "tri.obj"),
        [
          "mtllib tri.mtl",
          "usemtl GreenMtl",
          "v -1 -1 0",
          "v 1 -1 0",
          "v 0 1 0",
          "f 1 2 3",
        ].join("\n") + "\n",
        "utf8"
      );

      writeFileSync(
        join(tmpDir, "conf.ts"),
        `
        export function conf(t: any) {
          t.title = "d3 Phase 2+3 GPU Test";
          t.window.width = 256;
          t.window.height = 256;
          t.window.vsync = 0;
        }
        `,
        "utf8"
      );

      writeFileSync(
        join(tmpDir, "main.ts"),
        `
        import love from "love";

        export function load() {
          // 1. Load GLB with skeletal skin + animation via PhysFS
          const glbModel = love.d3.newModel("skinned.glb");
          const animNames = glbModel.getAnimationNames();
          glbModel.playAnimation("MoveRight", { loop: true });
          glbModel.update(0.5); // halfway -> RootBone x == 1.0!
          const boneX = glbModel.getNodeTransform("RootBone").position.x;
          const skinMats = glbModel.getSkinJointMatrices(0);
          const skinTx = skinMats ? skinMats[12] : -999;

          // Render skinned GLB at x=-1, z=-3 so after bone shift +1 it sits at world (0, 0, -3)!
          const frontCam = love.d3.newCamera({ fov: 60, position: [0, 0, 0] }).lookAt(0, 0, -3);
          const glbCanvas = love.d3.newRenderTarget(128, 128);
          love.d3.render(frontCam, { target: glbCanvas, clearColor: [0, 0, 0, 1] }, (pass) => {
            pass.draw(glbModel, -1, 0, -3);
          });
          const glbCenterPx = glbCanvas.newImageData().getPixel(64, 64);

          // 2. Load OBJ + MTL via PhysFS
          const objModel = love.d3.newModel("tri.obj");
          const objCanvas = love.d3.newRenderTarget(128, 128);
          love.d3.render(frontCam, { target: objCanvas, clearColor: [0, 0, 0, 1] }, (pass) => {
            pass.draw(objModel, 0, 0, -3);
          });
          const objCenterPx = objCanvas.newImageData().getPixel(64, 64);

          // 3. Load binary STL via PhysFS
          const stlModel = love.d3.newModel("tri.stl");
          const stlBounds = stlModel.getBoundingBox();

          // 4. GPU-verified Directional Shadow Mapping!
          // Straight-down directional light + flat white floor at y=0 + floating occluder box at (0, 2, 0)
          const shadowCam = love.d3.newCamera({ fov: 60, position: [0, 6, 6] }).lookAt(0, 0, 0);

          const pBeforeCanvas = love.d3.newRenderTarget(128, 128);
          love.d3.render(shadowCam, { target: pBeforeCanvas, clearColor: [0, 0, 0, 1] }, (pass) => {
            pass.setColor(1, 1, 1, 1);
            pass.plane(0, 0, 0, 16, 16);
          });
          const planeBeforeShadows = pBeforeCanvas.newImageData().getPixel(64, 64);

          love.d3.clearLights();
          love.d3.setAmbientLight(0.08, 0.08, 0.08, 0.05, 0.05, 0.05);
          love.d3.addDirectionalLight({ direction: [0, -1, -0.05], color: [1, 1, 1], intensity: 2.5 });

          const pLightsCanvas = love.d3.newRenderTarget(128, 128);
          love.d3.render(shadowCam, { target: pLightsCanvas, clearColor: [0, 0, 0, 1] }, (pass) => {
            pass.setColor(1, 1, 1, 1);
            pass.plane(0, 0, 0, 16, 16);
          });
          const planeAfterLights = pLightsCanvas.newImageData().getPixel(64, 64);

          const shadowMap = love.d3.newShadowMap({ resolution: 512, size: 12, near: 0.5, far: 30, bias: 0.005 });
          love.d3.renderShadows(shadowMap, (sp) => {
            sp.box(0, 2.0, 0, 2.0, 0.5, 2.0); // occluder casting shadow on center of floor!
          });

          const noShadowCanvas = love.d3.newRenderTarget(128, 128);
          love.d3.render(shadowCam, { target: noShadowCanvas, clearColor: [0, 0, 0, 1] }, (pass) => {
            pass.setColor(1, 1, 1, 1);
            pass.plane(0, 0, 0, 16, 16);
          });
          const noShadowCenter = noShadowCanvas.newImageData().getPixel(64, 64);

          const cullNoneCanvas = love.d3.newRenderTarget(128, 128);
          love.d3.render(shadowCam, { target: cullNoneCanvas, clearColor: [0, 0, 0, 1] }, (pass) => {
            pass.setCullMode("none");
            pass.setColor(1, 1, 1, 1);
            pass.plane(0, 0, 0, 16, 16);
          });
          const planeCullNone = cullNoneCanvas.newImageData().getPixel(64, 64);

          const boxCanvas = love.d3.newRenderTarget(128, 128);
          love.d3.render(shadowCam, { target: boxCanvas, clearColor: [0, 0, 0, 1] }, (pass) => {
            pass.setColor(1, 1, 1, 1);
            pass.box(0, -0.5, 0, 16, 1, 16);
          });
          const boxAfterShadows = boxCanvas.newImageData().getPixel(64, 64);

          const unlitCanvas = love.d3.newRenderTarget(128, 128);
          love.d3.render(shadowCam, { target: unlitCanvas, clearColor: [0, 0, 0, 1] }, (pass) => {
            pass.setMaterial(love.d3.newMaterial({ unlit: true, baseColor: [1, 1, 1, 1] }));
            pass.plane(0, 0, 0, 16, 16);
          });
          const planeUnlit = unlitCanvas.newImageData().getPixel(64, 64);

          const shadowCanvas = love.d3.newRenderTarget(128, 128);
          love.d3.render(shadowCam, { target: shadowCanvas, clearColor: [0, 0, 0, 1], shadowMap }, (pass) => {
            pass.setColor(1, 1, 1, 1);
            pass.plane(0, 0, 0, 16, 16); // floor receiving shadow (occluder NOT drawn in color pass so we see the floor directly!)
          });
          const sImg = shadowCanvas.newImageData();
          const shadowedFloor = sImg.getPixel(64, 64); // directly under occluder at (0,0,0)!
          const litFloor = sImg.getPixel(12, 64);      // outside occluder shadow!
          const dImg = shadowMap.getDepthCanvas().newImageData();
          const shadowMapCenter = dImg.getPixel(256, 256);
          const shadowMapCorner = dImg.getPixel(10, 10);

          console.log(JSON.stringify({
            renderer: love.graphics.getRendererInfo(),
            animNames,
            boneX,
            skinTx,
            glbCenterPx,
            objCenterPx,
            stlMinX: stlBounds.min.x,
            stlMaxY: stlBounds.max.y,
            shadowMapCenter,
            shadowMapCorner,
            planeBeforeShadows,
            planeAfterLights,
            noShadowCenter,
            planeCullNone,
            boxAfterShadows,
            planeUnlit,
            shadowedFloor,
            litFloor,
          }));
          love.event.quit(0);
        }
        `,
        "utf8"
      );

      const out = execFileSync(
        process.execPath,
        [resolve(WORKSPACE_ROOT, "packages/cli/src/index.ts"), tmpDir],
        { cwd: WORKSPACE_ROOT, encoding: "utf8", timeout: 25000 }
      ).trim();

      const parsed = JSON.parse(out.split("\n").pop()!);
      const diag = JSON.stringify(parsed);
      expect(parsed.animNames, diag).toEqual(["MoveRight"]);
      expect(parsed.boneX, diag).toBeCloseTo(1.0, 3);
      expect(parsed.skinTx, diag).toBeCloseTo(1.0, 3);

      // Skinned GLB red quad rendered at center after GPU vertex skinning shifted it by +1
      expect(parsed.glbCenterPx[0], diag).toBeGreaterThan(0.35);
      expect(parsed.glbCenterPx[0], diag).toBeGreaterThan(parsed.glbCenterPx[2] * 2);

      // OBJ + MTL green triangle rendered at center
      expect(parsed.objCenterPx[1], diag).toBeGreaterThan(0.3);
      expect(parsed.objCenterPx[1], diag).toBeGreaterThan(parsed.objCenterPx[0] * 2);

      // Binary STL bounds
      expect(parsed.stlMinX, diag).toBeCloseTo(-1, 3);
      expect(parsed.stlMaxY, diag).toBeCloseTo(1, 3);

      // Directional shadow map: shadowed center floor must be noticeably darker than lit outer floor!
      expect(parsed.litFloor[0], diag).toBeGreaterThan(0.5);
      expect(parsed.shadowedFloor[0], diag).toBeLessThan(parsed.litFloor[0] * 0.7);
    } finally {
      rmSync(tmpDir, { recursive: true, force: true });
    }
  });
});
