/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/font/Font.h"
#include "modules/font/Rasterizer.h"
#include "modules/font/GlyphData.h"
#include "modules/font/TrueTypeRasterizer.h"
#include "modules/font/BMFontRasterizer.h"
#include "modules/font/ImageRasterizer.h"
#include "modules/font/freetype/Font.h"
#include "modules/image/Image.h"
#include "modules/image/ImageData.h"
#include "modules/filesystem/Filesystem.h"
#include "modules/filesystem/FileData.h"
#include "common/Data.h"
#include "common/pixelformat.h"

#include <vector>

namespace lovejs
{

using namespace love::font;

static Font *fontInstance()
{
	return love::Module::getInstance<Font>(love::Module::M_FONT);
}

struct ReleaseList
{
	std::vector<love::Object *> objects;

	~ReleaseList()
	{
		for (love::Object *o : objects)
			if (o != nullptr)
				o->release();
	}

	void add(love::Object *o)
	{
		if (o != nullptr)
			objects.push_back(o);
	}
};

static love::filesystem::Filesystem *filesystemInstance()
{
	auto *fs = love::Module::getInstance<love::filesystem::Filesystem>(love::Module::M_FILESYSTEM);
	if (fs == nullptr)
		throw love::Exception("love.filesystem must be loaded.");
	return fs;
}

static love::image::Image *imageModuleInstance()
{
	auto *img = love::Module::getInstance<love::image::Image>(love::Module::M_IMAGE);
	if (img == nullptr)
		throw love::Exception("love.image must be loaded.");
	return img;
}

// Resolves a filename, FileData, or generic Data argument into a love::Data*.
// Any objects created/owned while resolving are added to `owned`.
static love::Data *resolveFontSource(Napi::Env env, const Args &args, size_t idx, ReleaseList &owned, love::filesystem::FileData **outFileData)
{
	if (outFileData != nullptr)
		*outFileData = nullptr;

	if (args[idx].IsString())
	{
		std::string path = args.checkString(idx);
		love::filesystem::FileData *fd = filesystemInstance()->read(path.c_str());
		if (fd == nullptr)
			throw love::Exception("Could not open font file: %s", path.c_str());
		owned.add(fd);
		if (outFileData != nullptr)
			*outFileData = fd;
		return fd;
	}

	if (isObject<love::filesystem::FileData>(env, args[idx]))
	{
		love::filesystem::FileData *fd = args.checkObj<love::filesystem::FileData>(idx);
		if (outFileData != nullptr)
			*outFileData = fd;
		return fd;
	}

	if (isObject<love::Data>(env, args[idx]))
		return args.checkObj<love::Data>(idx);

	throw Napi::TypeError::New(env, "Expected filename or Data");
}

static love::filesystem::FileData *ensureFileData(love::Data *data, love::filesystem::FileData *fd, ReleaseList &owned, const char *filename)
{
	if (fd != nullptr)
		return fd;

	love::filesystem::FileData *created = filesystemInstance()->newFileData(data->getData(), data->getSize(), filename);
	owned.add(created);
	return created;
}

static love::image::ImageData *resolveImageData(Napi::Env env, Napi::Value val, ReleaseList &owned)
{
	if (isObject<love::image::ImageData>(env, val))
		return checkObject<love::image::ImageData>(env, val);

	if (val.IsString())
	{
		std::string path = val.As<Napi::String>().Utf8Value();
		love::filesystem::FileData *fd = filesystemInstance()->read(path.c_str());
		if (fd == nullptr)
			throw love::Exception("Could not open image file: %s", path.c_str());
		owned.add(fd);
		love::image::ImageData *id = imageModuleInstance()->newImageData(fd);
		owned.add(id);
		return id;
	}

	if (isObject<love::Data>(env, val))
	{
		love::Data *data = checkObject<love::Data>(env, val);
		love::image::ImageData *id = imageModuleInstance()->newImageData(data);
		owned.add(id);
		return id;
	}

	throw Napi::TypeError::New(env, "Expected ImageData, filename, or Data");
}

// --- GlyphData methods ---

static napi_value w_GlyphData_getWidth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		GlyphData *g = args.checkSelf<GlyphData>();
		return Napi::Number::New(env, g->getWidth());
	});
}

