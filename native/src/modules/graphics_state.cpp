/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "graphics_internal.h"

#include "modules/graphics/Canvas.h"
#include "modules/graphics/Drawable.h"
#include "modules/graphics/Mesh.h"
#include "modules/graphics/Quad.h"
#include "modules/graphics/Shader.h"
#include "modules/graphics/Texture.h"
#include "modules/graphics/depthstencil.h"
#include "modules/graphics/vertex.h"
#include "modules/image/ImageData.h"

#include <algorithm>
#include <string>
#include <vector>

namespace lovejs
{

using namespace love::graphics;

template <typename E>
static const char *enumToString(E value, bool (*getter)(E, const char *&), const char *what)
{
	const char *str = nullptr;
	if (!getter(value, str))
		throw love::Exception("Unknown %s.", what);
	return str;
}

static napi_value w_draw(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		if (isObject<Quad>(env, args[1]))
		{
			Quad *quad = args.checkObj<Quad>(1);
			gfxInstance()->draw(args.checkObj<Texture>(0), quad, readTransformMatrixArg(env, args, 2));
		}
		else
		{
			gfxInstance()->draw(args.checkObj<Drawable>(0), readTransformMatrixArg(env, args, 1));
		}
		return env.Undefined();
	});
}

static napi_value w_drawLayer(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *texture = args.checkObj<Texture>(0);
		int layer = args.checkInt(1) - 1;
		if (isObject<Quad>(env, args[2]))
		{
			Quad *quad = args.checkObj<Quad>(2);
			gfxInstance()->drawLayer(texture, layer, quad, readTransformMatrixArg(env, args, 3));
		}
		else
		{
			gfxInstance()->drawLayer(texture, layer, readTransformMatrixArg(env, args, 2));
		}
		return env.Undefined();
	});
}

static napi_value w_drawInstanced(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *mesh = args.checkObj<Mesh>(0);
		int count = args.checkInt(1);
		gfxInstance()->drawInstanced(mesh, readTransformMatrixArg(env, args, 2), count);
		return env.Undefined();
	});
}

static napi_value w_points(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<love::Vector2> positions;
		std::vector<love::Colorf> colors;
		bool hasColors = false;

		if (args.length() == 0)
		{
			gfxInstance()->points(nullptr, nullptr, 0);
			return env.Undefined();
		}

		if (args.length() == 1 && args[0].IsArray())
		{
			Napi::Array arr = args[0].As<Napi::Array>();
			uint32_t len = arr.Length();
			Napi::Value first = len > 0 ? arr.Get(uint32_t(0)) : Napi::Value(env, nullptr);

			if (len > 0 && first.IsArray())
			{
				positions.reserve(len);
				colors.reserve(len);
				hasColors = true;

				auto readComponent = [&](Napi::Array p, uint32_t idx, float def) -> float {
					Napi::Value v = p.Get(idx);
					if (v.IsUndefined() || v.IsNull())
						return def;
					if (!v.IsNumber())
						throw Napi::TypeError::New(env, "Expected a number");
					float f = v.As<Napi::Number>().FloatValue();
					return f < 0.0f ? 0.0f : (f > 1.0f ? 1.0f : f);
				};

				for (uint32_t i = 0; i < len; i++)
				{
					Napi::Array p = arr.Get(i).As<Napi::Array>();
					Napi::Value xv = p.Get(uint32_t(0));
					Napi::Value yv = p.Get(uint32_t(1));
					if (!xv.IsNumber() || !yv.IsNumber())
						throw Napi::TypeError::New(env, "Expected numbers for point coordinates");
					positions.emplace_back(xv.As<Napi::Number>().FloatValue(), yv.As<Napi::Number>().FloatValue());
					colors.emplace_back(
						readComponent(p, 2, 1.0f),
						readComponent(p, 3, 1.0f),
						readComponent(p, 4, 1.0f),
						readComponent(p, 5, 1.0f));
				}
			}
			else
			{
				if (len % 2 != 0)
					throw love::Exception("Number of vertex components must be a multiple of two.");
				positions.reserve(len / 2);
				for (uint32_t i = 0; i < len; i += 2)
				{
					Napi::Value xv = arr.Get(i);
					Napi::Value yv = arr.Get(i + 1);
					if (!xv.IsNumber() || !yv.IsNumber())
						throw Napi::TypeError::New(env, "Expected numbers for point coordinates");
					positions.emplace_back(xv.As<Napi::Number>().FloatValue(), yv.As<Napi::Number>().FloatValue());
				}
			}
		}
		else
		{
			positions = readVerticesArg(args, 0);
		}

		gfxInstance()->points(positions.data(), hasColors ? colors.data() : nullptr, positions.size());
		return env.Undefined();
	});
}

