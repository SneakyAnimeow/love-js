/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "graphics_internal.h"

#include "modules/filesystem/FileData.h"
#include "modules/filesystem/Filesystem.h"
#include "modules/font/Font.h"
#include "modules/font/Rasterizer.h"
#include "modules/font/TrueTypeRasterizer.h"
#include "modules/image/Image.h"
#include "modules/image/ImageData.h"

namespace lovejs
{

namespace
{

love::graphics::Font *createFont(Napi::Env env, const Args &args)
{
	auto *gfx = gfxInstance();

	if (args.length() == 0 || args[0].IsNumber())
	{
		int size = args.optInt(0, 12);
		auto hinting = args.isNoneOrNil(1)
			? love::font::TrueTypeRasterizer::HINTING_NORMAL
			: checkEnum<love::font::TrueTypeRasterizer::Hinting>(env, args[1], love::font::TrueTypeRasterizer::getConstant, "hinting mode");
		return gfx->newDefaultFont(size, hinting);
	}

	if (isObject<love::font::Rasterizer>(env, args[0]))
		return gfx->newFont(args.checkObj<love::font::Rasterizer>(0));

	int size = args.optInt(1, 12);
	auto hinting = args.isNoneOrNil(2)
		? love::font::TrueTypeRasterizer::HINTING_NORMAL
		: checkEnum<love::font::TrueTypeRasterizer::Hinting>(env, args[2], love::font::TrueTypeRasterizer::getConstant, "hinting mode");
	float dpiScale = static_cast<float>(args.optNumber(3, gfx->getScreenDPIScale()));

	love::filesystem::FileData *fileData = nullptr;
	love::Data *data = nullptr;

	if (args[0].IsString())
	{
		auto *fs = love::Module::getInstance<love::filesystem::Filesystem>(love::Module::M_FILESYSTEM);
		std::string path = args.checkString(0);
		fileData = fs->read(path.c_str());
		data = fileData;
	}
	else
	{
		data = args.checkObj<love::Data>(0);
	}

	auto *font = love::Module::getInstance<love::font::Font>(love::Module::M_FONT);
	love::font::Rasterizer *r = font->newTrueTypeRasterizer(data, size, dpiScale, hinting);

	if (fileData != nullptr)
		fileData->release();

	love::graphics::Font *f = gfx->newFont(r);
	r->release();
	return f;
}

Napi::Value newImageFontImpl(Napi::Env env, const Args &args)
{
	auto *gfx = gfxInstance();
	love::image::ImageData *imgd = nullptr;
	bool releaseImgd = false;

	if (args[0].IsString())
	{
		auto *fs = love::Module::getInstance<love::filesystem::Filesystem>(love::Module::M_FILESYSTEM);
		std::string path = args.checkString(0);
		love::filesystem::FileData *fileData = fs->read(path.c_str());
		auto *image = love::Module::getInstance<love::image::Image>(love::Module::M_IMAGE);
		imgd = image->newImageData(fileData);
		fileData->release();
		releaseImgd = true;
	}
	else
	{
		imgd = args.checkObj<love::image::ImageData>(0);
	}

	std::string glyphs = args.checkString(1);
	int extraSpacing = args.optInt(2, 0);
	auto *font = love::Module::getInstance<love::font::Font>(love::Module::M_FONT);
	love::font::Rasterizer *r = font->newImageRasterizer(imgd, glyphs, extraSpacing, static_cast<float>(gfx->getScreenDPIScale()));

	if (releaseImgd)
		imgd->release();

	love::graphics::Font *f = gfx->newFont(r);
	r->release();
	return pushNewObject(env, f);
}

static napi_value w_newFont(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return pushNewObject(env, createFont(env, args));
	});
}

static napi_value w_setNewFont(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::graphics::Font *f = createFont(env, args);
		gfxInstance()->setFont(f);
		return pushNewObject(env, f);
	});
}

static napi_value w_newImageFont(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return newImageFontImpl(env, args);
	});
}

} // namespace

std::vector<MethodDef> getGraphicsFactoryMethodsC()
{
	return {
		{ "newFont", w_newFont },
		{ "setNewFont", w_setNewFont },
		{ "newImageFont", w_newImageFont },
	};
}

} // namespace lovejs
