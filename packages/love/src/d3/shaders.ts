/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

// GLSL shaders for the love.d3 module.
//
// Every shader is written using LÖVE 11.5's cross-platform GLSL dialect:
// LÖVE wraps these snippets with the appropriate `#version` header, defines
// `Image`, `CubeImage`, `Texel()`, `attribute`/`varying` aliases, and the
// `VertexPosition`, `VertexTexCoord`, `VertexColor` and `ConstantColor`
// attributes. Entry points are `position(mat4, vec4)` for vertex shaders and
// `effect(vec4, Image, vec2, vec2)` for pixel shaders.

export const PBR_VERTEX_SHADER = `
attribute vec3 VertexNormal;
attribute vec4 VertexJoints;
attribute vec4 VertexWeights;

uniform mat4 uModel;
uniform mat4 uViewProj;
uniform mat4 uNormalMat;
uniform float uFlipY;

uniform float uHasSkin;
uniform mat4 uJointMatrices[64];

uniform mat4 uLightViewProj;

varying vec3 vWorldPos;
varying vec3 vNormal;
varying vec4 vLightSpacePos;

vec4 position(mat4 transform_projection, vec4 vertex_position) {
    vec4 localPos = vertex_position;
    vec3 localNormal = VertexNormal;

    if (uHasSkin > 0.5) {
        ivec4 j = ivec4(clamp(VertexJoints, vec4(0.0), vec4(63.0)));
        vec4 w = VertexWeights;
        mat4 skinMat =
            w.x * uJointMatrices[j.x] +
            w.y * uJointMatrices[j.y] +
            w.z * uJointMatrices[j.z] +
            w.w * uJointMatrices[j.w];
        localPos = skinMat * vertex_position;
        localNormal = mat3(skinMat) * VertexNormal;
    }

    vec4 worldPos = uModel * localPos;
    vWorldPos = worldPos.xyz;
    vNormal = mat3(uNormalMat) * localNormal;
    vLightSpacePos = uLightViewProj * worldPos;

    vec4 clip = uViewProj * worldPos;
    clip.y *= uFlipY;
    return clip;
}
`;

