/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/image/Image.h"
#include "modules/image/ImageData.h"
#include "modules/image/CompressedImageData.h"
#include "modules/filesystem/Filesystem.h"
#include "modules/filesystem/FileData.h"
#include "modules/thread/threads.h"

#include <cstring>
#include <string>

namespace lovejs
{

using love::Colorf;
using love::uint8;
using love::image::CompressedImageData;
using love::image::FormatHandler;
using love::image::Image;
using love::image::ImageData;

static Image *imageInstance()
{
	return love::Module::getInstance<Image>(love::Module::M_IMAGE);
}

static love::filesystem::Filesystem *filesystemInstance()
{
	auto *fs = love::Module::getInstance<love::filesystem::Filesystem>(love::Module::M_FILESYSTEM);
	if (fs == nullptr)
		throw love::Exception("love.filesystem must be loaded.");
	return fs;
}

// Resolves an argument that may be a filepath, a FileData, or any other Data.
// A filepath is read into a temporary FileData which is released on destruction.
class DataArg
{
public:
	DataArg(Napi::Env env, Napi::Value val)
	{
		if (val.IsString())
		{
			std::string path = val.As<Napi::String>().Utf8Value();
			fileData = filesystemInstance()->read(path.c_str());
			data = fileData;
		}
		else
			data = checkObject<love::Data>(env, val, "data");
	}

	~DataArg()
	{
		if (fileData != nullptr)
			fileData->release();
	}

	DataArg(const DataArg &) = delete;
	DataArg &operator=(const DataArg &) = delete;

	love::Data *get() const { return data; }

private:
	love::Data *data = nullptr;
	love::filesystem::FileData *fileData = nullptr;
};

static Napi::String pixelFormatString(Napi::Env env, love::PixelFormat format)
{
	const char *str = nullptr;
	if (!love::getConstant(format, str))
		throw love::Exception("Unknown pixel format.");
	return Napi::String::New(env, str);
}

static float colorComponent(Napi::Env env, Napi::Value val)
{
	if (!val.IsNumber())
		throw Napi::TypeError::New(env, "Color component: number expected");
	return val.As<Napi::Number>().FloatValue();
}

// Reads up to `components` channels from an array. Alpha defaults to 1 when omitted.
static Colorf colorFromArray(Napi::Env env, Napi::Array arr, int components)
{
	Colorf c(0.0f, 0.0f, 0.0f, 1.0f);
	float *channels[4] = { &c.r, &c.g, &c.b, &c.a };
	for (int i = 0; i < components; i++)
	{
		Napi::Value v = arr.Get(static_cast<uint32_t>(i));
		if (i == 3 && (v.IsUndefined() || v.IsNull()))
			break;
		*channels[i] = colorComponent(env, v);
	}
	return c;
}

// Reads color channels from consecutive arguments starting at `idx`, or from a single array argument.
static Colorf colorFromArgs(Napi::Env env, const Args &args, size_t idx, int components)
{
	if (args[idx].IsArray())
		return colorFromArray(env, args[idx].As<Napi::Array>(), components);

	Colorf c(0.0f, 0.0f, 0.0f, 1.0f);
	float *channels[4] = { &c.r, &c.g, &c.b, &c.a };
	for (int i = 0; i < components; i++)
	{
		if (i == 3 && args.isNoneOrNil(idx + i))
			break;
		*channels[i] = colorComponent(env, args[idx + i]);
	}
	return c;
}

// --- ImageData methods ---

static napi_value w_ImageData_getWidth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ImageData *imgd = args.checkSelf<ImageData>();
		return Napi::Number::New(env, imgd->getWidth());
	});
}

static napi_value w_ImageData_getHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ImageData *imgd = args.checkSelf<ImageData>();
		return Napi::Number::New(env, imgd->getHeight());
	});
}

static napi_value w_ImageData_getDimensions(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ImageData *imgd = args.checkSelf<ImageData>();
		return makeTuple(env, {
			Napi::Number::New(env, imgd->getWidth()),
			Napi::Number::New(env, imgd->getHeight()),
		});
	});
}

static napi_value w_ImageData_getFormat(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ImageData *imgd = args.checkSelf<ImageData>();
		return pixelFormatString(env, imgd->getFormat());
	});
}

