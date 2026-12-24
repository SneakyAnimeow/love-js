/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "graphics_internal.h"

#include "modules/image/Image.h"
#include "modules/image/ImageData.h"

namespace lovejs
{

using namespace love::graphics;

static int readMipmap(const Args &args, Texture *t, size_t idx = 0)
{
	if (args.isNoneOrNil(idx))
		return 0;

	int mip = args.checkInt(idx) - 1;
	if (mip < 0 || mip >= t->getMipmapCount())
		throw love::Exception("Invalid mipmap index: %d", mip + 1);
	return mip;
}

// --- Texture methods ---

static napi_value w_Texture_getTextureType(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const char *str = nullptr;
		if (!Texture::getConstant(args.checkSelf<Texture>()->getTextureType(), str))
			throw love::Exception("Unknown texture type.");
		return Napi::String::New(env, str);
	});
}

static napi_value w_Texture_getWidth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *t = args.checkSelf<Texture>();
		return Napi::Number::New(env, t->getWidth(readMipmap(args, t)));
	});
}

static napi_value w_Texture_getHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *t = args.checkSelf<Texture>();
		return Napi::Number::New(env, t->getHeight(readMipmap(args, t)));
	});
}

static napi_value w_Texture_getDimensions(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *t = args.checkSelf<Texture>();
		int mip = readMipmap(args, t);
		return makeTuple(env, {
			Napi::Number::New(env, t->getWidth(mip)),
			Napi::Number::New(env, t->getHeight(mip)),
		});
	});
}

static napi_value w_Texture_getPixelWidth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *t = args.checkSelf<Texture>();
		return Napi::Number::New(env, t->getPixelWidth(readMipmap(args, t)));
	});
}

static napi_value w_Texture_getPixelHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *t = args.checkSelf<Texture>();
		return Napi::Number::New(env, t->getPixelHeight(readMipmap(args, t)));
	});
}

static napi_value w_Texture_getPixelDimensions(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *t = args.checkSelf<Texture>();
		int mip = readMipmap(args, t);
		return makeTuple(env, {
			Napi::Number::New(env, t->getPixelWidth(mip)),
			Napi::Number::New(env, t->getPixelHeight(mip)),
		});
	});
}

static napi_value w_Texture_getDPIScale(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Texture>()->getDPIScale());
	});
}

static napi_value w_Texture_getDepth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *t = args.checkSelf<Texture>();
		return Napi::Number::New(env, t->getDepth(readMipmap(args, t)));
	});
}

static napi_value w_Texture_getLayerCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Texture>()->getLayerCount());
	});
}

static napi_value w_Texture_getMipmapCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Texture>()->getMipmapCount());
	});
}

static napi_value w_Texture_getFormat(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const char *str = nullptr;
		if (!love::getConstant(args.checkSelf<Texture>()->getPixelFormat(), str))
			throw love::Exception("Unknown pixel format.");
		return Napi::String::New(env, str);
	});
}

static napi_value w_Texture_setFilter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *t = args.checkSelf<Texture>();
		Texture::Filter f = t->getFilter();
		f.min = checkEnum<Texture::FilterMode>(env, args[0], Texture::getConstant, "filter mode");
		f.mag = args.isNoneOrNil(1)
			? f.min
			: checkEnum<Texture::FilterMode>(env, args[1], Texture::getConstant, "filter mode");
		f.anisotropy = static_cast<float>(args.optNumber(2, 1.0));
		t->setFilter(f);
		return env.Undefined();
	});
}

static napi_value w_Texture_getFilter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const Texture::Filter &f = args.checkSelf<Texture>()->getFilter();
		const char *minStr = nullptr;
		const char *magStr = nullptr;
		if (!Texture::getConstant(f.min, minStr) || !Texture::getConstant(f.mag, magStr))
			throw love::Exception("Unknown filter mode.");
		return makeTuple(env, {
			Napi::String::New(env, minStr),
			Napi::String::New(env, magStr),
			Napi::Number::New(env, f.anisotropy),
		});
	});
}

static napi_value w_Texture_setMipmapFilter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *t = args.checkSelf<Texture>();
		Texture::Filter f = t->getFilter();
		if (args.isNoneOrNil(0))
			f.mipmap = Texture::FILTER_NONE;
		else
			f.mipmap = checkEnum<Texture::FilterMode>(env, args[0], Texture::getConstant, "filter mode");
		t->setFilter(f);
		t->setMipmapSharpness(static_cast<float>(args.optNumber(1, 0.0)));
		return env.Undefined();
	});
}

