/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "graphics_internal.h"

#include "modules/graphics/Graphics.h"
#include "modules/graphics/opengl/Graphics.h"
#include "modules/graphics/Font.h"
#include "modules/graphics/Shader.h"
#include "modules/font/Font.h"
#include "modules/font/freetype/Font.h"

#include <cmath>

namespace lovejs
{

using namespace love::graphics;

static love::Colorf readColor(const Args &args, size_t startIdx)
{
	return readColorArg(args, startIdx);
}

static std::vector<love::Vector2> readVertices(const Args &args, size_t startIdx)
{
	return readVerticesArg(args, startIdx);
}

static void readColoredStrings(Napi::Env env, Napi::Value val, std::vector<Font::ColoredString> &out)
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
			float a = colArr.Length() > 3 ? colArr.Get(uint32_t(3)).As<Napi::Number>().FloatValue() : 1.0f;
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

static love::Matrix4 readTransformMatrix(const Args &args, size_t startIdx)
{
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

// --- Font methods ---

static napi_value w_Font_getHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Font>()->getHeight());
	});
}

static napi_value w_Font_getWidth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Font>()->getWidth(args.checkString(0)));
	});
}

// --- Graphics module functions ---

static napi_value w_setDefaultShaderCode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		for (int i = 0; i < 2; i++)
		{
			Napi::Object table = args[i].As<Napi::Object>();
			for (int lang = 0; lang < Shader::LANGUAGE_MAX_ENUM; lang++)
			{
				const char *langname = nullptr;
				if (!Shader::getConstant(static_cast<Shader::Language>(lang), langname))
					continue;
				if (!table.Has(langname))
					continue;
				Napi::Object entry = table.Get(langname).As<Napi::Object>();
				std::string vertex = entry.Get("vertex").As<Napi::String>().Utf8Value();
				std::string pixel = entry.Get("pixel").As<Napi::String>().Utf8Value();
				std::string videopixel = entry.Get("videopixel").As<Napi::String>().Utf8Value();
				std::string arraypixel = entry.Get("arraypixel").As<Napi::String>().Utf8Value();

				Graphics::defaultShaderCode[Shader::STANDARD_DEFAULT][lang][i].source[ShaderStage::STAGE_VERTEX] = vertex;
				Graphics::defaultShaderCode[Shader::STANDARD_DEFAULT][lang][i].source[ShaderStage::STAGE_PIXEL] = pixel;

				Graphics::defaultShaderCode[Shader::STANDARD_VIDEO][lang][i].source[ShaderStage::STAGE_VERTEX] = vertex;
				Graphics::defaultShaderCode[Shader::STANDARD_VIDEO][lang][i].source[ShaderStage::STAGE_PIXEL] = videopixel;

				Graphics::defaultShaderCode[Shader::STANDARD_ARRAY][lang][i].source[ShaderStage::STAGE_VERTEX] = vertex;
				Graphics::defaultShaderCode[Shader::STANDARD_ARRAY][lang][i].source[ShaderStage::STAGE_PIXEL] = arraypixel;
			}
		}
		return env.Undefined();
	});
}

static napi_value w_isActive(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, gfxInstance()->isActive());
	});
}

static napi_value w_isCreated(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, gfxInstance()->isCreated());
	});
}

static napi_value w_isGammaCorrect(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, love::graphics::isGammaCorrect());
	});
}

static napi_value w_getWidth(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, gfxInstance()->getWidth());
	});
}

static napi_value w_getHeight(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, gfxInstance()->getHeight());
	});
}

static napi_value w_getDimensions(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return makeTuple(env, {
			Napi::Number::New(env, gfxInstance()->getWidth()),
			Napi::Number::New(env, gfxInstance()->getHeight()),
		});
	});
}

static napi_value w_getPixelWidth(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, gfxInstance()->getPixelWidth());
	});
}

static napi_value w_getPixelHeight(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, gfxInstance()->getPixelHeight());
	});
}

static napi_value w_getPixelDimensions(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return makeTuple(env, {
			Napi::Number::New(env, gfxInstance()->getPixelWidth()),
			Napi::Number::New(env, gfxInstance()->getPixelHeight()),
		});
	});
}

static napi_value w_getDPIScale(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, gfxInstance()->getCurrentDPIScale());
	});
}