static napi_value w_GlyphData_getHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		GlyphData *g = args.checkSelf<GlyphData>();
		return Napi::Number::New(env, g->getHeight());
	});
}

static napi_value w_GlyphData_getDimensions(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		GlyphData *g = args.checkSelf<GlyphData>();
		return makeTuple(env, {
			Napi::Number::New(env, g->getWidth()),
			Napi::Number::New(env, g->getHeight()),
		});
	});
}

static napi_value w_GlyphData_getGlyph(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		GlyphData *g = args.checkSelf<GlyphData>();
		return Napi::Number::New(env, static_cast<double>(g->getGlyph()));
	});
}

static napi_value w_GlyphData_getGlyphString(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		GlyphData *g = args.checkSelf<GlyphData>();
		return Napi::String::New(env, g->getGlyphString());
	});
}

static napi_value w_GlyphData_getAdvance(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		GlyphData *g = args.checkSelf<GlyphData>();
		return Napi::Number::New(env, g->getAdvance());
	});
}

static napi_value w_GlyphData_getBearing(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		GlyphData *g = args.checkSelf<GlyphData>();
		return makeTuple(env, {
			Napi::Number::New(env, g->getBearingX()),
			Napi::Number::New(env, g->getBearingY()),
		});
	});
}

static napi_value w_GlyphData_getBoundingBox(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		GlyphData *g = args.checkSelf<GlyphData>();
		int minX = g->getMinX();
		int minY = g->getMinY();
		int maxX = g->getMaxX();
		int maxY = g->getMaxY();
		return makeTuple(env, {
			Napi::Number::New(env, minX),
			Napi::Number::New(env, minY),
			Napi::Number::New(env, maxX - minX),
			Napi::Number::New(env, maxY - minY),
		});
	});
}

static napi_value w_GlyphData_getFormat(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		GlyphData *g = args.checkSelf<GlyphData>();
		love::PixelFormat format = g->getFormat();
		const char *str = nullptr;
		if (!love::getConstant(format, str))
			throw love::Exception("Unknown pixel format.");
		return Napi::String::New(env, str);
	});
}

// --- Rasterizer methods ---

static napi_value w_Rasterizer_getHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Rasterizer *r = args.checkSelf<Rasterizer>();
		return Napi::Number::New(env, r->getHeight());
	});
}

static napi_value w_Rasterizer_getAdvance(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Rasterizer *r = args.checkSelf<Rasterizer>();
		return Napi::Number::New(env, r->getAdvance());
	});
}

static napi_value w_Rasterizer_getAscent(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Rasterizer *r = args.checkSelf<Rasterizer>();
		return Napi::Number::New(env, r->getAscent());
	});
}

static napi_value w_Rasterizer_getDescent(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Rasterizer *r = args.checkSelf<Rasterizer>();
		return Napi::Number::New(env, r->getDescent());
	});
}

static napi_value w_Rasterizer_getLineHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Rasterizer *r = args.checkSelf<Rasterizer>();
		return Napi::Number::New(env, r->getLineHeight());
	});
}

static napi_value w_Rasterizer_getGlyphData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Rasterizer *r = args.checkSelf<Rasterizer>();
		GlyphData *g = nullptr;
		if (args[0].IsString())
			g = r->getGlyphData(args.checkString(0));
		else
			g = r->getGlyphData(static_cast<love::uint32>(args.checkNumber(0)));
		return pushNewObject(env, g, g != nullptr ? static_cast<int64_t>(g->getSize()) : 0);
	});
}

static napi_value w_Rasterizer_getGlyphCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Rasterizer *r = args.checkSelf<Rasterizer>();
		return Napi::Number::New(env, r->getGlyphCount());
	});
}

static napi_value w_Rasterizer_hasGlyphs(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Rasterizer *r = args.checkSelf<Rasterizer>();

		bool hasglyph = false;
		size_t count = args.length();
		if (count < 1)
			count = 1;

		for (size_t i = 0; i < count; i++)
		{
			if (args[i].IsString())
				hasglyph = r->hasGlyphs(args.checkString(i));
			else
				hasglyph = r->hasGlyph(static_cast<love::uint32>(args.checkNumber(i)));

			if (!hasglyph)
				break;
		}

		return Napi::Boolean::New(env, hasglyph);
	});
}