export const PBR_PIXEL_SHADER = `
#define MAX_LIGHTS 8
#define D3_PI 3.14159265359

uniform vec3 uCameraPos;

uniform vec4 uBaseColor;
uniform float uMetallic;
uniform float uRoughness;
uniform vec3 uEmissive;
uniform float uAlphaCutoff;
uniform float uHasTexture;

uniform vec3 uAmbientSky;
uniform vec3 uAmbientGround;

uniform int uLightCount;
uniform vec4 uLightPosType[8];
uniform vec4 uLightColorInt[8];
uniform vec4 uLightDirRange[8];
uniform vec2 uLightSpotAngles[8];

uniform float uFogEnabled;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;

uniform float uTonemap;

uniform float uShadowEnabled;
uniform Image uShadowMap;
uniform float uShadowBias;
uniform float uShadowNormalBias;
uniform vec2 uShadowTexelSize;

varying LOVE_HIGHP_OR_MEDIUMP vec3 vWorldPos;
varying LOVE_HIGHP_OR_MEDIUMP vec3 vNormal;
varying LOVE_HIGHP_OR_MEDIUMP vec4 vLightSpacePos;

float unpackDepth24(vec3 rgb) {
    return (rgb.r * 255.0 * 65536.0 + rgb.g * 255.0 * 256.0 + rgb.b * 255.0) / 16777215.0;
}

float shadowTap(vec2 uv, float currentDepth) {
    float pcfDepth = unpackDepth24(Texel(uShadowMap, uv).rgb);
    return (currentDepth <= pcfDepth) ? 1.0 : 0.0;
}

float sampleShadowVisibility(vec4 lightSpacePos, vec3 N, vec3 L) {
    if (uShadowEnabled < 0.5) {
        return 1.0;
    }
    vec3 projCoords = lightSpacePos.xyz / max(lightSpacePos.w, 0.00001);
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0) {
        return 1.0;
    }
    float bias = max(uShadowBias * (1.0 - max(dot(N, L), 0.0)), uShadowBias * 0.5);
    float currentDepth = projCoords.z - bias;
    vec2 ts = uShadowTexelSize;
    vec2 uv = projCoords.xy;
    float lit = 0.0;
    lit += shadowTap(uv + vec2(-ts.x, -ts.y), currentDepth);
    lit += shadowTap(uv + vec2(  0.0, -ts.y), currentDepth);
    lit += shadowTap(uv + vec2( ts.x, -ts.y), currentDepth);
    lit += shadowTap(uv + vec2(-ts.x,   0.0), currentDepth);
    lit += shadowTap(uv,                      currentDepth);
    lit += shadowTap(uv + vec2( ts.x,   0.0), currentDepth);
    lit += shadowTap(uv + vec2(-ts.x,  ts.y), currentDepth);
    lit += shadowTap(uv + vec2(  0.0,  ts.y), currentDepth);
    lit += shadowTap(uv + vec2( ts.x,  ts.y), currentDepth);
    return lit / 9.0;
}

float distributionGGX(float NdotH, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float d = NdotH * NdotH * (a2 - 1.0) + 1.0;
    return a2 / max(D3_PI * d * d, 0.0000001);
}

float geometrySchlickGGX(float NdotX, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotX / max(NdotX * (1.0 - k) + k, 0.0000001);
}

float geometrySmith(float NdotV, float NdotL, float roughness) {
    return geometrySchlickGGX(NdotV, roughness) * geometrySchlickGGX(NdotL, roughness);
}

vec3 fresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (vec3(1.0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 acesFilm(vec3 x) {
    vec3 a = x * (2.51 * x + 0.03);
    vec3 b = x * (2.43 * x + 0.59) + 0.14;
    return clamp(a / max(b, vec3(0.00001)), 0.0, 1.0);
}

vec4 effect(vec4 color, Image tex, vec2 texture_coords, vec2 screen_coords) {
    vec4 base = uBaseColor;
    if (uHasTexture > 0.5) {
        base *= Texel(tex, texture_coords);
    }
    base *= color;

    if (uAlphaCutoff > 0.0 && base.a < uAlphaCutoff) {
        discard;
    }

    vec3 albedo = base.rgb;
#ifdef LOVE_GAMMA_CORRECT
    albedo = gammaToLinearPrecise(albedo);
#endif

    float roughness = clamp(uRoughness, 0.045, 1.0);
    float metallic = clamp(uMetallic, 0.0, 1.0);

    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) {
        N = -N;
    }
    vec3 V = normalize(uCameraPos - vWorldPos);

    vec3 F0 = mix(vec3(0.04), albedo, metallic);
    vec3 diffuseColor = albedo * (1.0 - metallic);

    vec3 Lo = vec3(0.0);
    float NdotV = max(dot(N, V), 0.0001);

    // Evaluate directional shadow visibility in uniform control flow outside
    // the light loop for compatibility with strict/software GLSL JIT drivers.
    float shadowVis0 = 1.0;
    if (uShadowEnabled > 0.5 && uLightCount > 0 && uLightPosType[0].w < 0.5) {
        vec3 L0 = normalize(-uLightPosType[0].xyz);
        shadowVis0 = sampleShadowVisibility(vLightSpacePos, N, L0);
    }

    for (int i = 0; i < MAX_LIGHTS; i++) {
        if (i >= uLightCount) {
            break;
        }

        vec4 posType = uLightPosType[i];
        vec4 colorInt = uLightColorInt[i];
        vec4 dirRange = uLightDirRange[i];

        vec3 L;
        float atten = 1.0;

        if (posType.w < 0.5) {
            // Directional light: posType.xyz is the travel direction.
            L = normalize(-posType.xyz);
        } else {
            // Point / spot light: posType.xyz is the world position.
            vec3 toLight = posType.xyz - vWorldPos;
            float dist = length(toLight);
            L = toLight / max(dist, 0.0001);

            float range = max(dirRange.w, 0.0001);
            float ratio = dist / range;
            float r2 = ratio * ratio;
            float window = clamp(1.0 - r2 * r2, 0.0, 1.0);
            window *= window;
            atten = window / max(dist * dist, 0.01);

            if (posType.w > 1.5) {
                // Spot light: dirRange.xyz is the beam direction, angles are cosines.
                vec3 spotDir = normalize(dirRange.xyz);
                float cosTheta = dot(-L, spotDir);
                vec2 angles = uLightSpotAngles[i];
                float spot = clamp((cosTheta - angles.y) / max(angles.x - angles.y, 0.0001), 0.0, 1.0);
                spot = spot * spot * (3.0 - 2.0 * spot);
                atten *= spot;
            }
        }

        float NdotL = max(dot(N, L), 0.0);
        if (NdotL > 0.0 && atten > 0.0) {
            float shadowVis = (i == 0 && posType.w < 0.5) ? shadowVis0 : 1.0;
            vec3 radiance = colorInt.rgb * colorInt.a * atten * shadowVis;
            vec3 H = normalize(V + L);
            float NdotH = max(dot(N, H), 0.0);
            float HdotV = max(dot(H, V), 0.0);

            float D = distributionGGX(NdotH, roughness);
            float G = geometrySmith(NdotV, NdotL, roughness);
            vec3 F = fresnelSchlick(HdotV, F0);

            vec3 specular = (D * G * F) / max(4.0 * NdotV * NdotL, 0.0001);
            vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);

            Lo += (kD * diffuseColor / D3_PI + specular) * radiance * NdotL;
        }
    }

    // Hemisphere ambient light keeps undersides from going pitch black.
    vec3 ambient = mix(uAmbientGround, uAmbientSky, 0.5 + 0.5 * N.y);
    vec3 ambientDiffuse = ambient * diffuseColor;
    vec3 ambientSpecular = ambient * F0 * (1.0 - roughness * 0.75);

    vec3 outColor = Lo + ambientDiffuse + ambientSpecular + uEmissive;

    float fogFactor = 0.0;
    if (uFogEnabled > 0.5) {
        float dist = length(uCameraPos - vWorldPos);
        fogFactor = clamp((dist - uFogStart) / max(uFogEnd - uFogStart, 0.0001), 0.0, 1.0);
    }

    if (uTonemap > 0.5) {
        outColor = acesFilm(outColor);
    } else {
        outColor = clamp(outColor, 0.0, 1.0);
    }

#ifdef LOVE_GAMMA_CORRECT
    vec3 fogCol = gammaToLinearPrecise(uFogColor);
    outColor = mix(outColor, fogCol, fogFactor);
    return vec4(outColor, base.a);
#else
    vec3 mapped = linearToGammaPrecise(outColor);
    mapped = mix(mapped, uFogColor, fogFactor);
    return vec4(mapped, base.a);
#endif
}
`;