static napi_value w_getSupported(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		const Graphics::Capabilities &caps = gfxInstance()->getCapabilities();
		Napi::Object obj = Napi::Object::New(env);
		for (int i = 0; i < Graphics::FEATURE_MAX_ENUM; i++)
		{
			const char *name = nullptr;
			if (Graphics::getConstant(static_cast<Graphics::Feature>(i), name))
				obj.Set(name, Napi::Boolean::New(env, caps.features[i]));
		}
		return obj;
	});
}

static napi_value w_getRendererInfo(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		auto info = gfxInstance()->getRendererInfo();
		return makeTuple(env, {
			Napi::String::New(env, info.name),
			Napi::String::New(env, info.version),
			Napi::String::New(env, info.vendor),
			Napi::String::New(env, info.device),
		});
	});
}

static napi_value w_reset(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		gfxInstance()->reset();
		return env.Undefined();
	});
}

static napi_value w_clear(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		OptionalColorf color;
		love::OptionalInt stencil(0);
		love::OptionalDouble depth(1.0);

		if (args.length() == 0)
		{
			color.set(gfxInstance()->getBackgroundColor());
		}
		else if (args[0].IsNumber())
		{
			color.set(readColor(args, 0));
			if (!args.isNoneOrNil(4))
			{
				if (args[4].IsBoolean())
					stencil.hasValue = args.checkBool(4);
				else
					stencil.set(args.checkInt(4));
			}
			if (!args.isNoneOrNil(5))
			{
				if (args[5].IsBoolean())
					depth.hasValue = args.checkBool(5);
				else
					depth.set(args.checkNumber(5));
			}
		}
		else if (args[0].IsArray())
		{
			color.set(readColor(args, 0));
		}
		else if (args[0].IsBoolean() && !args.checkBool(0))
		{
			color.hasValue = false;
		}
		else
		{
			color.set(gfxInstance()->getBackgroundColor());
		}

		gfxInstance()->clear(color, stencil, depth);
		return env.Undefined();
	});
}

static napi_value w_present(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		gfxInstance()->present(nullptr);
		return env.Undefined();
	});
}

static napi_value w_setColor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		gfxInstance()->setColor(readColor(args, 0));
		return env.Undefined();
	});
}

static napi_value w_getColor(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		love::Colorf c = gfxInstance()->getColor();
		return makeTuple(env, {
			Napi::Number::New(env, c.r),
			Napi::Number::New(env, c.g),
			Napi::Number::New(env, c.b),
			Napi::Number::New(env, c.a),
		});
	});
}

static napi_value w_setBackgroundColor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		gfxInstance()->setBackgroundColor(readColor(args, 0));
		return env.Undefined();
	});
}

static napi_value w_getBackgroundColor(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		love::Colorf c = gfxInstance()->getBackgroundColor();
		return makeTuple(env, {
			Napi::Number::New(env, c.r),
			Napi::Number::New(env, c.g),
			Napi::Number::New(env, c.b),
			Napi::Number::New(env, c.a),
		});
	});
}

static napi_value w_setLineWidth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		gfxInstance()->setLineWidth(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_getLineWidth(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, gfxInstance()->getLineWidth());
	});
}

static napi_value w_setBlendMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto mode = checkEnum<Graphics::BlendMode>(env, args[0], Graphics::getConstant, "blend mode");
		Graphics::BlendAlpha alpha = Graphics::BLENDALPHA_MULTIPLY;
		if (!args.isNoneOrNil(1))
			alpha = checkEnum<Graphics::BlendAlpha>(env, args[1], Graphics::getConstant, "blend alpha mode");
		gfxInstance()->setBlendMode(mode, alpha);
		return env.Undefined();
	});
}

static napi_value w_getBlendMode(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Graphics::BlendAlpha alpha = Graphics::BLENDALPHA_MULTIPLY;
		Graphics::BlendMode mode = gfxInstance()->getBlendMode(alpha);
		const char *ms = "alpha", *as = "alphamultiply";
		Graphics::getConstant(mode, ms);
		Graphics::getConstant(alpha, as);
		return makeTuple(env, { Napi::String::New(env, ms), Napi::String::New(env, as) });
	});
}

static napi_value w_push(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Graphics::StackType st = Graphics::STACK_TRANSFORM;
		if (!args.isNoneOrNil(0))
			st = checkEnum<Graphics::StackType>(env, args[0], Graphics::getConstant, "graphics stack type");
		gfxInstance()->push(st);
		return env.Undefined();
	});
}

static napi_value w_pop(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		gfxInstance()->pop();
		return env.Undefined();
	});
}

static napi_value w_origin(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		gfxInstance()->origin();
		return env.Undefined();
	});
}