static napi_value w_Texture_getMipmapFilter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *t = args.checkSelf<Texture>();
		const char *str = nullptr;
		Napi::Value mode = Texture::getConstant(t->getFilter().mipmap, str)
			? Napi::Value(Napi::String::New(env, str))
			: Napi::Value(env.Null());
		return makeTuple(env, {
			mode,
			Napi::Number::New(env, t->getMipmapSharpness()),
		});
	});
}

static napi_value w_Texture_setWrap(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *t = args.checkSelf<Texture>();
		Texture::Wrap w;
		w.s = checkEnum<Texture::WrapMode>(env, args[0], Texture::getConstant, "wrap mode");
		w.t = args.isNoneOrNil(1)
			? w.s
			: checkEnum<Texture::WrapMode>(env, args[1], Texture::getConstant, "wrap mode");
		w.r = args.isNoneOrNil(2)
			? w.s
			: checkEnum<Texture::WrapMode>(env, args[2], Texture::getConstant, "wrap mode");
		return Napi::Boolean::New(env, t->setWrap(w));
	});
}

static napi_value w_Texture_getWrap(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const Texture::Wrap &w = args.checkSelf<Texture>()->getWrap();
		const char *s = nullptr, *t = nullptr, *r = nullptr;
		if (!Texture::getConstant(w.s, s) || !Texture::getConstant(w.t, t) || !Texture::getConstant(w.r, r))
			throw love::Exception("Unknown wrap mode.");
		return makeTuple(env, {
			Napi::String::New(env, s),
			Napi::String::New(env, t),
			Napi::String::New(env, r),
		});
	});
}

static napi_value w_Texture_setDepthSampleMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *t = args.checkSelf<Texture>();
		love::Optional<CompareMode> mode;
		if (!args.isNoneOrNil(0))
		{
			mode.hasValue = true;
			mode.value = checkEnum<CompareMode>(env, args[0], love::graphics::getConstant, "compare mode");
		}
		t->setDepthSampleMode(mode);
		return env.Undefined();
	});
}

static napi_value w_Texture_getDepthSampleMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::Optional<CompareMode> mode = args.checkSelf<Texture>()->getDepthSampleMode();
		if (!mode.hasValue)
			return env.Null();
		const char *str = nullptr;
		if (!love::graphics::getConstant(mode.value, str))
			throw love::Exception("Unknown compare mode.");
		return Napi::String::New(env, str);
	});
}

static napi_value w_Texture_isReadable(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<Texture>()->isReadable());
	});
}

// --- Image methods ---

static napi_value w_Image_replacePixels(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Image *img = args.checkSelf<Image>();
		love::image::ImageData *data = args.checkObj<love::image::ImageData>(0);

		int slice = img->getTextureType() != TEXTURE_2D ? args.optInt(1, 1) - 1 : 0;
		int mipmap = args.optInt(2, 1) - 1;
		int x = 0, y = 0;
		if (!args.isNoneOrNil(3))
		{
			x = args.checkInt(3);
			y = args.checkInt(4);
		}
		bool reloadmipmaps = args.optBool(5, img->getMipmapsType() == Image::MIPMAPS_GENERATED);

		img->replacePixels(data, slice, mipmap, x, y, reloadmipmaps);
		return env.Undefined();
	});
}

static napi_value w_Image_isCompressed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<Image>()->isCompressed());
	});
}

static napi_value w_Image_isFormatLinear(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<Image>()->isFormatLinear());
	});
}

// --- Canvas methods ---

static napi_value w_Canvas_newImageData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Canvas *canvas = args.checkSelf<Canvas>();
		love::image::Image *image = love::Module::getInstance<love::image::Image>(love::Module::M_IMAGE);
		if (image == nullptr)
			throw love::Exception("love.image must be loaded.");

		int slice = canvas->getTextureType() != TEXTURE_2D ? args.optInt(0, 1) - 1 : 0;
		int mipmap = args.optInt(1, 1) - 1;
		love::Rect rect = { 0, 0, canvas->getPixelWidth(), canvas->getPixelHeight() };
		if (!args.isNoneOrNil(2))
		{
			rect.x = args.checkInt(2);
			rect.y = args.checkInt(3);
			rect.w = args.checkInt(4);
			rect.h = args.checkInt(5);
		}

		love::image::ImageData *img = canvas->newImageData(image, slice, mipmap, rect);
		return pushNewObject(env, img, static_cast<int64_t>(img->getSize()));
	});
}