export const UNLIT_VERTEX_SHADER = `
uniform mat4 uModel;
uniform mat4 uViewProj;
uniform float uFlipY;

varying vec3 vWorldPos;

vec4 position(mat4 transform_projection, vec4 vertex_position) {
    vec4 worldPos = uModel * vertex_position;
    vWorldPos = worldPos.xyz;

    vec4 clip = uViewProj * worldPos;
    clip.y *= uFlipY;
    return clip;
}
`;

export const UNLIT_PIXEL_SHADER = `
uniform vec3 uCameraPos;

uniform vec4 uBaseColor;
uniform float uHasTexture;
uniform float uAlphaCutoff;

uniform float uFogEnabled;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;

varying LOVE_HIGHP_OR_MEDIUMP vec3 vWorldPos;

vec4 effect(vec4 color, Image tex, vec2 texture_coords, vec2 screen_coords) {
    vec4 base = uBaseColor * color;
    if (uHasTexture > 0.5) {
        base *= Texel(tex, texture_coords);
    }

    if (uAlphaCutoff > 0.0 && base.a < uAlphaCutoff) {
        discard;
    }

    vec3 rgb = base.rgb;
#ifdef LOVE_GAMMA_CORRECT
    rgb = gammaToLinearPrecise(rgb);
#endif

    float fogFactor = 0.0;
    if (uFogEnabled > 0.5) {
        float dist = length(uCameraPos - vWorldPos);
        fogFactor = clamp((dist - uFogStart) / max(uFogEnd - uFogStart, 0.0001), 0.0, 1.0);
    }

#ifdef LOVE_GAMMA_CORRECT
    vec3 fogCol = gammaToLinearPrecise(uFogColor);
    rgb = mix(rgb, fogCol, fogFactor);
#else
    rgb = mix(rgb, uFogColor, fogFactor);
#endif

    return vec4(rgb, base.a);
}
`;

