/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 *
 * Ported from LÖVE 11.5 Lua scripts, which are:
 * Copyright (c) 2006-2024 LOVE Development Team
 * Licensed under the zlib License (see license.txt).
 */

// Port of love/src/modules/graphics/wrap_GraphicsShader.lua

const GLSL_VERSION: Record<string, { false: string; true: string }> = {
  glsl1: { false: "#version 120", true: "#version 100" },
  glsl3: { false: "#version 330 core", true: "#version 300 es" },
};

const GLSL_SYNTAX = `
#if !defined(GL_ES) && __VERSION__ < 140
	#define lowp
	#define mediump
	#define highp
#endif
#if defined(VERTEX) || __VERSION__ > 100 || defined(GL_FRAGMENT_PRECISION_HIGH)
	#define LOVE_HIGHP_OR_MEDIUMP highp
#else
	#define LOVE_HIGHP_OR_MEDIUMP mediump
#endif
#define number float
#define Image sampler2D
#define ArrayImage sampler2DArray
#define CubeImage samplerCube
#define VolumeImage sampler3D
#if __VERSION__ >= 300 && !defined(LOVE_GLSL1_ON_GLSL3)
	#define DepthImage sampler2DShadow
	#define DepthArrayImage sampler2DArrayShadow
	#define DepthCubeImage samplerCubeShadow
#endif
#define extern uniform
#if defined(GL_EXT_texture_array) && (!defined(GL_ES) || __VERSION__ > 100 || defined(GL_OES_gpu_shader5))
#define LOVE_EXT_TEXTURE_ARRAY_ENABLED
#extension GL_EXT_texture_array : enable
#endif
#ifdef GL_OES_texture_3D
#extension GL_OES_texture_3D : enable
#endif
#ifdef GL_OES_standard_derivatives
#extension GL_OES_standard_derivatives : enable
#endif`;

const GLSL_UNIFORMS = `
uniform LOVE_HIGHP_OR_MEDIUMP mat4 ViewSpaceFromLocal;
uniform LOVE_HIGHP_OR_MEDIUMP mat4 ClipSpaceFromView;
uniform LOVE_HIGHP_OR_MEDIUMP mat4 ClipSpaceFromLocal;
uniform LOVE_HIGHP_OR_MEDIUMP mat3 ViewNormalFromLocal;
uniform LOVE_HIGHP_OR_MEDIUMP vec4 love_ScreenSize;

#define TransformMatrix ViewSpaceFromLocal
#define ProjectionMatrix ClipSpaceFromView
#define TransformProjectionMatrix ClipSpaceFromLocal
#define NormalMatrix ViewNormalFromLocal`;

