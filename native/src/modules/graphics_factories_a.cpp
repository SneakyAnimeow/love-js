/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "graphics_internal.h"

#include "modules/filesystem/FileData.h"
#include "modules/filesystem/Filesystem.h"
#include "modules/image/CompressedImageData.h"
#include "modules/image/Image.h"
#include "modules/image/ImageData.h"
#include "modules/graphics/Canvas.h"
#include "modules/graphics/Image.h"
#include "modules/graphics/Quad.h"
#include "modules/graphics/Shader.h"
#include "modules/graphics/Texture.h"

#include <string>
#include <utility>

namespace lovejs
{
namespace
{

static love::graphics::Image::Settings readImageSettings(const Args &args, size_t idx)
{
	love::graphics::Image::Settings settings;

	if (args.length() <= idx || args.isNoneOrNil(idx) || !args[idx].IsObject())
		return settings;

	Napi::Object obj = args[idx].As<Napi::Object>();

	Napi::Value mipmaps = obj.Get("mipmaps");
	if (mipmaps.IsBoolean())
		settings.mipmaps = mipmaps.As<Napi::Boolean>().Value();
	else if (mipmaps.IsNumber())
		settings.mipmaps = mipmaps.As<Napi::Number>().FloatValue() != 0.0f;

	Napi::Value linear = obj.Get("linear");
	if (linear.IsBoolean())
		settings.linear = linear.As<Napi::Boolean>().Value();
	else if (linear.IsNumber())
		settings.linear = linear.As<Napi::Number>().FloatValue() != 0.0f;

	Napi::Value dpiScale = obj.Get("dpiScale");
	if (!dpiScale.IsNumber())
		dpiScale = obj.Get("dpiscale");
	if (dpiScale.IsNumber())
		settings.dpiScale = dpiScale.As<Napi::Number>().FloatValue();

	return settings;
}

static std::string readShaderFileIfNeeded(Napi::Env env, const std::string &code)
{
	(void) env;

	if (code.find('\n') != std::string::npos)
		return code;

	auto *filesystem = love::Module::getInstance<love::filesystem::Filesystem>(love::Module::M_FILESYSTEM);
	if (!filesystem)
		return code;

	love::filesystem::Filesystem::Info info;
	if (!filesystem->getInfo(code.c_str(), info))
		return code;

	if (info.type != love::filesystem::Filesystem::FILETYPE_FILE)
		return code;

	love::filesystem::FileData *fileData = filesystem->read(code.c_str());
	if (!fileData)
		return code;

	std::string contents(static_cast<const char *>(fileData->getData()), fileData->getSize());
	fileData->release();
	return contents;
}

static Napi::Value shaderCodeArgument(Napi::Env env, const Args &args, size_t idx)
{
	if (args.length() <= idx || args.isNoneOrNil(idx))
		return env.Undefined();

	std::string code = args.checkString(idx);
	code = readShaderFileIfNeeded(env, code);
	return Napi::String::New(env, code);
}

static Napi::Object graphicsJSObject(Napi::Env env)
{
	return getEnvState(env)->loveObject.Value().Get("graphics").As<Napi::Object>();
}

static Napi::Value shaderCodeToGLSL(Napi::Env env, bool gles, Napi::Value code1, Napi::Value code2)
{
	Napi::Object graphicsObj = graphicsJSObject(env);
	Napi::Value fnVal = graphicsObj.Get("_shaderCodeToGLSL");
	if (!fnVal.IsFunction())
		throw love::Exception("graphics._shaderCodeToGLSL is not available.");

	Napi::Function fn = fnVal.As<Napi::Function>();
	return fn.Call(graphicsObj, {
		Napi::Boolean::New(env, gles),
		code1,
		code2
	});
}

static std::string transformShaderError(Napi::Env env, const std::string &message)
{
	Napi::Object graphicsObj = graphicsJSObject(env);
	Napi::Value fnVal = graphicsObj.Get("_transformGLSLErrorMessages");
	if (!fnVal.IsFunction())
		return message;

	Napi::Function fn = fnVal.As<Napi::Function>();
	Napi::Value result = fn.Call(graphicsObj, {
		Napi::String::New(env, message)
	});

	if (result.IsString())
		return result.As<Napi::String>().Utf8Value();

	return message;
}

static std::pair<std::string, std::string> convertShaderCode(Napi::Env env, bool gles,
	Napi::Value code1, Napi::Value code2)
{
	Napi::Value result = shaderCodeToGLSL(env, gles, code1, code2);
	Napi::Array arr = result.As<Napi::Array>();

	std::string vertex = arr.Length() > 0 && arr.Get(uint32_t(0)).IsString()
		? arr.Get(uint32_t(0)).As<Napi::String>().Utf8Value()
		: std::string();
	std::string pixel = arr.Length() > 1 && arr.Get(uint32_t(1)).IsString()
		? arr.Get(uint32_t(1)).As<Napi::String>().Utf8Value()
		: std::string();

	return { vertex, pixel };
}

static Napi::Value gfxNewImage(Napi::Env env, const Args &args)
{
	if (args.length() < 1 || args.isNoneOrNil(0))
		throw love::Exception("Expected a filename, ImageData, or CompressedImageData.");

	love::graphics::Image::Settings settings = readImageSettings(args, 1);
	love::graphics::Image::Slices slices(love::graphics::TEXTURE_2D);

	if (args[0].IsString())
	{
		std::string filename = args.checkString(0);

		auto *filesystem = love::Module::getInstance<love::filesystem::Filesystem>(love::Module::M_FILESYSTEM);
		if (!filesystem)
			throw love::Exception("The filesystem module is not loaded.");

		auto *imageModule = love::Module::getInstance<love::image::Image>(love::Module::M_IMAGE);
		if (!imageModule)
		{
			imageModule = new love::image::Image();
			love::Module::registerInstance(imageModule);
		}

		love::filesystem::FileData *fileData = filesystem->read(filename.c_str());
		if (!fileData)
			throw love::Exception("Could not read file '%s'.", filename.c_str());

		try
		{
			if (imageModule->isCompressed(fileData))
			{
				love::image::CompressedImageData *compressed = imageModule->newCompressedData(fileData);
				slices.add(compressed, 0, 0, false, true);
				compressed->release();
			}
			else
			{
				love::image::ImageData *imageData = imageModule->newImageData(fileData);
				slices.set(0, 0, imageData);
				imageData->release();
			}
		}
		catch (...)
		{
			fileData->release();
			throw;
		}

		fileData->release();
	}
	else if (isObject<love::image::CompressedImageData>(env, args[0]))
	{
		love::image::CompressedImageData *compressed = args.checkObj<love::image::CompressedImageData>(0);
		slices.add(compressed, 0, 0, false, true);
	}
	else if (isObject<love::image::ImageData>(env, args[0]))
	{
		love::image::ImageData *imageData = args.checkObj<love::image::ImageData>(0);
		slices.set(0, 0, imageData);
	}
	else if (isObject<love::Data>(env, args[0]))
	{
		auto *imageModule = love::Module::getInstance<love::image::Image>(love::Module::M_IMAGE);
		if (!imageModule)
		{
			imageModule = new love::image::Image();
			love::Module::registerInstance(imageModule);
		}
		love::Data *rawData = args.checkObj<love::Data>(0);
		if (imageModule->isCompressed(rawData))
		{
			love::image::CompressedImageData *compressed = imageModule->newCompressedData(rawData);
			slices.add(compressed, 0, 0, false, true);
			compressed->release();
		}
		else
		{
			love::image::ImageData *imageData = imageModule->newImageData(rawData);
			slices.set(0, 0, imageData);
			imageData->release();
		}
	}
	else
	{
		throw love::Exception("Expected a filename, Data, ImageData, or CompressedImageData.");
	}

	love::graphics::Image *image = gfxInstance()->newImage(slices, settings);
	return pushNewObject(env, image);
}

static void addImageSliceFromValue(Napi::Env env, Napi::Value val, int sliceIndex,
	love::graphics::Image::Slices &slices)
{
	auto ensureImageModule = []() -> love::image::Image * {
		auto *imageModule = love::Module::getInstance<love::image::Image>(love::Module::M_IMAGE);
		if (!imageModule)
		{
			imageModule = new love::image::Image();
			love::Module::registerInstance(imageModule);
		}
		return imageModule;
	};

	if (val.IsString())
	{
		std::string filename = val.As<Napi::String>().Utf8Value();
		auto *filesystem = love::Module::getInstance<love::filesystem::Filesystem>(love::Module::M_FILESYSTEM);
		if (!filesystem)
			throw love::Exception("The filesystem module is not loaded.");
		auto *imageModule = ensureImageModule();
		love::filesystem::FileData *fileData = filesystem->read(filename.c_str());
		if (!fileData)
			throw love::Exception("Could not read file '%s'.", filename.c_str());
		try
		{
			if (imageModule->isCompressed(fileData))
			{
				love::image::CompressedImageData *compressed = imageModule->newCompressedData(fileData);
				slices.add(compressed, sliceIndex, 0, false, true);
				compressed->release();
			}
			else
			{
				love::image::ImageData *imageData = imageModule->newImageData(fileData);
				slices.set(sliceIndex, 0, imageData);
				imageData->release();
			}
		}
		catch (...)
		{
			fileData->release();
			throw;
		}
		fileData->release();
	}
	else if (isObject<love::image::CompressedImageData>(env, val))
	{
		auto *compressed = checkObject<love::image::CompressedImageData>(env, val);
		slices.add(compressed, sliceIndex, 0, false, true);
	}
	else if (isObject<love::image::ImageData>(env, val))
	{
		auto *imageData = checkObject<love::image::ImageData>(env, val);
		slices.set(sliceIndex, 0, imageData);
	}
	else if (isObject<love::Data>(env, val))
	{
		auto *imageModule = ensureImageModule();
		auto *rawData = checkObject<love::Data>(env, val);
		if (imageModule->isCompressed(rawData))
		{
			love::image::CompressedImageData *compressed = imageModule->newCompressedData(rawData);
			slices.add(compressed, sliceIndex, 0, false, true);
			compressed->release();
		}
		else
		{
			love::image::ImageData *imageData = imageModule->newImageData(rawData);
			slices.set(sliceIndex, 0, imageData);
			imageData->release();
		}
	}
	else
	{
		throw love::Exception("Expected a filename, Data, ImageData, or CompressedImageData for cubemap face %d.", sliceIndex);
	}
}

static Napi::Value gfxNewCubeImage(Napi::Env env, const Args &args)
{
	if (args.length() < 1 || !args[0].IsArray())
		throw love::Exception("newCubeImage expects an array of 6 faces ([+X, -X, +Y, -Y, +Z, -Z]).");

	Napi::Array faces = args[0].As<Napi::Array>();
	if (faces.Length() != 6)
		throw love::Exception("newCubeImage expects exactly 6 faces, got %u.", faces.Length());

	love::graphics::Image::Settings settings = readImageSettings(args, 1);
	love::graphics::Image::Slices slices(love::graphics::TEXTURE_CUBE);

	for (int i = 0; i < 6; i++)
		addImageSliceFromValue(env, faces.Get(static_cast<uint32_t>(i)), i, slices);

	love::graphics::Image *image = gfxInstance()->newImage(slices, settings);
	return pushNewObject(env, image);
}

static void readCanvasSettings(Napi::Env env, const Args &args, size_t idx,
	love::graphics::Canvas::Settings &settings)
{
	if (args.length() <= idx || args.isNoneOrNil(idx) || !args[idx].IsObject())
		return;

	Napi::Object obj = args[idx].As<Napi::Object>();

	Napi::Value width = obj.Get("width");
	if (width.IsNumber())
		settings.width = static_cast<int>(width.As<Napi::Number>().Int32Value());

	Napi::Value height = obj.Get("height");
	if (height.IsNumber())
		settings.height = static_cast<int>(height.As<Napi::Number>().Int32Value());

	Napi::Value layers = obj.Get("layers");
	if (layers.IsNumber())
		settings.layers = static_cast<int>(layers.As<Napi::Number>().Int32Value());

	Napi::Value mipmaps = obj.Get("mipmaps");
	if (mipmaps.IsString())
	{
		settings.mipmaps = checkEnum<love::graphics::Canvas::MipmapMode>(env, mipmaps, love::graphics::Canvas::getConstant, "mipmap mode");
	}
	else if (mipmaps.IsBoolean() && mipmaps.As<Napi::Boolean>().Value())
	{
		settings.mipmaps = love::graphics::Canvas::MIPMAPS_MANUAL;
	}

	Napi::Value format = obj.Get("format");
	if (format.IsString())
	{
		settings.format = checkEnum<love::PixelFormat>(env, format, love::getConstant, "pixel format");
	}

	Napi::Value type = obj.Get("type");
	if (type.IsString())
	{
		settings.type = checkEnum<love::graphics::TextureType>(env, type, love::graphics::Texture::getConstant, "texture type");
	}

	Napi::Value dpiScale = obj.Get("dpiscale");
	if (!dpiScale.IsNumber())
		dpiScale = obj.Get("dpiScale");
	if (dpiScale.IsNumber())
		settings.dpiScale = dpiScale.As<Napi::Number>().FloatValue();

	Napi::Value msaa = obj.Get("msaa");
	if (msaa.IsNumber())
		settings.msaa = static_cast<int>(msaa.As<Napi::Number>().Int32Value());

	Napi::Value readable = obj.Get("readable");
	if (readable.IsBoolean())
		settings.readable = readable.As<Napi::Boolean>().Value();
}

static Napi::Value gfxNewCanvas(Napi::Env env, const Args &args)
{
	love::graphics::Canvas::Settings settings;

	settings.width = static_cast<int>(args.optNumber(0, static_cast<double>(gfxInstance()->getWidth())));
	settings.height = static_cast<int>(args.optNumber(1, static_cast<double>(gfxInstance()->getHeight())));
	settings.dpiScale = static_cast<float>(gfxInstance()->getScreenDPIScale());

	readCanvasSettings(env, args, 2, settings);

	love::graphics::Canvas *canvas = gfxInstance()->newCanvas(settings);
	return pushNewObject(env, canvas);
}

static Napi::Value gfxNewQuad(Napi::Env env, const Args &args)
{
	float x = static_cast<float>(args.checkNumber(0));
	float y = static_cast<float>(args.checkNumber(1));
	float w = static_cast<float>(args.checkNumber(2));
	float h = static_cast<float>(args.checkNumber(3));

	if (args.length() < 5 || args.isNoneOrNil(4))
		throw love::Exception("Expected a texture or sprite dimensions.");

	float sw = 0.0f;
	float sh = 0.0f;

	if (isObject<love::graphics::Texture>(env, args[4]))
	{
		love::graphics::Texture *texture = args.checkObj<love::graphics::Texture>(4);
		sw = static_cast<float>(texture->getWidth());
		sh = static_cast<float>(texture->getHeight());
	}
	else
	{
		sw = static_cast<float>(args.checkNumber(4));
		if (args.length() > 5 && !args.isNoneOrNil(5))
			sh = static_cast<float>(args.checkNumber(5));
		else
			sh = sw;
	}

	love::graphics::Quad::Viewport viewport = { x, y, w, h };
	love::graphics::Quad *quad = gfxInstance()->newQuad(viewport, sw, sh);
	return pushNewObject(env, quad);
}

static Napi::Value gfxNewShader(Napi::Env env, const Args &args)
{
	if (args.length() < 1 || args.isNoneOrNil(0))
		throw love::Exception("Expected shader code.");

	Napi::Value code1 = shaderCodeArgument(env, args, 0);
	Napi::Value code2 = shaderCodeArgument(env, args, 1);

	bool gles = gfxInstance()->getRenderer() == love::graphics::Graphics::RENDERER_OPENGLES;

	std::pair<std::string, std::string> glsl = convertShaderCode(env, gles, code1, code2);

	try
	{
		love::graphics::Shader *shader = gfxInstance()->newShader(glsl.first, glsl.second);
		return pushNewObject(env, shader);
	}
	catch (const love::Exception &e)
	{
		std::string message = transformShaderError(env, e.what());
		throw love::Exception("%s", message.c_str());
	}
}

static Napi::Value gfxValidateShader(Napi::Env env, const Args &args)
{
	if (args.length() < 2)
		throw love::Exception("Expected a gles flag and shader code.");

	if (!args[0].IsBoolean())
		throw love::Exception("Expected a boolean for the gles argument.");

	bool gles = args[0].As<Napi::Boolean>().Value();

	Napi::Value code1 = shaderCodeArgument(env, args, 1);
	Napi::Value code2 = shaderCodeArgument(env, args, 2);

	std::pair<std::string, std::string> glsl = convertShaderCode(env, gles, code1, code2);

	std::string err;
	bool valid = false;

	try
	{
		valid = gfxInstance()->validateShader(gles, glsl.first, glsl.second, err);
	}
	catch (const love::Exception &e)
	{
		valid = false;
		err = e.what();
	}

	Napi::Array result = Napi::Array::New(env, 2);
	result.Set(uint32_t(0), Napi::Boolean::New(env, valid));

	if (valid)
	{
		result.Set(uint32_t(1), env.Null());
	}
	else
	{
		if (!err.empty())
			err = transformShaderError(env, err);
		result.Set(uint32_t(1), Napi::String::New(env, err));
	}

	return result;
}

static napi_value w_newImage(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value { Args args(rawEnv, info); return gfxNewImage(env, args); });
}
static napi_value w_newCubeImage(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value { Args args(rawEnv, info); return gfxNewCubeImage(env, args); });
}
static napi_value w_newCanvas(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value { Args args(rawEnv, info); return gfxNewCanvas(env, args); });
}
static napi_value w_newQuad(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value { Args args(rawEnv, info); return gfxNewQuad(env, args); });
}
static napi_value w_newShader(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value { Args args(rawEnv, info); return gfxNewShader(env, args); });
}
static napi_value w_validateShader(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value { Args args(rawEnv, info); return gfxValidateShader(env, args); });
}

} // namespace

std::vector<MethodDef> getGraphicsFactoryMethodsA()
{
	return {
		{ "newImage", w_newImage },
		{ "newCubeImage", w_newCubeImage },
		{ "newCanvas", w_newCanvas },
		{ "newQuad", w_newQuad },
		{ "newShader", w_newShader },
		{ "validateShader", w_validateShader },
	};
}

} // namespace lovejs