static napi_value w_arc(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Graphics::DrawMode drawmode = checkEnum<Graphics::DrawMode>(
			env, args[0], Graphics::getConstant, "draw mode");

		size_t start = 1;
		Graphics::ArcMode arcmode = Graphics::ARC_PIE;
		if (args[1].IsString())
		{
			arcmode = checkEnum<Graphics::ArcMode>(
				env, args[1], Graphics::getConstant, "arc mode");
			start = 2;
		}

		float x = static_cast<float>(args.checkNumber(start + 0));
		float y = static_cast<float>(args.checkNumber(start + 1));
		float radius = static_cast<float>(args.checkNumber(start + 2));
		float angle1 = static_cast<float>(args.checkNumber(start + 3));
		float angle2 = static_cast<float>(args.checkNumber(start + 4));

		if (args.isNoneOrNil(start + 5))
			gfxInstance()->arc(drawmode, arcmode, x, y, radius, angle1, angle2);
		else
			gfxInstance()->arc(drawmode, arcmode, x, y, radius, angle1, angle2, args.checkInt(start + 5));

		return env.Undefined();
	});
}

static napi_value w_setCanvas(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Graphics *gfx = gfxInstance();
		gfx->stopDrawToStencilBuffer();

		if (args.length() == 0 || args.isNoneOrNil(0))
		{
			gfx->setCanvas();
			return env.Undefined();
		}

		Graphics::RenderTargets rts;
		auto addCanvas = [&](Napi::Value v) {
			Canvas *canvas = checkObject<Canvas>(env, v);
			rts.colors.emplace_back(canvas, 0, 0);
		};

		auto applyRenderTargetOptions = [&](Napi::Object obj) {
			Napi::Value single = obj.Get("canvas");
			if (!single.IsUndefined() && !single.IsNull() && isObject<Canvas>(env, single))
				addCanvas(single);

			Napi::Value color = obj.Get("color");
			if (!color.IsUndefined() && !color.IsNull())
			{
				if (color.IsArray())
				{
					Napi::Array arr = color.As<Napi::Array>();
					for (uint32_t i = 0; i < arr.Length(); i++)
						addCanvas(arr.Get(i));
				}
				else if (isObject<Canvas>(env, color))
				{
					addCanvas(color);
				}
			}

			Napi::Value canvases = obj.Get("canvases");
			if (canvases.IsArray())
			{
				Napi::Array arr = canvases.As<Napi::Array>();
				for (uint32_t i = 0; i < arr.Length(); i++)
					addCanvas(arr.Get(i));
			}

			// Also support numeric keys { 0: canvas0, 1: canvas1, depth: true }
			for (uint32_t i = 0; i < 8; i++)
			{
				Napi::Value indexed = obj.Get(i);
				if (!indexed.IsUndefined() && !indexed.IsNull() && isObject<Canvas>(env, indexed))
					addCanvas(indexed);
				else
					break;
			}

			Napi::Value depth = obj.Get("depth");
			if (depth.IsBoolean() && depth.As<Napi::Boolean>().Value())
				rts.temporaryRTFlags |= Graphics::TEMPORARY_RT_DEPTH;

			Napi::Value stencil = obj.Get("stencil");
			if (stencil.IsBoolean() && stencil.As<Napi::Boolean>().Value())
				rts.temporaryRTFlags |= Graphics::TEMPORARY_RT_STENCIL;

			Napi::Value ds = obj.Get("depthstencil");
			if (ds.IsUndefined() || ds.IsNull())
				ds = obj.Get("depthStencil");
			if (!ds.IsUndefined() && !ds.IsNull())
			{
				if (ds.IsBoolean())
				{
					if (ds.As<Napi::Boolean>().Value())
						rts.temporaryRTFlags |= (Graphics::TEMPORARY_RT_DEPTH | Graphics::TEMPORARY_RT_STENCIL);
				}
				else if (isObject<Canvas>(env, ds))
				{
					Canvas *dsCanvas = checkObject<Canvas>(env, ds);
					rts.depthStencil = Graphics::RenderTarget(dsCanvas, 0, 0);
				}
			}
		};

		if (args.length() == 1 && args[0].IsArray())
		{
			Napi::Array arr = args[0].As<Napi::Array>();
			uint32_t len = arr.Length();
			for (uint32_t i = 0; i < len; i++)
				addCanvas(arr.Get(i));
		}
		else if (args.length() == 1 && args[0].IsObject() && !isObject<Canvas>(env, args[0]))
		{
			applyRenderTargetOptions(args[0].As<Napi::Object>());
		}
		else
		{
			for (size_t i = 0; i < args.length(); i++)
			{
				if (isObject<Canvas>(env, args[i]))
					addCanvas(args[i]);
				else if (args[i].IsObject() && !args[i].IsArray())
					applyRenderTargetOptions(args[i].As<Napi::Object>());
				else if (!args[i].IsUndefined() && !args[i].IsNull())
					addCanvas(args[i]);
			}
		}

		if (rts.colors.empty() && rts.depthStencil.canvas == nullptr)
			gfx->setCanvas();
		else
			gfx->setCanvas(rts);
		return env.Undefined();
	});
}