static napi_value w_translate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		gfxInstance()->translate(static_cast<float>(args.checkNumber(0)), static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

static napi_value w_rotate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		gfxInstance()->rotate(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_scale(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float sx = static_cast<float>(args.checkNumber(0));
		float sy = static_cast<float>(args.optNumber(1, sx));
		gfxInstance()->scale(sx, sy);
		return env.Undefined();
	});
}

static napi_value w_shear(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		gfxInstance()->shear(static_cast<float>(args.checkNumber(0)), static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

static napi_value w_rectangle(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto mode = checkEnum<Graphics::DrawMode>(env, args[0], Graphics::getConstant, "draw mode");
		float x = static_cast<float>(args.checkNumber(1));
		float y = static_cast<float>(args.checkNumber(2));
		float w = static_cast<float>(args.checkNumber(3));
		float h = static_cast<float>(args.checkNumber(4));
		if (args.isNoneOrNil(5))
		{
			gfxInstance()->rectangle(mode, x, y, w, h);
		}
		else
		{
			float rx = static_cast<float>(args.checkNumber(5));
			float ry = static_cast<float>(args.optNumber(6, rx));
			if (args.isNoneOrNil(7))
				gfxInstance()->rectangle(mode, x, y, w, h, rx, ry);
			else
				gfxInstance()->rectangle(mode, x, y, w, h, rx, ry, args.checkInt(7));
		}
		return env.Undefined();
	});
}

static napi_value w_circle(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto mode = checkEnum<Graphics::DrawMode>(env, args[0], Graphics::getConstant, "draw mode");
		float x = static_cast<float>(args.checkNumber(1));
		float y = static_cast<float>(args.checkNumber(2));
		float r = static_cast<float>(args.checkNumber(3));
		if (args.isNoneOrNil(4))
			gfxInstance()->circle(mode, x, y, r);
		else
			gfxInstance()->circle(mode, x, y, r, args.checkInt(4));
		return env.Undefined();
	});
}

static napi_value w_ellipse(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto mode = checkEnum<Graphics::DrawMode>(env, args[0], Graphics::getConstant, "draw mode");
		float x = static_cast<float>(args.checkNumber(1));
		float y = static_cast<float>(args.checkNumber(2));
		float rx = static_cast<float>(args.checkNumber(3));
		float ry = static_cast<float>(args.checkNumber(4));
		if (args.isNoneOrNil(5))
			gfxInstance()->ellipse(mode, x, y, rx, ry);
		else
			gfxInstance()->ellipse(mode, x, y, rx, ry, args.checkInt(5));
		return env.Undefined();
	});
}

static napi_value w_line(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto verts = readVertices(args, 0);
		gfxInstance()->polyline(verts.data(), verts.size());
		return env.Undefined();
	});
}

static napi_value w_polygon(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto mode = checkEnum<Graphics::DrawMode>(env, args[0], Graphics::getConstant, "draw mode");
		auto verts = readVertices(args, 1);
		if (verts.size() < 3)
			throw love::Exception("Need at least three vertices to draw a polygon.");
		verts.push_back(verts.front());
		gfxInstance()->polygon(mode, verts.data(), verts.size());
		return env.Undefined();
	});
}

static napi_value w_newFont(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int size = args.optInt(0, 12);
		Font *f = gfxInstance()->newDefaultFont(size, love::font::TrueTypeRasterizer::HINTING_NORMAL);
		return pushNewObject(env, f);
	});
}

static napi_value w_setNewFont(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int size = args.optInt(0, 12);
		Font *f = gfxInstance()->newDefaultFont(size, love::font::TrueTypeRasterizer::HINTING_NORMAL);
		gfxInstance()->setFont(f);
		return pushNewObject(env, f);
	});
}

static napi_value w_setFont(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		gfxInstance()->setFont(args.checkObj<Font>(0));
		return env.Undefined();
	});
}

static napi_value w_getFont(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return pushObject(env, gfxInstance()->getFont());
	});
}

static napi_value w_print(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<Font::ColoredString> str;
		readColoredStrings(env, args[0], str);

		if (isObject<Font>(env, args[1]))
		{
			Font *font = args.checkObj<Font>(1);
			love::Matrix4 m = readTransformMatrix(args, 2);
			gfxInstance()->print(str, font, m);
		}
		else
		{
			love::Matrix4 m = readTransformMatrix(args, 1);
			gfxInstance()->print(str, m);
		}
		return env.Undefined();
	});
}