const GLSL_FUNCTIONS = `
#ifdef GL_ES
	#if __VERSION__ >= 300 || defined(LOVE_EXT_TEXTURE_ARRAY_ENABLED)
		precision lowp sampler2DArray;
	#endif
	#if __VERSION__ >= 300 || defined(GL_OES_texture_3D)
		precision lowp sampler3D;
	#endif
	#if __VERSION__ >= 300 && !defined(LOVE_GLSL1_ON_GLSL3)
		precision lowp sampler2DShadow;
		precision lowp samplerCubeShadow;
		precision lowp sampler2DArrayShadow;
	#endif
#endif

#if __VERSION__ >= 130 && !defined(LOVE_GLSL1_ON_GLSL3)
	#define Texel texture
#else
	#if __VERSION__ >= 130
		#define texture2D Texel
		#define texture3D Texel
		#define textureCube Texel
		#define texture2DArray Texel
		#define love_texture2D texture
		#define love_texture3D texture
		#define love_textureCube texture
		#define love_texture2DArray texture
	#else
		#define love_texture2D texture2D
		#define love_texture3D texture3D
		#define love_textureCube textureCube
		#define love_texture2DArray texture2DArray
	#endif
	vec4 Texel(sampler2D s, vec2 c) { return love_texture2D(s, c); }
	vec4 Texel(samplerCube s, vec3 c) { return love_textureCube(s, c); }
	#if __VERSION__ > 100 || defined(GL_OES_texture_3D)
		vec4 Texel(sampler3D s, vec3 c) { return love_texture3D(s, c); }
	#endif
	#if __VERSION__ >= 130 || defined(LOVE_EXT_TEXTURE_ARRAY_ENABLED)
		vec4 Texel(sampler2DArray s, vec3 c) { return love_texture2DArray(s, c); }
	#endif
	#ifdef PIXEL
		vec4 Texel(sampler2D s, vec2 c, float b) { return love_texture2D(s, c, b); }
		vec4 Texel(samplerCube s, vec3 c, float b) { return love_textureCube(s, c, b); }
		#if __VERSION__ > 100 || defined(GL_OES_texture_3D)
			vec4 Texel(sampler3D s, vec3 c, float b) { return love_texture3D(s, c, b); }
		#endif
		#if __VERSION__ >= 130 || defined(LOVE_EXT_TEXTURE_ARRAY_ENABLED)
			vec4 Texel(sampler2DArray s, vec3 c, float b) { return love_texture2DArray(s, c, b); }
		#endif
	#endif
	#define texture love_texture
#endif

float gammaToLinearPrecise(float c) {
	return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}
vec3 gammaToLinearPrecise(vec3 c) {
	bvec3 leq = lessThanEqual(c, vec3(0.04045));
	c.r = leq.r ? c.r / 12.92 : pow((c.r + 0.055) / 1.055, 2.4);
	c.g = leq.g ? c.g / 12.92 : pow((c.g + 0.055) / 1.055, 2.4);
	c.b = leq.b ? c.b / 12.92 : pow((c.b + 0.055) / 1.055, 2.4);
	return c;
}
vec4 gammaToLinearPrecise(vec4 c) { return vec4(gammaToLinearPrecise(c.rgb), c.a); }
float linearToGammaPrecise(float c) {
	return c < 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1.0 / 2.4) - 0.055;
}
vec3 linearToGammaPrecise(vec3 c) {
	bvec3 lt = lessThanEqual(c, vec3(0.0031308));
	c.r = lt.r ? c.r * 12.92 : 1.055 * pow(c.r, 1.0 / 2.4) - 0.055;
	c.g = lt.g ? c.g * 12.92 : 1.055 * pow(c.g, 1.0 / 2.4) - 0.055;
	c.b = lt.b ? c.b * 12.92 : 1.055 * pow(c.b, 1.0 / 2.4) - 0.055;
	return c;
}
vec4 linearToGammaPrecise(vec4 c) { return vec4(linearToGammaPrecise(c.rgb), c.a); }

mediump float gammaToLinearFast(mediump float c) { return c * (c * (c * 0.305306011 + 0.682171111) + 0.012522878); }
mediump vec3 gammaToLinearFast(mediump vec3 c) { return c * (c * (c * 0.305306011 + 0.682171111) + 0.012522878); }
mediump vec4 gammaToLinearFast(mediump vec4 c) { return vec4(gammaToLinearFast(c.rgb), c.a); }

mediump float linearToGammaFast(mediump float c) { return max(1.055 * pow(max(c, 0.0), 0.41666666) - 0.055, 0.0); }
mediump vec3 linearToGammaFast(mediump vec3 c) { return max(1.055 * pow(max(c, vec3(0.0)), vec3(0.41666666)) - 0.055, vec3(0.0)); }
mediump vec4 linearToGammaFast(mediump vec4 c) { return vec4(linearToGammaFast(c.rgb), c.a); }

#define gammaToLinear gammaToLinearFast
#define linearToGamma linearToGammaFast

#ifdef LOVE_GAMMA_CORRECT
	#define gammaCorrectColor gammaToLinear
	#define unGammaCorrectColor linearToGamma
	#define gammaCorrectColorPrecise gammaToLinearPrecise
	#define unGammaCorrectColorPrecise linearToGammaPrecise
	#define gammaCorrectColorFast gammaToLinearFast
	#define unGammaCorrectColorFast linearToGammaFast
#else
	#define gammaCorrectColor
	#define unGammaCorrectColor
	#define gammaCorrectColorPrecise
	#define unGammaCorrectColorPrecise
	#define gammaCorrectColorFast
	#define unGammaCorrectColorFast
#endif`;