static napi_value w_getCanvas(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Graphics::RenderTargets rts = gfxInstance()->getCanvas();
		if (rts.colors.empty() || rts.colors[0].canvas == nullptr)
			return env.Null();
		return pushObject(env, rts.colors[0].canvas);
	});
}

static napi_value w_setShader(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		if (args.isNoneOrNil(0))
			gfxInstance()->setShader();
		else
			gfxInstance()->setShader(args.checkObj<Shader>(0));
		return env.Undefined();
	});
}

static napi_value w_getShader(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Shader *shader = gfxInstance()->getShader();
		if (shader == nullptr)
			return env.Null();
		return pushObject(env, shader);
	});
}

static napi_value w_setScissor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		bool allNil = args.length() == 4
			&& args.isNoneOrNil(0) && args.isNoneOrNil(1)
			&& args.isNoneOrNil(2) && args.isNoneOrNil(3);

		if (args.length() == 0 || allNil)
		{
			gfxInstance()->setScissor();
			return env.Undefined();
		}

		love::Rect rect;
		rect.x = args.checkInt(0);
		rect.y = args.checkInt(1);
		rect.w = args.checkInt(2);
		rect.h = args.checkInt(3);
		if (rect.w < 0 || rect.h < 0)
			throw love::Exception("Can't set scissor with negative width and/or height.");
		gfxInstance()->setScissor(rect);
		return env.Undefined();
	});
}

static napi_value w_intersectScissor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::Rect rect;
		rect.x = args.checkInt(0);
		rect.y = args.checkInt(1);
		rect.w = args.checkInt(2);
		rect.h = args.checkInt(3);
		if (rect.w < 0 || rect.h < 0)
			throw love::Exception("Can't set scissor with negative width and/or height.");
		gfxInstance()->intersectScissor(rect);
		return env.Undefined();
	});
}

static napi_value w_getScissor(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		love::Rect rect;
		if (!gfxInstance()->getScissor(rect))
			return env.Null();
		return makeTuple(env, {
			Napi::Number::New(env, rect.x),
			Napi::Number::New(env, rect.y),
			Napi::Number::New(env, rect.w),
			Napi::Number::New(env, rect.h),
		});
	});
}

static napi_value w_stencil(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		if (!args[0].IsFunction())
			throw Napi::TypeError::New(env, "Bad argument #1: function expected");
		Napi::Function fn = args[0].As<Napi::Function>();

		StencilAction action = STENCIL_REPLACE;
		if (!args.isNoneOrNil(1))
			action = checkEnum<StencilAction>(env, args[1], love::graphics::getConstant, "stencil draw action");

		int value = args.optInt(2, 1);

		love::OptionalInt stencilClear(0);
		if (!args.isNoneOrNil(3))
		{
			Napi::Value v = args[3];
			if (v.IsBoolean())
			{
				if (v.As<Napi::Boolean>().Value())
					stencilClear.hasValue = false;
				else
					stencilClear.set(0);
			}
			else if (v.IsNumber())
				stencilClear.set(args.checkInt(3));
			else
				throw Napi::TypeError::New(env, "Bad argument #4: boolean or number expected");
		}

		Graphics *gfx = gfxInstance();
		if (stencilClear.hasValue)
			gfx->clear(OptionalColorf(), stencilClear, love::OptionalDouble());

		gfx->drawToStencilBuffer(action, value);
		try
		{
			fn.Call({});
		}
		catch (...)
		{
			gfx->stopDrawToStencilBuffer();
			throw;
		}
		gfx->stopDrawToStencilBuffer();
		return env.Undefined();
	});
}