static napi_value w_printf(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<Font::ColoredString> str;
		readColoredStrings(env, args[0], str);

		Font *font = nullptr;
		size_t idx = 1;
		if (isObject<Font>(env, args[1]))
		{
			font = args.checkObj<Font>(1);
			idx = 2;
		}

		float x = static_cast<float>(args.checkNumber(idx));
		float y = static_cast<float>(args.checkNumber(idx + 1));
		float wrap = static_cast<float>(args.checkNumber(idx + 2));
		Font::AlignMode align = Font::ALIGN_LEFT;
		if (!args.isNoneOrNil(idx + 3))
			align = checkEnum<Font::AlignMode>(env, args[idx + 3], Font::getConstant, "alignment");

		float a = static_cast<float>(args.optNumber(idx + 4, 0.0));
		float sx = static_cast<float>(args.optNumber(idx + 5, 1.0));
		float sy = static_cast<float>(args.optNumber(idx + 6, sx));
		float ox = static_cast<float>(args.optNumber(idx + 7, 0.0));
		float oy = static_cast<float>(args.optNumber(idx + 8, 0.0));
		float kx = static_cast<float>(args.optNumber(idx + 9, 0.0));
		float ky = static_cast<float>(args.optNumber(idx + 10, 0.0));
		love::Matrix4 m(x, y, a, sx, sy, ox, oy, kx, ky);

		if (font != nullptr)
			gfxInstance()->printf(str, font, wrap, align, m);
		else
			gfxInstance()->printf(str, wrap, align, m);
		return env.Undefined();
	});
}

Napi::Object openGraphics(Napi::Env env)
{
	// Ensure love.font backend is available so default fonts and print/printf work.
	if (love::Module::getInstance<love::font::Font>(love::Module::M_FONT) == nullptr)
	{
		auto *fontMod = new love::font::freetype::Font();
		love::Module::registerInstance(fontMod);
	}

	Graphics *inst = gfxInstance();
	if (inst == nullptr)
		inst = new opengl::Graphics();

	registerGraphicsTextureTypes(env);
	registerGraphicsShaderType(env);
	registerGraphicsFontTextTypes(env);
	registerGraphicsSpriteBatchType(env);
	registerGraphicsMeshType(env);
	registerGraphicsParticleSystemType(env);
	registerGraphicsVideoType(env);

	std::vector<MethodDef> methods = {
		{ "_setDefaultShaderCode", w_setDefaultShaderCode },
		{ "isActive", w_isActive },
		{ "isCreated", w_isCreated },
		{ "isGammaCorrect", w_isGammaCorrect },
		{ "getWidth", w_getWidth },
		{ "getHeight", w_getHeight },
		{ "getDimensions", w_getDimensions },
		{ "getPixelWidth", w_getPixelWidth },
		{ "getPixelHeight", w_getPixelHeight },
		{ "getPixelDimensions", w_getPixelDimensions },
		{ "getDPIScale", w_getDPIScale },
		{ "getSupported", w_getSupported },
		{ "getRendererInfo", w_getRendererInfo },
		{ "reset", w_reset },
		{ "clear", w_clear },
		{ "present", w_present },
		{ "setColor", w_setColor },
		{ "getColor", w_getColor },
		{ "setBackgroundColor", w_setBackgroundColor },
		{ "getBackgroundColor", w_getBackgroundColor },
		{ "setLineWidth", w_setLineWidth },
		{ "getLineWidth", w_getLineWidth },
		{ "setBlendMode", w_setBlendMode },
		{ "getBlendMode", w_getBlendMode },
		{ "push", w_push },
		{ "pop", w_pop },
		{ "origin", w_origin },
		{ "translate", w_translate },
		{ "rotate", w_rotate },
		{ "scale", w_scale },
		{ "shear", w_shear },
		{ "rectangle", w_rectangle },
		{ "circle", w_circle },
		{ "ellipse", w_ellipse },
		{ "line", w_line },
		{ "polygon", w_polygon },
		{ "setFont", w_setFont },
		{ "getFont", w_getFont },
		{ "print", w_print },
		{ "printf", w_printf },
	};

	auto appendMethods = [&](const std::vector<MethodDef> &extra) {
		methods.insert(methods.end(), extra.begin(), extra.end());
	};
	appendMethods(getGraphicsFactoryMethodsA());
	appendMethods(getGraphicsFactoryMethodsB());
	appendMethods(getGraphicsFactoryMethodsC());
	appendMethods(getGraphicsVideoFactoryMethods());
	appendMethods(getGraphicsStateMethods());

	return registerModule(env, inst, "graphics", methods);
}

} // namespace lovejs