const GLSL_STAGE = {
  VERTEX: {
    HEADER: `
#define love_Position gl_Position

#if __VERSION__ >= 130
	#define attribute in
	#define varying out
	#ifndef LOVE_GLSL1_ON_GLSL3
		#define love_VertexID gl_VertexID
		#define love_InstanceID gl_InstanceID
	#endif
#endif

#ifdef GL_ES
	uniform mediump float love_PointSize;
#endif`,
    FUNCTIONS: `
void setPointSize() {
#ifdef GL_ES
	gl_PointSize = love_PointSize;
#endif
}`,
    MAIN: `
attribute vec4 VertexPosition;
attribute vec4 VertexTexCoord;
attribute vec4 VertexColor;
attribute vec4 ConstantColor;

varying vec4 VaryingTexCoord;
varying vec4 VaryingColor;

vec4 position(mat4 clipSpaceFromLocal, vec4 localPosition);

void main() {
	VaryingTexCoord = VertexTexCoord;
	VaryingColor = gammaCorrectColor(VertexColor) * ConstantColor;
	setPointSize();
	love_Position = position(ClipSpaceFromLocal, VertexPosition);
}`,
    MAIN_CUSTOM: "",
  },
  PIXEL: {
    HEADER: `
#ifdef GL_ES
	precision mediump float;
#endif

#define love_MaxCanvases gl_MaxDrawBuffers

#if __VERSION__ >= 130
	#define varying in
	#ifdef LOVE_MULTI_CANVAS
		layout(location = 0) out vec4 love_Canvases[love_MaxCanvases];
		#define love_PixelColor love_Canvases[0]
	#else
		layout(location = 0) out vec4 love_PixelColor;
	#endif
#else
	#ifdef LOVE_MULTI_CANVAS
		#define love_Canvases gl_FragData
	#endif
	#define love_PixelColor gl_FragColor
#endif

#define love_PixelCoord (vec2(gl_FragCoord.x, (gl_FragCoord.y * love_ScreenSize.z) + love_ScreenSize.w))`,
    FUNCTIONS: `
uniform sampler2D love_VideoYChannel;
uniform sampler2D love_VideoCbChannel;
uniform sampler2D love_VideoCrChannel;

vec4 VideoTexel(vec2 texcoords) {
	vec3 yuv;
	yuv[0] = Texel(love_VideoYChannel, texcoords).r;
	yuv[1] = Texel(love_VideoCbChannel, texcoords).r;
	yuv[2] = Texel(love_VideoCrChannel, texcoords).r;
	yuv += vec3(-0.0627451017, -0.501960814, -0.501960814);

	vec4 color;
	color.r = dot(yuv, vec3(1.164,  0.000,  1.596));
	color.g = dot(yuv, vec3(1.164, -0.391, -0.813));
	color.b = dot(yuv, vec3(1.164,  2.018,  0.000));
	color.a = 1.0;

	return gammaCorrectColor(color);
}`,
    MAIN: `
uniform sampler2D MainTex;
varying LOVE_HIGHP_OR_MEDIUMP vec4 VaryingTexCoord;
varying mediump vec4 VaryingColor;

vec4 effect(vec4 vcolor, Image tex, vec2 texcoord, vec2 pixcoord);

void main() {
	love_PixelColor = effect(VaryingColor, MainTex, VaryingTexCoord.st, love_PixelCoord);
}`,
    MAIN_CUSTOM: `
varying LOVE_HIGHP_OR_MEDIUMP vec4 VaryingTexCoord;
varying mediump vec4 VaryingColor;

void effect();

void main() {
	effect();
}`,
  },
} as const;