static napi_value w_setStencilTest(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		if (args.isNoneOrNil(0))
		{
			gfxInstance()->setStencilTest();
			return env.Undefined();
		}
		CompareMode compare = checkEnum<CompareMode>(
			env, args[0], love::graphics::getConstant, "compare mode");
		int value = args.optInt(1, 0);
		gfxInstance()->setStencilTest(compare, value);
		return env.Undefined();
	});
}

static napi_value w_getStencilTest(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		CompareMode compare = COMPARE_ALWAYS;
		int value = 1;
		gfxInstance()->getStencilTest(compare, value);
		const char *str = enumToString(compare, love::graphics::getConstant, "compare mode");
		return makeTuple(env, {
			Napi::String::New(env, str),
			Napi::Number::New(env, value),
		});
	});
}

static napi_value w_setDepthMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		if (args.isNoneOrNil(0) && args.isNoneOrNil(1))
		{
			gfxInstance()->setDepthMode();
			return env.Undefined();
		}
		CompareMode compare = checkEnum<CompareMode>(
			env, args[0], love::graphics::getConstant, "compare mode");
		bool write = args.optBool(1, false);
		gfxInstance()->setDepthMode(compare, write);
		return env.Undefined();
	});
}

static napi_value w_getDepthMode(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		CompareMode compare = COMPARE_ALWAYS;
		bool write = false;
		gfxInstance()->getDepthMode(compare, write);
		const char *str = enumToString(compare, love::graphics::getConstant, "compare mode");
		return makeTuple(env, {
			Napi::String::New(env, str),
			Napi::Boolean::New(env, write),
		});
	});
}

static napi_value w_setMeshCullMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		CullMode mode = checkEnum<CullMode>(env, args[0], vertex::getConstant, "cull mode");
		gfxInstance()->setMeshCullMode(mode);
		return env.Undefined();
	});
}

static napi_value w_getMeshCullMode(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		CullMode mode = gfxInstance()->getMeshCullMode();
		const char *str = enumToString(mode, vertex::getConstant, "cull mode");
		return Napi::String::New(env, str);
	});
}

static napi_value w_setFrontFaceWinding(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		vertex::Winding winding = checkEnum<vertex::Winding>(
			env, args[0], vertex::getConstant, "vertex winding");
		gfxInstance()->setFrontFaceWinding(winding);
		return env.Undefined();
	});
}

static napi_value w_getFrontFaceWinding(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		vertex::Winding winding = gfxInstance()->getFrontFaceWinding();
		const char *str = enumToString(winding, vertex::getConstant, "vertex winding");
		return Napi::String::New(env, str);
	});
}

static napi_value w_setColorMask(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Graphics::ColorMask mask;
		if (!(args.length() <= 1 && args.isNoneOrNil(0)))
		{
			mask.r = args.checkBool(0);
			mask.g = args.checkBool(1);
			mask.b = args.checkBool(2);
			mask.a = args.checkBool(3);
		}
		gfxInstance()->setColorMask(mask);
		return env.Undefined();
	});
}

static napi_value w_getColorMask(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Graphics::ColorMask mask = gfxInstance()->getColorMask();
		return makeTuple(env, {
			Napi::Boolean::New(env, mask.r),
			Napi::Boolean::New(env, mask.g),
			Napi::Boolean::New(env, mask.b),
			Napi::Boolean::New(env, mask.a),
		});
	});
}

static napi_value w_setDefaultFilter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture::Filter f;
		f.min = checkEnum<Texture::FilterMode>(
			env, args[0], Texture::getConstant, "filter mode");
		if (args.isNoneOrNil(1))
			f.mag = f.min;
		else
			f.mag = checkEnum<Texture::FilterMode>(
				env, args[1], Texture::getConstant, "filter mode");
		f.anisotropy = static_cast<float>(args.optNumber(2, 1.0));
		gfxInstance()->setDefaultFilter(f);
		return env.Undefined();
	});
}