static napi_value w_Rasterizer_getKerning(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Rasterizer *r = args.checkSelf<Rasterizer>();
		love::uint32 left = static_cast<love::uint32>(args.checkNumber(0));
		love::uint32 right = static_cast<love::uint32>(args.checkNumber(1));
		return Napi::Number::New(env, r->getKerning(left, right));
	});
}

static napi_value w_Rasterizer_getDPIScale(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Rasterizer *r = args.checkSelf<Rasterizer>();
		return Napi::Number::New(env, r->getDPIScale());
	});
}

// --- Font module functions ---

static Rasterizer *newDefaultTrueTypeRasterizer(Napi::Env env, const Args &args, size_t idx)
{
	Font *font = fontInstance();
	int size = args.optInt(idx, 12);
	TrueTypeRasterizer::Hinting hinting = TrueTypeRasterizer::HINTING_NORMAL;
	if (!args.isNoneOrNil(idx + 1))
		hinting = checkEnum<TrueTypeRasterizer::Hinting>(env, args[idx + 1], TrueTypeRasterizer::getConstant, "TrueType font hinting mode");

	if (!args.isNoneOrNil(idx + 2))
		return font->newTrueTypeRasterizer(size, static_cast<float>(args.checkNumber(idx + 2)), hinting);
	return font->newTrueTypeRasterizer(size, hinting);
}

static Rasterizer *newTrueTypeFromData(Napi::Env env, const Args &args, size_t idx, ReleaseList &owned)
{
	love::filesystem::FileData *fd = nullptr;
	love::Data *data = resolveFontSource(env, args, idx, owned, &fd);
	int size = args.optInt(idx + 1, 12);
	TrueTypeRasterizer::Hinting hinting = TrueTypeRasterizer::HINTING_NORMAL;
	if (!args.isNoneOrNil(idx + 2))
		hinting = checkEnum<TrueTypeRasterizer::Hinting>(env, args[idx + 2], TrueTypeRasterizer::getConstant, "TrueType font hinting mode");

	if (!args.isNoneOrNil(idx + 3))
		return fontInstance()->newTrueTypeRasterizer(data, size, static_cast<float>(args.checkNumber(idx + 3)), hinting);
	return fontInstance()->newTrueTypeRasterizer(data, size, hinting);
}

static napi_value w_newRasterizer(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Font *font = fontInstance();

		// Same fallback as wrap_Font.cpp: no arg or numeric first arg means
		// the default bundled TrueType font.
		if (args.length() == 0 || args.isNoneOrNil(0) || args[0].IsNumber())
		{
			Rasterizer *r = newDefaultTrueTypeRasterizer(env, args, 0);
			return pushNewObject(env, r);
		}

		ReleaseList owned;
		love::filesystem::FileData *fdIn = nullptr;
		love::Data *data = resolveFontSource(env, args, 0, owned, &fdIn);
		love::filesystem::FileData *fd = ensureFileData(data, fdIn, owned, "font");

		bool hasOptions = !args.isNoneOrNil(1) || !args.isNoneOrNil(2) || !args.isNoneOrNil(3);
		if (!hasOptions)
		{
			Rasterizer *r = font->newRasterizer(fd);
			return pushNewObject(env, r);
		}

		int size = args.optInt(1, 12);
		TrueTypeRasterizer::Hinting hinting = TrueTypeRasterizer::HINTING_NORMAL;
		if (!args.isNoneOrNil(2))
			hinting = checkEnum<TrueTypeRasterizer::Hinting>(env, args[2], TrueTypeRasterizer::getConstant, "TrueType font hinting mode");
		bool hasDpi = !args.isNoneOrNil(3);
		float dpiscale = hasDpi ? static_cast<float>(args.checkNumber(3)) : 1.0f;

		Rasterizer *r = nullptr;
		if (BMFontRasterizer::accepts(fd))
		{
			std::vector<love::image::ImageData *> noImages;
			r = font->newBMFontRasterizer(fd, noImages, dpiscale);
		}
		else if (hasDpi)
		{
			r = font->newTrueTypeRasterizer(data, size, dpiscale, hinting);
		}
		else
		{
			r = font->newTrueTypeRasterizer(data, size, hinting);
		}

		return pushNewObject(env, r);
	});
}