function getLanguageTarget(code?: string): string | null {
  if (!code) return null;
  const match = code.match(/^\s*#pragma language (\w+)/);
  return match ? match[1] : "glsl1";
}

function createShaderStageCode(
  stage: "VERTEX" | "PIXEL",
  code: string,
  lang: string,
  gles: boolean,
  glsl1on3: boolean,
  gammacorrect: boolean,
  custom = false,
  multicanvas = false
): string {
  const versionMap = GLSL_VERSION[lang];
  const lines = [
    gles ? versionMap.true : versionMap.false,
    `#define ${stage} ${stage}`,
    glsl1on3 ? "#define LOVE_GLSL1_ON_GLSL3 1" : "",
    gammacorrect ? "#define LOVE_GAMMA_CORRECT 1" : "",
    multicanvas ? "#define LOVE_MULTI_CANVAS 1" : "",
    GLSL_SYNTAX,
    GLSL_STAGE[stage].HEADER,
    GLSL_UNIFORMS,
    GLSL_FUNCTIONS,
    GLSL_STAGE[stage].FUNCTIONS,
    custom ? GLSL_STAGE[stage].MAIN_CUSTOM : GLSL_STAGE[stage].MAIN,
    (lang === "glsl1" || glsl1on3) && !gles ? "#line 0" : "#line 1",
    code,
  ];
  return lines.join("\n");
}

function isVertexCode(code: string): boolean {
  return /vec4\s+position\s*\(/.test(code);
}

function isPixelCode(code: string): [boolean, boolean, boolean] {
  if (/vec4\s+effect\s*\(/.test(code)) {
    return [true, false, false];
  }
  if (/void\s+effect\s*\(/.test(code)) {
    return [true, true, code.includes("love_Canvases")];
  }
  return [false, false, false];
}

export function shaderCodeToGLSL(
  graphics: { getSupported(): Record<string, boolean>; isGammaCorrect(): boolean },
  gles: boolean,
  arg1?: string,
  arg2?: string
): [string | null, string | null] {
  let vertexcode: string | null = null;
  let pixelcode: string | null = null;
  let isCustomPixel = false;
  let isMultiCanvas = false;

  for (const arg of [arg1, arg2]) {
    if (!arg) continue;
    if (isVertexCode(arg)) vertexcode = arg;
    const [ispixel, custom, multi] = isPixelCode(arg);
    if (ispixel) {
      pixelcode = arg;
      isCustomPixel = custom;
      isMultiCanvas = multi;
    }
  }

  const supportsGLSL3 = Boolean(graphics.getSupported().glsl3);
  const gammacorrect = graphics.isGammaCorrect();

  const targetlang = getLanguageTarget(pixelcode ?? vertexcode ?? undefined);
  if (getLanguageTarget(vertexcode ?? pixelcode ?? undefined) !== targetlang) {
    throw new Error("vertex and pixel shader languages must match");
  }
  if (targetlang === "glsl3" && !supportsGLSL3) {
    throw new Error("GLSL 3 shaders are not supported on this system!");
  }
  if (targetlang !== null && !GLSL_VERSION[targetlang]) {
    throw new Error(`Invalid shader language: ${targetlang}`);
  }

  let lang = targetlang ?? "glsl1";
  let glsl1on3 = false;
  if (lang === "glsl1" && supportsGLSL3) {
    lang = "glsl3";
    glsl1on3 = true;
  }

  if (vertexcode) {
    vertexcode = createShaderStageCode("VERTEX", vertexcode, lang, gles, glsl1on3, gammacorrect);
  }
  if (pixelcode) {
    pixelcode = createShaderStageCode(
      "PIXEL",
      pixelcode,
      lang,
      gles,
      glsl1on3,
      gammacorrect,
      isCustomPixel,
      isMultiCanvas
    );
  }

  return [vertexcode, pixelcode];
}

export function transformGLSLErrorMessages(message: string): string {
  let shadertype = message.match(/Cannot compile (\w+) shader code/)?.[1];
  const compiling = shadertype !== undefined;
  if (!shadertype) {
    shadertype = message.match(/Error validating (\w+) shader/)?.[1];
  }
  if (!shadertype) return message;

  const prefix = compiling ? "Cannot compile " : "Error validating ";
  const lines = [`${prefix}${shadertype} shader code:`];

  for (const l of message.split("\n")) {
    let m = l.match(/^0\((\d+)\)\s*:\s*(\w+)[^:]+:\s*(.+)$/);
    let linenumber: string | undefined;
    let what: string | undefined;
    let msg: string | undefined;

    if (m) {
      [, linenumber, what, msg] = m;
    } else if ((m = l.match(/^\w+: 0:(\d+):\s*(\w+)\([^)]+\)\s*(.+)$/))) {
      [, linenumber, what, msg] = m;
    } else if ((m = l.match(/^(\w+): \d+:(\d+): (.+)$/))) {
      [, what, linenumber, msg] = m;
    } else if (l.startsWith("ERROR:")) {
      what = l;
    }

    if (linenumber && what && msg) {
      lines.push(`Line ${linenumber}: ${what}: ${msg}`);
    } else if (what) {
      lines.push(what);
    }
  }

  return lines.length === 1 ? message : lines.join("\n");
}

const DEFAULT_CODE = {
  vertex: `vec4 position(mat4 clipSpaceFromLocal, vec4 localPosition) {
	return clipSpaceFromLocal * localPosition;
}`,
  pixel: `vec4 effect(vec4 vcolor, Image tex, vec2 texcoord, vec2 pixcoord) {
	return Texel(tex, texcoord) * vcolor;
}`,
  videopixel: `void effect() {
	love_PixelColor = VideoTexel(VaryingTexCoord.xy) * VaryingColor;
}`,
  arraypixel: `uniform ArrayImage MainTex;
void effect() {
	love_PixelColor = Texel(MainTex, VaryingTexCoord.xyz) * VaryingColor;
}`,
};

export function initGraphicsShaders(graphics: any): void {
  graphics._shaderCodeToGLSL = (gles: boolean, arg1?: string, arg2?: string) =>
    shaderCodeToGLSL(graphics, gles, arg1, arg2);
  graphics._transformGLSLErrorMessages = transformGLSLErrorMessages;

  const langs = {
    glsl1: { target: "glsl1", gles: false },
    essl1: { target: "glsl1", gles: true },
    glsl3: { target: "glsl3", gles: false },
    essl3: { target: "glsl3", gles: true },
  } as const;

  const defaults: Record<string, Record<string, string>> = {};
  const defaultsGamma: Record<string, Record<string, string>> = {};

  for (const [lang, info] of Object.entries(langs)) {
    for (const gammacorrect of [false, true]) {
      const target = gammacorrect ? defaultsGamma : defaults;
      target[lang] = {
        vertex: createShaderStageCode("VERTEX", DEFAULT_CODE.vertex, info.target, info.gles, false, gammacorrect),
        pixel: createShaderStageCode("PIXEL", DEFAULT_CODE.pixel, info.target, info.gles, false, gammacorrect, false),
        videopixel: createShaderStageCode(
          "PIXEL",
          DEFAULT_CODE.videopixel,
          info.target,
          info.gles,
          false,
          gammacorrect,
          true
        ),
        arraypixel: createShaderStageCode(
          "PIXEL",
          DEFAULT_CODE.arraypixel,
          info.target,
          info.gles,
          false,
          gammacorrect,
          true
        ),
      };
    }
  }

  graphics._setDefaultShaderCode(defaults, defaultsGamma);
}