static napi_value w_getDefaultFilter(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		const Texture::Filter &f = gfxInstance()->getDefaultFilter();
		const char *minstr = enumToString(f.min, Texture::getConstant, "minification filter mode");
		const char *magstr = enumToString(f.mag, Texture::getConstant, "magnification filter mode");
		return makeTuple(env, {
			Napi::String::New(env, minstr),
			Napi::String::New(env, magstr),
			Napi::Number::New(env, f.anisotropy),
		});
	});
}

static napi_value w_setLineStyle(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Graphics::LineStyle style = checkEnum<Graphics::LineStyle>(
			env, args[0], Graphics::getConstant, "line style");
		gfxInstance()->setLineStyle(style);
		return env.Undefined();
	});
}

static napi_value w_getLineStyle(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Graphics::LineStyle style = gfxInstance()->getLineStyle();
		const char *str = enumToString(style, Graphics::getConstant, "line style");
		return Napi::String::New(env, str);
	});
}

static napi_value w_setLineJoin(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Graphics::LineJoin join = checkEnum<Graphics::LineJoin>(
			env, args[0], Graphics::getConstant, "line join");
		gfxInstance()->setLineJoin(join);
		return env.Undefined();
	});
}

static napi_value w_getLineJoin(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Graphics::LineJoin join = gfxInstance()->getLineJoin();
		const char *str = enumToString(join, Graphics::getConstant, "line join");
		return Napi::String::New(env, str);
	});
}

static napi_value w_setPointSize(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		gfxInstance()->setPointSize(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_getPointSize(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, gfxInstance()->getPointSize());
	});
}

static napi_value w_setWireframe(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		gfxInstance()->setWireframe(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_isWireframe(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, gfxInstance()->isWireframe());
	});
}

static napi_value w_applyTransform(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		gfxInstance()->applyTransform(args.checkObj<love::math::Transform>(0));
		return env.Undefined();
	});
}

static napi_value w_replaceTransform(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		gfxInstance()->replaceTransform(args.checkObj<love::math::Transform>(0));
		return env.Undefined();
	});
}

static napi_value w_transformPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::Vector2 p(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)));
		p = gfxInstance()->transformPoint(p);
		return makeTuple(env, {
			Napi::Number::New(env, p.x),
			Napi::Number::New(env, p.y),
		});
	});
}

static napi_value w_inverseTransformPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::Vector2 p(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)));
		p = gfxInstance()->inverseTransformPoint(p);
		return makeTuple(env, {
			Napi::Number::New(env, p.x),
			Napi::Number::New(env, p.y),
		});
	});
}

static napi_value w_getStackDepth(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, static_cast<double>(gfxInstance()->getStackDepth()));
	});
}

static napi_value w_getStats(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Graphics::Stats stats = gfxInstance()->getStats();
		Napi::Object obj = Napi::Object::New(env);
		obj.Set("drawcalls", Napi::Number::New(env, stats.drawCalls));
		obj.Set("drawcallsbatched", Napi::Number::New(env, stats.drawCallsBatched));
		obj.Set("canvasswitches", Napi::Number::New(env, stats.canvasSwitches));
		obj.Set("shaderswitches", Napi::Number::New(env, stats.shaderSwitches));
		obj.Set("canvases", Napi::Number::New(env, stats.canvases));
		obj.Set("images", Napi::Number::New(env, stats.images));
		obj.Set("fonts", Napi::Number::New(env, stats.fonts));
		obj.Set("texturememory", Napi::Number::New(env, static_cast<double>(stats.textureMemory)));
		return obj;
	});
}

static napi_value w_getSystemLimits(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		const Graphics::Capabilities &caps = gfxInstance()->getCapabilities();
		Napi::Object obj = Napi::Object::New(env);
		for (int i = 0; i < Graphics::LIMIT_MAX_ENUM; i++)
		{
			const char *name = nullptr;
			if (Graphics::getConstant(static_cast<Graphics::SystemLimit>(i), name))
				obj.Set(name, Napi::Number::New(env, caps.limits[i]));
		}
		return obj;
	});
}