// ImageData::getPixel locks the mutex internally.
static napi_value w_ImageData_getPixel(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ImageData *imgd = args.checkSelf<ImageData>();
		int x = args.checkInt(0);
		int y = args.checkInt(1);

		Colorf c;
		imgd->getPixel(x, y, c);

		return makeTuple(env, {
			Napi::Number::New(env, c.r),
			Napi::Number::New(env, c.g),
			Napi::Number::New(env, c.b),
			Napi::Number::New(env, c.a),
		});
	});
}

// ImageData::setPixel locks the mutex internally.
static napi_value w_ImageData_setPixel(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ImageData *imgd = args.checkSelf<ImageData>();
		int x = args.checkInt(0);
		int y = args.checkInt(1);
		int components = love::getPixelFormatColorComponents(imgd->getFormat());

		Colorf c = colorFromArgs(env, args, 2, components);
		imgd->setPixel(x, y, c);
		return env.Undefined();
	});
}

static napi_value w_ImageData_mapPixel(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ImageData *imgd = args.checkSelf<ImageData>();
		if (!args[0].IsFunction())
			throw Napi::TypeError::New(env, "Bad argument #1: function expected");
		Napi::Function fn = args[0].As<Napi::Function>();

		int ix = args.optInt(1, 0);
		int iy = args.optInt(2, 0);
		int iw = args.optInt(3, imgd->getWidth());
		int ih = args.optInt(4, imgd->getHeight());

		if (!(imgd->inside(ix, iy) && imgd->inside(ix + iw - 1, iy + ih - 1)))
			throw love::Exception("Invalid rectangle dimensions.");

		int components = love::getPixelFormatColorComponents(imgd->getFormat());
		auto pixelGetFunction = imgd->getPixelGetFunction();
		auto pixelSetFunction = imgd->getPixelSetFunction();
		size_t pixelSize = imgd->getPixelSize();
		int width = imgd->getWidth();
		uint8 *data = static_cast<uint8 *>(imgd->getData());

		// Held for the whole loop; the pixel functions are called directly because
		// getPixel/setPixel would try to lock the same mutex again.
		love::thread::Lock lock(imgd->getMutex());

		for (int y = iy; y < iy + ih; y++)
		{
			for (int x = ix; x < ix + iw; x++)
			{
				auto pixel = reinterpret_cast<ImageData::Pixel *>(
					data + (static_cast<size_t>(y) * width + x) * pixelSize);

				Colorf c;
				pixelGetFunction(pixel, c);

				Napi::Value result = fn.Call({
					Napi::Number::New(env, x),
					Napi::Number::New(env, y),
					Napi::Number::New(env, c.r),
					Napi::Number::New(env, c.g),
					Napi::Number::New(env, c.b),
					Napi::Number::New(env, c.a),
				});

				if (!result.IsArray())
					throw Napi::TypeError::New(env, "mapPixel callback must return an array of color components");

				Colorf nc = colorFromArray(env, result.As<Napi::Array>(), components);
				pixelSetFunction(nc, pixel);
			}
		}

		return env.Undefined();
	});
}

static napi_value w_ImageData_paste(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ImageData *imgd = args.checkSelf<ImageData>();
		ImageData *src = args.checkObj<ImageData>(0);
		int dx = args.checkInt(1);
		int dy = args.checkInt(2);
		int sx = args.optInt(3, 0);
		int sy = args.optInt(4, 0);
		int sw = args.optInt(5, src->getWidth());
		int sh = args.optInt(6, src->getHeight());

		imgd->paste(src, dx, dy, sx, sy, sw, sh);
		return env.Undefined();
	});
}

static napi_value w_ImageData_encode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ImageData *imgd = args.checkSelf<ImageData>();
		auto format = checkEnum<FormatHandler::EncodedFormat>(env, args[0], ImageData::getConstant, "encoded image format");

		std::string filename;
		bool writefile = !args.isNoneOrNil(1);
		if (writefile)
		{
			filename = args.checkString(1);
		}
		else
		{
			const char *fmt = nullptr;
			if (!ImageData::getConstant(format, fmt))
				throw love::Exception("Unknown encoded image format.");
			filename = std::string("Image.") + fmt;
		}

		love::filesystem::FileData *fd = imgd->encode(format, filename.c_str(), writefile);
		return pushNewObject(env, fd, static_cast<int64_t>(fd->getSize()));
	});
}

// --- CompressedImageData methods ---

// LÖVE mipmap levels are 1-based; the C++ API uses 0-based indices.
static napi_value w_CompressedImageData_getWidth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		CompressedImageData *cd = args.checkSelf<CompressedImageData>();
		int miplevel = args.optInt(0, 1) - 1;
		return Napi::Number::New(env, cd->getWidth(miplevel));
	});
}

