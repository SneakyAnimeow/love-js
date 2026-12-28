/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

export type LightType = "directional" | "point" | "spot";

export interface Light {
  id: number;
  type: LightType;
  position: [number, number, number];
  direction: [number, number, number];
  color: [number, number, number];
  intensity: number;
  range: number;
  innerAngle: number;
  outerAngle: number;
  enabled: boolean;
}

export interface FogConfig {
  enabled: boolean;
  color: [number, number, number];
  start: number;
  end: number;
}

export const MAX_LIGHTS = 8;

type Vec3Tuple = [number, number, number];

function isVec3Array(v: any): v is number[] {
  return Array.isArray(v) && v.length >= 3 && typeof v[0] === "number";
}

function readVec3(v: any, fallback: Vec3Tuple): Vec3Tuple {
  if (isVec3Array(v)) return [v[0], v[1], v[2]];
  return [fallback[0], fallback[1], fallback[2]];
}

function readColor(v: any, fallback: Vec3Tuple): Vec3Tuple {
  if (Array.isArray(v) && v.length >= 3) return [v[0], v[1], v[2]];
  return [fallback[0], fallback[1], fallback[2]];
}

function readNumber(v: any, fallback: number): number {
  return typeof v === "number" && Number.isFinite(v) ? v : fallback;
}

function readBool(v: any, fallback: boolean): boolean {
  return typeof v === "boolean" ? v : fallback;
}

/**
 * Collects and uploads dynamic lights, hemisphere ambient light, and fog.
 *
 * Until the user adds a light or calls clearLights(), a soft studio key light
 * and a hemisphere ambient setup are supplied so any 3-line scene is
 * immediately readable.
 */
export class LightManager {
  private lights: Light[] = [];
  private nextId = 1;
  private hasCustomLights = false;

  ambientSky: Vec3Tuple = [0.35, 0.4, 0.5];
  ambientGround: Vec3Tuple = [0.16, 0.14, 0.13];

  fog: FogConfig = {
    enabled: false,
    color: [0.6, 0.68, 0.78],
    start: 12,
    end: 60,
  };

  readonly defaultKeyLight: Light = {
    id: 0,
    type: "directional",
    position: [0, 0, 0],
    direction: [-0.5, -1.0, -0.6],
    color: [1, 0.98, 0.95],
    intensity: 2.2,
    range: 0,
    innerAngle: 0,
    outerAngle: 0,
    enabled: true,
  };

  private makeLight(type: LightType, fields: Partial<Light>): Light {
    return {
      id: this.nextId++,
      type,
      position: fields.position ? [...fields.position] as Vec3Tuple : [0, 0, 0],
      direction: fields.direction ? [...fields.direction] as Vec3Tuple : [0, -1, 0],
      color: fields.color ? [...fields.color] as Vec3Tuple : [1, 1, 1],
      intensity: fields.intensity ?? 1,
      range: fields.range ?? 10,
      innerAngle: fields.innerAngle ?? 20,
      outerAngle: fields.outerAngle ?? 30,
      enabled: fields.enabled ?? true,
    };
  }

  private pushLight(light: Light): Light {
    this.hasCustomLights = true;
    // Silently recycle the oldest light when the GPU budget is exhausted.
    if (this.lights.length >= MAX_LIGHTS) this.lights.shift();
    this.lights.push(light);
    return light;
  }

  addDirectionalLight(optionsOrDirection?: any, color?: any, intensity?: any): Light {
    if (optionsOrDirection && !Array.isArray(optionsOrDirection) && typeof optionsOrDirection === "object") {
      const o = optionsOrDirection;
      return this.pushLight(
        this.makeLight("directional", {
          direction: readVec3(o.direction, [0, -1, 0]),
          color: readColor(o.color, [1, 1, 1]),
          intensity: readNumber(o.intensity, 1),
          enabled: readBool(o.enabled, true),
        })
      );
    }

    return this.pushLight(
      this.makeLight("directional", {
        direction: readVec3(optionsOrDirection, [0, -1, 0]),
        color: readColor(color, [1, 1, 1]),
        intensity: readNumber(intensity, 1),
      })
    );
  }