export const SKYBOX_VERTEX_SHADER = `
uniform mat4 uModel;
uniform mat4 uViewProj;
uniform float uFlipY;
uniform float uSkyOrtho;
uniform vec3 uSkyOrthoDir;

varying vec3 vDirection;

vec4 position(mat4 transform_projection, vec4 vertex_position) {
    if (uSkyOrtho > 0.5) {
        // Orthographic cameras have parallel view rays, so every pixel sees
        // the same sky direction. Fill the screen with that single color.
        vDirection = uSkyOrthoDir;
        return vec4(vertex_position.xy, 0.9999, 1.0);
    }

    // uModel holds the camera's world rotation. Treating the cube corner as a
    // direction (w = 0) centers the skybox at infinity regardless of the
    // camera's translation.
    vec3 dir = mat3(uModel) * vertex_position.xyz;
    vDirection = dir;

    vec4 clip = uViewProj * vec4(dir, 0.0);
    clip.y *= uFlipY;
    clip.z = clip.w * 0.9999;
    return clip;
}
`;

export const SKYBOX_PIXEL_SHADER = `
uniform CubeImage uSkybox;
uniform float uHasCubemap;

uniform vec3 uSkyZenith;
uniform vec3 uSkyHorizon;
uniform vec3 uSkyGround;
uniform vec3 uSkySunDir;
uniform vec3 uSkySunColor;

varying LOVE_HIGHP_OR_MEDIUMP vec3 vDirection;

vec4 effect(vec4 color, Image tex, vec2 texture_coords, vec2 screen_coords) {
    vec3 dir = normalize(vDirection);
    vec3 sky;

    if (uHasCubemap > 0.5) {
        sky = Texel(uSkybox, dir).rgb;
    } else {
        float h = dir.y;
        if (h >= 0.0) {
            float t = pow(clamp(h, 0.0, 1.0), 0.55);
            sky = mix(uSkyHorizon, uSkyZenith, t);
        } else {
            float t = pow(clamp(-h, 0.0, 1.0), 0.45);
            sky = mix(uSkyHorizon, uSkyGround, t);
        }

        // Soft sun bloom so the procedural sky has a focal point.
        vec3 sunDir = normalize(uSkySunDir);
        float sun = max(dot(dir, sunDir), 0.0);
        sky += uSkySunColor * (pow(sun, 128.0) * 0.9 + pow(sun, 12.0) * 0.18);
    }

    return vec4(sky, 1.0);
}
`;

export type ShaderKind = "pbr" | "unlit" | "skybox";

/**
 * Lazily compiles and caches the built-in d3 shaders.
 * Creating a ShaderCache allocates nothing on the GPU until a shader is
 * actually requested.
 */
export class ShaderCache {
  private love: any;
  private cache: Partial<Record<ShaderKind, any>> = {};

  constructor(love: any) {
    this.love = love;
  }

  private compile(pixel: string, vertex: string): any {
    const gfx = this.love.graphics;
    if (!gfx || typeof gfx.newShader !== "function") {
      throw new Error("love.graphics is not available; open the graphics module first.");
    }
    return gfx.newShader(pixel, vertex);
  }

  getPBR(): any {
    if (!this.cache.pbr) this.cache.pbr = this.compile(PBR_PIXEL_SHADER, PBR_VERTEX_SHADER);
    return this.cache.pbr;
  }

  getUnlit(): any {
    if (!this.cache.unlit) this.cache.unlit = this.compile(UNLIT_PIXEL_SHADER, UNLIT_VERTEX_SHADER);
    return this.cache.unlit;
  }

  getSkybox(): any {
    if (!this.cache.skybox) this.cache.skybox = this.compile(SKYBOX_PIXEL_SHADER, SKYBOX_VERTEX_SHADER);
    return this.cache.skybox;
  }

  get(kind: ShaderKind): any {
    if (kind === "pbr") return this.getPBR();
    if (kind === "unlit") return this.getUnlit();
    return this.getSkybox();
  }

  dispose(): void {
    for (const kind of Object.keys(this.cache) as ShaderKind[]) {
      const shader = this.cache[kind];
      if (shader && typeof shader.release === "function") {
        try {
          shader.release();
        } catch {
          // Ignore already-released objects.
        }
      }
      delete this.cache[kind];
    }
  }
}