static napi_value w_newTrueTypeRasterizer(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Rasterizer *r = nullptr;

		if (args.length() == 0 || args.isNoneOrNil(0) || args[0].IsNumber())
		{
			r = newDefaultTrueTypeRasterizer(env, args, 0);
		}
		else
		{
			ReleaseList owned;
			r = newTrueTypeFromData(env, args, 0, owned);
		}

		return pushNewObject(env, r);
	});
}

static napi_value w_newBMFontRasterizer(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ReleaseList owned;

		love::filesystem::FileData *fdIn = nullptr;
		love::Data *data = resolveFontSource(env, args, 0, owned, &fdIn);
		love::filesystem::FileData *fd = ensureFileData(data, fdIn, owned, "font");

		std::vector<love::image::ImageData *> images;
		auto addImage = [&](Napi::Value val) {
			love::image::ImageData *id = resolveImageData(env, val, owned);
			images.push_back(id);
		};

		if (args[1].IsArray())
		{
			Napi::Array arr = args[1].As<Napi::Array>();
			for (uint32_t i = 0; i < arr.Length(); i++)
				addImage(arr.Get(i));
		}
		else if (!args.isNoneOrNil(1))
		{
			addImage(args[1]);
		}

		float dpiscale = static_cast<float>(args.optNumber(2, 1.0));
		Rasterizer *r = fontInstance()->newBMFontRasterizer(fd, images, dpiscale);
		return pushNewObject(env, r);
	});
}

static napi_value w_newImageRasterizer(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ReleaseList owned;

		love::image::ImageData *id = resolveImageData(env, args[0], owned);
		std::string glyphs = args.checkString(1);
		int extraspacing = args.optInt(2, 0);
		float dpiscale = static_cast<float>(args.optNumber(3, 1.0));

		Rasterizer *r = fontInstance()->newImageRasterizer(id, glyphs, extraspacing, dpiscale);
		return pushNewObject(env, r);
	});
}

static napi_value w_newGlyphData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Rasterizer *r = args.checkObj<Rasterizer>(0);
		GlyphData *g = nullptr;

		if (args[1].IsString())
			g = fontInstance()->newGlyphData(r, args.checkString(1));
		else
			g = fontInstance()->newGlyphData(r, static_cast<love::uint32>(args.checkNumber(1)));

		return pushNewObject(env, g, g != nullptr ? static_cast<int64_t>(g->getSize()) : 0);
	});
}

Napi::Object openFont(Napi::Env env)
{
	Font *inst = fontInstance();
	if (inst == nullptr)
		inst = new love::font::freetype::Font();

	registerType(env, &GlyphData::type, &love::Data::type, {
		{ "getWidth", w_GlyphData_getWidth },
		{ "getHeight", w_GlyphData_getHeight },
		{ "getDimensions", w_GlyphData_getDimensions },
		{ "getGlyph", w_GlyphData_getGlyph },
		{ "getGlyphString", w_GlyphData_getGlyphString },
		{ "getAdvance", w_GlyphData_getAdvance },
		{ "getBearing", w_GlyphData_getBearing },
		{ "getBoundingBox", w_GlyphData_getBoundingBox },
		{ "getFormat", w_GlyphData_getFormat },
	});

	registerType(env, &Rasterizer::type, &love::Object::type, {
		{ "getHeight", w_Rasterizer_getHeight },
		{ "getAdvance", w_Rasterizer_getAdvance },
		{ "getAscent", w_Rasterizer_getAscent },
		{ "getDescent", w_Rasterizer_getDescent },
		{ "getLineHeight", w_Rasterizer_getLineHeight },
		{ "getGlyphData", w_Rasterizer_getGlyphData },
		{ "getGlyphCount", w_Rasterizer_getGlyphCount },
		{ "hasGlyphs", w_Rasterizer_hasGlyphs },
		{ "getKerning", w_Rasterizer_getKerning },
		{ "getDPIScale", w_Rasterizer_getDPIScale },
	});

	return registerModule(env, inst, "font", {
		{ "newRasterizer", w_newRasterizer },
		{ "newTrueTypeRasterizer", w_newTrueTypeRasterizer },
		{ "newBMFontRasterizer", w_newBMFontRasterizer },
		{ "newImageRasterizer", w_newImageRasterizer },
		{ "newGlyphData", w_newGlyphData },
	});
}

} // namespace lovejs