  addPointLight(optionsOrPosition?: any, color?: any, intensity?: any, range?: any): Light {
    if (optionsOrPosition && !Array.isArray(optionsOrPosition) && typeof optionsOrPosition === "object") {
      const o = optionsOrPosition;
      return this.pushLight(
        this.makeLight("point", {
          position: readVec3(o.position, [0, 0, 0]),
          color: readColor(o.color, [1, 1, 1]),
          intensity: readNumber(o.intensity, 1),
          range: readNumber(o.range, 10),
          enabled: readBool(o.enabled, true),
        })
      );
    }

    return this.pushLight(
      this.makeLight("point", {
        position: readVec3(optionsOrPosition, [0, 0, 0]),
        color: readColor(color, [1, 1, 1]),
        intensity: readNumber(intensity, 1),
        range: readNumber(range, 10),
      })
    );
  }

  addSpotLight(
    optionsOrPosition?: any,
    direction?: any,
    color?: any,
    intensity?: any,
    range?: any,
    innerAngle?: any,
    outerAngle?: any
  ): Light {
    if (optionsOrPosition && !Array.isArray(optionsOrPosition) && typeof optionsOrPosition === "object") {
      const o = optionsOrPosition;
      return this.pushLight(
        this.makeLight("spot", {
          position: readVec3(o.position, [0, 0, 0]),
          direction: readVec3(o.direction, [0, -1, 0]),
          color: readColor(o.color, [1, 1, 1]),
          intensity: readNumber(o.intensity, 1),
          range: readNumber(o.range, 10),
          innerAngle: readNumber(o.innerAngle, 20),
          outerAngle: readNumber(o.outerAngle, 30),
          enabled: readBool(o.enabled, true),
        })
      );
    }

    return this.pushLight(
      this.makeLight("spot", {
        position: readVec3(optionsOrPosition, [0, 0, 0]),
        direction: readVec3(direction, [0, -1, 0]),
        color: readColor(color, [1, 1, 1]),
        intensity: readNumber(intensity, 1),
        range: readNumber(range, 10),
        innerAngle: readNumber(innerAngle, 20),
        outerAngle: readNumber(outerAngle, 30),
      })
    );
  }

  removeLight(lightOrId: number | Light): boolean {
    const id = typeof lightOrId === "number" ? lightOrId : lightOrId?.id;
    if (typeof id !== "number") return false;
    const idx = this.lights.findIndex((l) => l.id === id);
    if (idx === -1) return false;
    this.lights.splice(idx, 1);
    return true;
  }

  clearLights(): void {
    this.hasCustomLights = true;
    this.lights.length = 0;
  }

  /** Resets to the default studio lighting preset. */
  resetLights(): void {
    this.hasCustomLights = false;
    this.lights.length = 0;
  }

  getLights(): Light[] {
    if (!this.hasCustomLights) return [this.defaultKeyLight];
    return this.lights.slice();
  }

  setAmbientLight(
    skyR: number | number[],
    skyG?: number | number[],
    skyB?: number,
    groundR?: number,
    groundG?: number,
    groundB?: number
  ): this {
    if (Array.isArray(skyR)) {
      this.ambientSky = [skyR[0] ?? 0, skyR[1] ?? 0, skyR[2] ?? 0];
      if (Array.isArray(skyG)) {
        this.ambientGround = [skyG[0] ?? 0, skyG[1] ?? 0, skyG[2] ?? 0];
      } else {
        this.ambientGround = [
          this.ambientSky[0] * 0.4,
          this.ambientSky[1] * 0.4,
          this.ambientSky[2] * 0.4,
        ];
      }
      return this;
    }

    this.ambientSky = [skyR ?? 0, typeof skyG === "number" ? skyG : 0, skyB ?? 0];
    if (typeof groundR === "number" && typeof groundG === "number" && typeof groundB === "number") {
      this.ambientGround = [groundR, groundG, groundB];
    } else {
      this.ambientGround = [
        this.ambientSky[0] * 0.4,
        this.ambientSky[1] * 0.4,
        this.ambientSky[2] * 0.4,
      ];
    }
    return this;
  }

