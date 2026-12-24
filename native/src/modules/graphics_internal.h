/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#pragma once

#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/graphics/Graphics.h"
#include "modules/graphics/Font.h"
#include "modules/math/Transform.h"

#include <vector>

namespace lovejs
{

inline love::graphics::Graphics *gfxInstance()
{
	return love::Module::getInstance<love::graphics::Graphics>(love::Module::M_GRAPHICS);
}

inline love::Colorf readColorArg(const Args &args, size_t startIdx)
{
	if (args[startIdx].IsArray())
	{
		Napi::Array arr = args[startIdx].As<Napi::Array>();
		float r = arr.Length() > 0 ? arr.Get(uint32_t(0)).As<Napi::Number>().FloatValue() : 1.0f;
		float g = arr.Length() > 1 ? arr.Get(uint32_t(1)).As<Napi::Number>().FloatValue() : 1.0f;
		float b = arr.Length() > 2 ? arr.Get(uint32_t(2)).As<Napi::Number>().FloatValue() : 1.0f;
		float a = (arr.Length() > 3 && !arr.Get(uint32_t(3)).IsUndefined() && !arr.Get(uint32_t(3)).IsNull())
			? arr.Get(uint32_t(3)).As<Napi::Number>().FloatValue()
			: 1.0f;
		return love::Colorf(r, g, b, a);
	}

	float r = static_cast<float>(args.checkNumber(startIdx));
	float g = static_cast<float>(args.checkNumber(startIdx + 1));
	float b = static_cast<float>(args.checkNumber(startIdx + 2));
	float a = static_cast<float>(args.optNumber(startIdx + 3, 1.0));
	return love::Colorf(r, g, b, a);
}

inline std::vector<love::Vector2> readVerticesArg(const Args &args, size_t startIdx)
{
	std::vector<love::Vector2> verts;
	if (args[startIdx].IsArray())
	{
		Napi::Array arr = args[startIdx].As<Napi::Array>();
		uint32_t len = arr.Length();
		if (len % 2 != 0)
			throw love::Exception("Number of vertex components must be a multiple of two.");
		verts.reserve(len / 2);
		for (uint32_t i = 0; i < len; i += 2)
		{
			float x = arr.Get(i).As<Napi::Number>().FloatValue();
			float y = arr.Get(i + 1).As<Napi::Number>().FloatValue();
			verts.emplace_back(x, y);
		}
	}
	else if (args[startIdx].IsTypedArray())
	{
		Napi::Float32Array arr = args[startIdx].As<Napi::Float32Array>();
		size_t len = arr.ElementLength();
		if (len % 2 != 0)
			throw love::Exception("Number of vertex components must be a multiple of two.");
		verts.reserve(len / 2);
		for (size_t i = 0; i < len; i += 2)
			verts.emplace_back(arr[i], arr[i + 1]);
	}
	else
	{
		size_t count = args.length() - startIdx;
		if (count % 2 != 0)
			throw love::Exception("Number of vertex components must be a multiple of two.");
		verts.reserve(count / 2);
		for (size_t i = startIdx; i < args.length(); i += 2)
		{
			float x = static_cast<float>(args.checkNumber(i));
			float y = static_cast<float>(args.checkNumber(i + 1));
			verts.emplace_back(x, y);
		}
	}
	return verts;
}

inline void readColoredStringsArg(Napi::Env env, Napi::Value val, std::vector<love::graphics::Font::ColoredString> &out)
{
	if (val.IsArray())
	{
		Napi::Array arr = val.As<Napi::Array>();
		for (uint32_t i = 0; i + 1 < arr.Length(); i += 2)
		{
			Napi::Array colArr = arr.Get(i).As<Napi::Array>();
			float r = colArr.Length() > 0 ? colArr.Get(uint32_t(0)).As<Napi::Number>().FloatValue() : 1.0f;
			float g = colArr.Length() > 1 ? colArr.Get(uint32_t(1)).As<Napi::Number>().FloatValue() : 1.0f;
			float b = colArr.Length() > 2 ? colArr.Get(uint32_t(2)).As<Napi::Number>().FloatValue() : 1.0f;
			float a = (colArr.Length() > 3 && !colArr.Get(uint32_t(3)).IsUndefined() && !colArr.Get(uint32_t(3)).IsNull())
				? colArr.Get(uint32_t(3)).As<Napi::Number>().FloatValue()
				: 1.0f;
			std::string str = arr.Get(i + 1).ToString().Utf8Value();
			out.push_back({ str, love::Colorf(r, g, b, a) });
		}
	}
	else
	{
		std::string str = val.ToString().Utf8Value();
		out.push_back({ str, love::Colorf(1.0f, 1.0f, 1.0f, 1.0f) });
	}
	(void) env;
}

inline love::Matrix4 readTransformMatrixArg(Napi::Env env, const Args &args, size_t startIdx)
{
	if (!args.isNoneOrNil(startIdx) && isObject<love::math::Transform>(env, args[startIdx]))
		return args.checkObj<love::math::Transform>(startIdx)->getMatrix();

	float x = static_cast<float>(args.optNumber(startIdx + 0, 0.0));
	float y = static_cast<float>(args.optNumber(startIdx + 1, 0.0));
	float a = static_cast<float>(args.optNumber(startIdx + 2, 0.0));
	float sx = static_cast<float>(args.optNumber(startIdx + 3, 1.0));
	float sy = static_cast<float>(args.optNumber(startIdx + 4, sx));
	float ox = static_cast<float>(args.optNumber(startIdx + 5, 0.0));
	float oy = static_cast<float>(args.optNumber(startIdx + 6, 0.0));
	float kx = static_cast<float>(args.optNumber(startIdx + 7, 0.0));
	float ky = static_cast<float>(args.optNumber(startIdx + 8, 0.0));
	return love::Matrix4(x, y, a, sx, sy, ox, oy, kx, ky);
}

void registerGraphicsTextureTypes(Napi::Env env);
void registerGraphicsShaderType(Napi::Env env);
void registerGraphicsFontTextTypes(Napi::Env env);
void registerGraphicsSpriteBatchType(Napi::Env env);
void registerGraphicsMeshType(Napi::Env env);
void registerGraphicsParticleSystemType(Napi::Env env);
void registerGraphicsVideoType(Napi::Env env);

std::vector<MethodDef> getGraphicsFactoryMethodsA();
std::vector<MethodDef> getGraphicsFactoryMethodsB();
std::vector<MethodDef> getGraphicsFactoryMethodsC();
std::vector<MethodDef> getGraphicsVideoFactoryMethods();
std::vector<MethodDef> getGraphicsStateMethods();

} // namespace lovejs