static napi_value w_getCanvasFormats(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		bool hasReadable = args.length() > 0 && !args.isNoneOrNil(0);
		bool readable = hasReadable ? args.checkBool(0) : false;
		Graphics *gfx = gfxInstance();

		Napi::Object obj = Napi::Object::New(env);
		for (int i = 0; i < love::PIXELFORMAT_MAX_ENUM; i++)
		{
			love::PixelFormat format = static_cast<love::PixelFormat>(i);
			const char *name = nullptr;
			if (format == love::PIXELFORMAT_UNKNOWN
				|| !love::getConstant(format, name)
				|| love::isPixelFormatCompressed(format))
				continue;

			bool supported = hasReadable
				? gfx->isCanvasFormatSupported(format, readable)
				: gfx->isCanvasFormatSupported(format);
			obj.Set(name, Napi::Boolean::New(env, supported));
		}
		return obj;
	});
}

static napi_value w_getImageFormats(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Graphics *gfx = gfxInstance();
		Napi::Object obj = Napi::Object::New(env);
		for (int i = 0; i < love::PIXELFORMAT_MAX_ENUM; i++)
		{
			love::PixelFormat format = static_cast<love::PixelFormat>(i);
			const char *name = nullptr;
			if (format == love::PIXELFORMAT_UNKNOWN || !love::getConstant(format, name))
				continue;
			if (!love::image::ImageData::validPixelFormat(format)
				&& !love::isPixelFormatCompressed(format))
				continue;

			obj.Set(name, Napi::Boolean::New(env, gfx->isImageFormatSupported(format)));
		}
		return obj;
	});
}

static napi_value w_getTextureTypes(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		const Graphics::Capabilities &caps = gfxInstance()->getCapabilities();
		Napi::Object obj = Napi::Object::New(env);
		for (int i = 0; i < love::graphics::TEXTURE_MAX_ENUM; i++)
		{
			TextureType type = static_cast<TextureType>(i);
			const char *name = nullptr;
			if (Texture::getConstant(type, name))
				obj.Set(name, Napi::Boolean::New(env, caps.textureTypes[i]));
		}
		return obj;
	});
}

std::vector<MethodDef> getGraphicsStateMethods()
{
	return {
		{ "draw", w_draw },
		{ "drawLayer", w_drawLayer },
		{ "drawInstanced", w_drawInstanced },
		{ "points", w_points },
		{ "arc", w_arc },
		{ "setCanvas", w_setCanvas },
		{ "getCanvas", w_getCanvas },
		{ "setShader", w_setShader },
		{ "getShader", w_getShader },
		{ "setScissor", w_setScissor },
		{ "intersectScissor", w_intersectScissor },
		{ "getScissor", w_getScissor },
		{ "stencil", w_stencil },
		{ "setStencilTest", w_setStencilTest },
		{ "getStencilTest", w_getStencilTest },
		{ "setDepthMode", w_setDepthMode },
		{ "getDepthMode", w_getDepthMode },
		{ "setMeshCullMode", w_setMeshCullMode },
		{ "getMeshCullMode", w_getMeshCullMode },
		{ "setFrontFaceWinding", w_setFrontFaceWinding },
		{ "getFrontFaceWinding", w_getFrontFaceWinding },
		{ "setColorMask", w_setColorMask },
		{ "getColorMask", w_getColorMask },
		{ "setDefaultFilter", w_setDefaultFilter },
		{ "getDefaultFilter", w_getDefaultFilter },
		{ "setLineStyle", w_setLineStyle },
		{ "getLineStyle", w_getLineStyle },
		{ "setLineJoin", w_setLineJoin },
		{ "getLineJoin", w_getLineJoin },
		{ "setPointSize", w_setPointSize },
		{ "getPointSize", w_getPointSize },
		{ "setWireframe", w_setWireframe },
		{ "isWireframe", w_isWireframe },
		{ "applyTransform", w_applyTransform },
		{ "replaceTransform", w_replaceTransform },
		{ "transformPoint", w_transformPoint },
		{ "inverseTransformPoint", w_inverseTransformPoint },
		{ "getStackDepth", w_getStackDepth },
		{ "getStats", w_getStats },
		{ "getSystemLimits", w_getSystemLimits },
		{ "getCanvasFormats", w_getCanvasFormats },
		{ "getImageFormats", w_getImageFormats },
		{ "getTextureTypes", w_getTextureTypes },
	};
}

} // namespace lovejs