  setFog(
    colorOrConfig?: any,
    startOrG?: any,
    endOrB?: any,
    start?: any,
    end?: any
  ): this {
    if (colorOrConfig && typeof colorOrConfig === "object" && !Array.isArray(colorOrConfig)) {
      const o = colorOrConfig;
      this.fog = {
        enabled: readBool(o.enabled, true),
        color: readColor(o.color, this.fog.color),
        start: readNumber(o.start, this.fog.start),
        end: readNumber(o.end, this.fog.end),
      };
      return this;
    }

    if (Array.isArray(colorOrConfig)) {
      this.fog.color = readColor(colorOrConfig, this.fog.color);
      this.fog.start = readNumber(startOrG, this.fog.start);
      this.fog.end = readNumber(endOrB, this.fog.end);
      this.fog.enabled = true;
      return this;
    }

    if (typeof colorOrConfig === "number") {
      if (typeof startOrG === "number" && typeof endOrB === "number" && arguments.length >= 4) {
        // setFog(r, g, b, start, end)
        this.fog.color = [colorOrConfig, startOrG, endOrB];
        this.fog.start = readNumber(start, this.fog.start);
        this.fog.end = readNumber(end, this.fog.end);
      } else {
        // setFog(start, end)
        this.fog.start = colorOrConfig;
        this.fog.end = readNumber(startOrG, this.fog.end);
      }
      this.fog.enabled = true;
      return this;
    }

    this.fog.enabled = true;
    return this;
  }

  clearFog(): void {
    this.fog.enabled = false;
  }

  private hasUniform(shader: any, name: string): boolean {
    try {
      return typeof shader.hasUniform === "function" ? !!shader.hasUniform(name) : false;
    } catch {
      return false;
    }
  }

  applyToShader(shader: any): void {
    if (!shader || typeof shader.send !== "function") return;

    const lights = this.getLights();

    if (this.hasUniform(shader, "uLightCount")) {
      shader.send("uLightCount", lights.length);
    }

    const posType: number[] = [];
    const colorInt: number[] = [];
    const dirRange: number[] = [];
    const spotAngles: number[] = [];

    for (let i = 0; i < MAX_LIGHTS; i++) {
      const light = lights[i];
      if (light && light.enabled) {
        if (light.type === "directional") {
          posType.push(light.direction[0], light.direction[1], light.direction[2], 0);
        } else {
          posType.push(light.position[0], light.position[1], light.position[2], light.type === "spot" ? 2 : 1);
        }
        colorInt.push(light.color[0], light.color[1], light.color[2], light.intensity);
        dirRange.push(light.direction[0], light.direction[1], light.direction[2], light.range);

        const inner = (light.innerAngle * Math.PI) / 180;
        const outer = (light.outerAngle * Math.PI) / 180;
        let cosInner = Math.cos(inner);
        let cosOuter = Math.cos(outer);
        if (cosInner < cosOuter) {
          const tmp = cosInner;
          cosInner = cosOuter;
          cosOuter = tmp;
        }
        spotAngles.push(cosInner, cosOuter);
      } else {
        posType.push(0, 0, 0, 0);
        colorInt.push(0, 0, 0, 0);
        dirRange.push(0, 0, 0, 0);
        spotAngles.push(1, 0);
      }
    }

    if (this.hasUniform(shader, "uLightPosType")) shader.send("uLightPosType", posType);
    if (this.hasUniform(shader, "uLightColorInt")) shader.send("uLightColorInt", colorInt);
    if (this.hasUniform(shader, "uLightDirRange")) shader.send("uLightDirRange", dirRange);
    if (this.hasUniform(shader, "uLightSpotAngles")) shader.send("uLightSpotAngles", spotAngles);

    if (this.hasUniform(shader, "uAmbientSky")) shader.send("uAmbientSky", this.ambientSky);
    if (this.hasUniform(shader, "uAmbientGround")) shader.send("uAmbientGround", this.ambientGround);

    if (this.hasUniform(shader, "uFogEnabled")) {
      shader.send("uFogEnabled", this.fog.enabled ? 1 : 0);
    }
    if (this.hasUniform(shader, "uFogColor")) shader.send("uFogColor", this.fog.color);
    if (this.hasUniform(shader, "uFogStart")) shader.send("uFogStart", this.fog.start);
    if (this.hasUniform(shader, "uFogEnd")) shader.send("uFogEnd", this.fog.end);
  }
}