static napi_value w_CompressedImageData_getHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		CompressedImageData *cd = args.checkSelf<CompressedImageData>();
		int miplevel = args.optInt(0, 1) - 1;
		return Napi::Number::New(env, cd->getHeight(miplevel));
	});
}

static napi_value w_CompressedImageData_getDimensions(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		CompressedImageData *cd = args.checkSelf<CompressedImageData>();
		int miplevel = args.optInt(0, 1) - 1;
		return makeTuple(env, {
			Napi::Number::New(env, cd->getWidth(miplevel)),
			Napi::Number::New(env, cd->getHeight(miplevel)),
		});
	});
}

static napi_value w_CompressedImageData_getMipmapCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		CompressedImageData *cd = args.checkSelf<CompressedImageData>();
		return Napi::Number::New(env, cd->getMipmapCount());
	});
}

static napi_value w_CompressedImageData_getFormat(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		CompressedImageData *cd = args.checkSelf<CompressedImageData>();
		return pixelFormatString(env, cd->getFormat());
	});
}

// --- image module functions ---

static napi_value w_newImageData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);

		if (!args[0].IsNumber())
		{
			DataArg data(env, args[0]);
			ImageData *imgd = imageInstance()->newImageData(data.get());
			return pushNewObject(env, imgd, static_cast<int64_t>(imgd->getSize()));
		}

		int width = args.checkInt(0);
		int height = args.checkInt(1);
		if (width <= 0 || height <= 0)
			throw love::Exception("Invalid image size.");

		love::PixelFormat format = args.isNoneOrNil(2)
			? love::PIXELFORMAT_RGBA8
			: checkEnum<love::PixelFormat>(env, args[2], love::getConstant, "pixel format");

		bool hasRaw = !args.isNoneOrNil(3);
		ByteSpan bytes;
		if (hasRaw && !tryExtractBytes(env, args[3], bytes))
			throw Napi::TypeError::New(env, "Expected string, Buffer, ArrayBuffer, or Data for raw image bytes");

		if (hasRaw)
		{
			size_t expected = static_cast<size_t>(width) * static_cast<size_t>(height) * love::getPixelFormatSize(format);
			if (bytes.size != expected)
				throw love::Exception("The size of the raw byte string must match the ImageData's actual size in bytes.");
		}

		ImageData *imgd = imageInstance()->newImageData(width, height, format);
		if (hasRaw)
			std::memcpy(imgd->getData(), bytes.ptr, bytes.size);

		return pushNewObject(env, imgd, static_cast<int64_t>(imgd->getSize()));
	});
}

static napi_value w_newCompressedData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		DataArg data(env, args[0]);
		CompressedImageData *cd = imageInstance()->newCompressedData(data.get());
		return pushNewObject(env, cd, static_cast<int64_t>(cd->getSize()));
	});
}

static napi_value w_isCompressed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		DataArg data(env, args[0]);
		return Napi::Boolean::New(env, imageInstance()->isCompressed(data.get()));
	});
}

Napi::Object openImage(Napi::Env env)
{
	Image *inst = imageInstance();
	if (inst == nullptr)
		inst = new Image();

	registerType(env, &ImageData::type, &love::Data::type, {
		{ "getWidth", w_ImageData_getWidth },
		{ "getHeight", w_ImageData_getHeight },
		{ "getDimensions", w_ImageData_getDimensions },
		{ "getFormat", w_ImageData_getFormat },
		{ "getPixel", w_ImageData_getPixel },
		{ "setPixel", w_ImageData_setPixel },
		{ "mapPixel", w_ImageData_mapPixel },
		{ "paste", w_ImageData_paste },
		{ "encode", w_ImageData_encode },
	});
	registerType(env, &CompressedImageData::type, &love::Data::type, {
		{ "getWidth", w_CompressedImageData_getWidth },
		{ "getHeight", w_CompressedImageData_getHeight },
		{ "getDimensions", w_CompressedImageData_getDimensions },
		{ "getMipmapCount", w_CompressedImageData_getMipmapCount },
		{ "getFormat", w_CompressedImageData_getFormat },
	});

	return registerModule(env, inst, "image", {
		{ "newImageData", w_newImageData },
		{ "newCompressedData", w_newCompressedData },
		{ "isCompressed", w_isCompressed },
	});
}

} // namespace lovejs
