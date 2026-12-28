/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

export interface MaterialOptions {
  baseColor?: [number, number, number, number?];
  color?: [number, number, number, number?];
  metallic?: number;
  roughness?: number;
  emissive?: [number, number, number];
  texture?: any;
  unlit?: boolean;
  alphaCutoff?: number;
  doubleSided?: boolean;
  wireframe?: boolean;
  shader?: any;
}

function toRGBA(
  color: [number, number, number, number?] | undefined,
  fallback: [number, number, number, number]
): [number, number, number, number] {
  if (!color) return fallback;
  return [
    color[0] ?? fallback[0],
    color[1] ?? fallback[1],
    color[2] ?? fallback[2],
    color[3] ?? 1,
  ];
}

/**
 * Surface description for d3 meshes and primitives.
 */
export class Material {
  baseColor: [number, number, number, number] = [1, 1, 1, 1];
  metallic: number = 0.0;
  roughness: number = 0.6;
  emissive: [number, number, number] = [0, 0, 0];
  texture: any = null;
  unlit: boolean = false;
  alphaCutoff: number = 0.0;
  doubleSided: boolean = false;
  wireframe: boolean = false;
  shader: any = null;

  constructor(options?: MaterialOptions) {
    if (!options) return;

    if (options.baseColor !== undefined) {
      this.baseColor = toRGBA(options.baseColor, this.baseColor);
    } else if (options.color !== undefined) {
      this.baseColor = toRGBA(options.color, this.baseColor);
    }

    if (options.metallic !== undefined) this.metallic = options.metallic;
    if (options.roughness !== undefined) this.roughness = options.roughness;
    if (options.emissive !== undefined) {
      this.emissive = [options.emissive[0] ?? 0, options.emissive[1] ?? 0, options.emissive[2] ?? 0];
    }
    if (options.texture !== undefined) this.texture = options.texture;
    if (options.unlit !== undefined) this.unlit = !!options.unlit;
    if (options.alphaCutoff !== undefined) this.alphaCutoff = options.alphaCutoff;
    if (options.doubleSided !== undefined) this.doubleSided = !!options.doubleSided;
    if (options.wireframe !== undefined) this.wireframe = !!options.wireframe;
    if (options.shader !== undefined) this.shader = options.shader;
  }

  setColor(r: number, g: number, b: number, a: number = 1): this {
    this.baseColor = [r, g, b, a];
    return this;
  }

  setTexture(img: any): this {
    this.texture = img ?? null;
    return this;
  }

  setMetallic(m: number): this {
    this.metallic = m;
    return this;
  }

  setRoughness(r: number): this {
    this.roughness = r;
    return this;
  }

  setEmissive(r: number, g: number, b: number): this {
    this.emissive = [r, g, b];
    return this;
  }

  setUnlit(enabled: boolean): this {
    this.unlit = !!enabled;
    return this;
  }

  setAlphaCutoff(cutoff: number): this {
    this.alphaCutoff = cutoff;
    return this;
  }

  setDoubleSided(enabled: boolean): this {
    this.doubleSided = !!enabled;
    return this;
  }

  clone(): Material {
    const copy = new Material();
    copy.baseColor = [this.baseColor[0], this.baseColor[1], this.baseColor[2], this.baseColor[3]];
    copy.metallic = this.metallic;
    copy.roughness = this.roughness;
    copy.emissive = [this.emissive[0], this.emissive[1], this.emissive[2]];
    copy.texture = this.texture;
    copy.unlit = this.unlit;
    copy.alphaCutoff = this.alphaCutoff;
    copy.doubleSided = this.doubleSided;
    copy.wireframe = this.wireframe;
    copy.shader = this.shader;
    return copy;
  }
}