static napi_value w_Canvas_renderTo(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Canvas *canvas = args.checkSelf<Canvas>();
		if (!args[0].IsFunction())
			throw Napi::TypeError::New(env, "Bad argument #1: function expected");
		Napi::Function fn = args[0].As<Napi::Function>();

		Graphics *gfx = gfxInstance();
		if (gfx != nullptr)
		{
			Graphics::RenderTargets old = gfx->getCanvas();
			for (auto &c : old.colors)
				c.canvas->retain();
			if (old.depthStencil.canvas != nullptr)
				old.depthStencil.canvas->retain();

			auto restore = [&]() {
				gfx->setCanvas(old);
				for (auto &c : old.colors)
					c.canvas->release();
				if (old.depthStencil.canvas != nullptr)
					old.depthStencil.canvas->release();
			};

			gfx->setCanvas(Graphics::RenderTarget(canvas), 0);
			try
			{
				fn.Call({});
			}
			catch (...)
			{
				restore();
				throw;
			}
			restore();
		}
		return env.Undefined();
	});
}

static napi_value w_Canvas_getMSAA(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Canvas>()->getMSAA());
	});
}

static napi_value w_Canvas_getMipmapMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const char *str = nullptr;
		if (!Canvas::getConstant(args.checkSelf<Canvas>()->getMipmapMode(), str))
			throw love::Exception("Unknown mipmap mode.");
		return Napi::String::New(env, str);
	});
}

static napi_value w_Canvas_generateMipmaps(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<Canvas>()->generateMipmaps();
		return env.Undefined();
	});
}

// --- Quad methods ---

static napi_value w_Quad_setViewport(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Quad *quad = args.checkSelf<Quad>();
		Quad::Viewport v;
		v.x = args.checkNumber(0);
		v.y = args.checkNumber(1);
		v.w = args.checkNumber(2);
		v.h = args.checkNumber(3);
		if (args.isNoneOrNil(4))
			quad->setViewport(v);
		else
			quad->refresh(v, args.checkNumber(4), args.checkNumber(5));
		return env.Undefined();
	});
}

static napi_value w_Quad_getViewport(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Quad::Viewport v = args.checkSelf<Quad>()->getViewport();
		return makeTuple(env, {
			Napi::Number::New(env, v.x),
			Napi::Number::New(env, v.y),
			Napi::Number::New(env, v.w),
			Napi::Number::New(env, v.h),
		});
	});
}

static napi_value w_Quad_getTextureDimensions(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Quad *quad = args.checkSelf<Quad>();
		return makeTuple(env, {
			Napi::Number::New(env, quad->getTextureWidth()),
			Napi::Number::New(env, quad->getTextureHeight()),
		});
	});
}

void registerGraphicsTextureTypes(Napi::Env env)
{
	registerType(env, &Drawable::type, &love::Object::type, {});

	registerType(env, &Texture::type, &Drawable::type, {
		{ "getTextureType", w_Texture_getTextureType },
		{ "getWidth", w_Texture_getWidth },
		{ "getHeight", w_Texture_getHeight },
		{ "getDimensions", w_Texture_getDimensions },
		{ "getPixelWidth", w_Texture_getPixelWidth },
		{ "getPixelHeight", w_Texture_getPixelHeight },
		{ "getPixelDimensions", w_Texture_getPixelDimensions },
		{ "getDPIScale", w_Texture_getDPIScale },
		{ "getDepth", w_Texture_getDepth },
		{ "getLayerCount", w_Texture_getLayerCount },
		{ "getMipmapCount", w_Texture_getMipmapCount },
		{ "getFormat", w_Texture_getFormat },
		{ "setFilter", w_Texture_setFilter },
		{ "getFilter", w_Texture_getFilter },
		{ "setMipmapFilter", w_Texture_setMipmapFilter },
		{ "getMipmapFilter", w_Texture_getMipmapFilter },
		{ "setWrap", w_Texture_setWrap },
		{ "getWrap", w_Texture_getWrap },
		{ "setDepthSampleMode", w_Texture_setDepthSampleMode },
		{ "getDepthSampleMode", w_Texture_getDepthSampleMode },
		{ "isReadable", w_Texture_isReadable },
	});

	registerType(env, &Image::type, &Texture::type, {
		{ "replacePixels", w_Image_replacePixels },
		{ "isCompressed", w_Image_isCompressed },
		{ "isFormatLinear", w_Image_isFormatLinear },
	});

	registerType(env, &Canvas::type, &Texture::type, {
		{ "newImageData", w_Canvas_newImageData },
		{ "renderTo", w_Canvas_renderTo },
		{ "getMSAA", w_Canvas_getMSAA },
		{ "getMipmapMode", w_Canvas_getMipmapMode },
		{ "generateMipmaps", w_Canvas_generateMipmaps },
	});

	registerType(env, &Quad::type, &love::Object::type, {
		{ "setViewport", w_Quad_setViewport },
		{ "getViewport", w_Quad_getViewport },
		{ "getTextureDimensions", w_Quad_getTextureDimensions },
	});
}

} // namespace lovejs
