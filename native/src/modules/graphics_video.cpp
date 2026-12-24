/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "graphics_internal.h"

#include "modules/graphics/Video.h"
#include "modules/graphics/Texture.h"
#include "modules/video/Video.h"
#include "modules/video/VideoStream.h"
#include "modules/video/theora/Video.h"
#include "modules/audio/Source.h"
#include "modules/filesystem/File.h"
#include "modules/filesystem/Filesystem.h"

#include <string>

namespace lovejs
{

using namespace love::graphics;

static love::video::Video *videoModuleInstance()
{
	return love::Module::getInstance<love::video::Video>(love::Module::M_VIDEO);
}

static love::filesystem::Filesystem *filesystemInstance()
{
	auto *fs = love::Module::getInstance<love::filesystem::Filesystem>(love::Module::M_FILESYSTEM);
	if (fs == nullptr)
		throw love::Exception("love.filesystem must be loaded.");
	return fs;
}

// Resolves a filename or love.filesystem.File argument into a retained File.
static love::filesystem::File *getFileArg(Napi::Env env, const Args &args, size_t idx)
{
	if (args[idx].IsString())
	{
		std::string filename = args.checkString(idx);
		love::filesystem::File *file = filesystemInstance()->newFile(filename.c_str());
		if (file == nullptr)
			throw love::Exception("Could not open file: %s", filename.c_str());
		return file;
	}

	if (isObject<love::filesystem::File>(env, args[idx]))
	{
		love::filesystem::File *file = checkObject<love::filesystem::File>(env, args[idx], "file");
		file->retain();
		return file;
	}

	throw Napi::TypeError::New(env, "Expected filename or File");
}

// Creates a new VideoStream from a filename or File; caller owns the returned reference.
static love::video::VideoStream *createVideoStreamFromArg(Napi::Env env, const Args &args, size_t idx)
{
	auto *videoMod = videoModuleInstance();
	if (videoMod == nullptr)
	{
		auto *created = new love::video::theora::Video();
		love::Module::registerInstance(created);
		videoMod = created;
	}

	love::filesystem::File *file = getFileArg(env, args, idx);
	try
	{
		// Can't check if open for reading
		if (!file->isOpen() && !file->open(love::filesystem::File::MODE_READ))
			throw love::Exception("File is not open and cannot be opened");

		love::video::VideoStream *stream = videoMod->newVideoStream(file);
		file->release();
		return stream;
	}
	catch (...)
	{
		file->release();
		throw;
	}
}

// --- Video methods ---

static napi_value w_Video_getStream(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Video *video = args.checkSelf<Video>();
		return pushObject(env, video->getStream());
	});
}

static napi_value w_Video_getSource(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Video *video = args.checkSelf<Video>();
		return pushObject(env, video->getSource());
	});
}

static napi_value w_Video__setSource(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Video *video = args.checkSelf<Video>();
		love::audio::Source *source = args.isNoneOrNil(0)
			? nullptr
			: args.checkObj<love::audio::Source>(0);
		video->setSource(source);
		return env.Undefined();
	});
}

static napi_value w_Video_setSource(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Video *video = args.checkSelf<Video>();
		love::audio::Source *source = args.isNoneOrNil(0)
			? nullptr
			: args.checkObj<love::audio::Source>(0);

		video->setSource(source);

		// Matches wrap_Video.lua: setSource also updates the stream's sync.
		love::video::VideoStream *stream = video->getStream();
		if (source != nullptr)
		{
			auto *sync = new love::video::VideoStream::SourceSync(source);
			stream->setSync(sync);
			sync->release();
		}
		else
		{
			auto *sync = new love::video::VideoStream::DeltaSync();
			auto *oldSync = stream->getSync();
			if (oldSync != nullptr)
				sync->copyState(oldSync);
			stream->setSync(sync);
			sync->release();
		}

		return env.Undefined();
	});
}

static napi_value w_Video_play(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<Video>()->getStream()->play();
		return env.Undefined();
	});
}

static napi_value w_Video_pause(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<Video>()->getStream()->pause();
		return env.Undefined();
	});
}

static napi_value w_Video_seek(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Video *video = args.checkSelf<Video>();
		video->getStream()->seek(args.checkNumber(0));
		return env.Undefined();
	});
}

static napi_value w_Video_rewind(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<Video>()->getStream()->seek(0);
		return env.Undefined();
	});
}

static napi_value w_Video_tell(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Video>()->getStream()->tell());
	});
}

static napi_value w_Video_isPlaying(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<Video>()->getStream()->isPlaying());
	});
}

static napi_value w_Video_getWidth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Video>()->getWidth());
	});
}

static napi_value w_Video_getHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Video>()->getHeight());
	});
}

static napi_value w_Video_getDimensions(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Video *video = args.checkSelf<Video>();
		return makeTuple(env, {
			Napi::Number::New(env, video->getWidth()),
			Napi::Number::New(env, video->getHeight()),
		});
	});
}

static napi_value w_Video_getPixelWidth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Video>()->getPixelWidth());
	});
}

static napi_value w_Video_getPixelHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Video>()->getPixelHeight());
	});
}

static napi_value w_Video_getPixelDimensions(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Video *video = args.checkSelf<Video>();
		return makeTuple(env, {
			Napi::Number::New(env, video->getPixelWidth()),
			Napi::Number::New(env, video->getPixelHeight()),
		});
	});
}

static napi_value w_Video_setFilter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Video *video = args.checkSelf<Video>();
		Texture::Filter f = video->getFilter();
		f.min = checkEnum<Texture::FilterMode>(env, args[0], Texture::getConstant, "filter mode");
		f.mag = args.isNoneOrNil(1)
			? f.min
			: checkEnum<Texture::FilterMode>(env, args[1], Texture::getConstant, "filter mode");
		f.anisotropy = static_cast<float>(args.optNumber(2, 1.0));
		video->setFilter(f);
		return env.Undefined();
	});
}

static napi_value w_Video_getFilter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const Texture::Filter &f = args.checkSelf<Video>()->getFilter();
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

static napi_value w_Video_getDPIScale(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Video *video = args.checkSelf<Video>();
		double scale = 1.0;
		if (video->getWidth() > 0)
			scale = static_cast<double>(video->getPixelWidth()) / static_cast<double>(video->getWidth());
		else if (video->getHeight() > 0)
			scale = static_cast<double>(video->getPixelHeight()) / static_cast<double>(video->getHeight());
		return Napi::Number::New(env, scale);
	});
}

// --- Graphics factory method ---

static napi_value w_newVideo(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);

		Graphics *gfx = gfxInstance();
		if (gfx == nullptr || !gfx->isCreated())
			throw love::Exception("love.graphics cannot function without a window!");

		love::video::VideoStream *stream = nullptr;
		bool ownsStream = false;

		if (isObject<love::video::VideoStream>(env, args[0]))
		{
			stream = args.checkObj<love::video::VideoStream>(0);
		}
		else
		{
			stream = createVideoStreamFromArg(env, args, 0);
			ownsStream = true;
		}

		float dpiscale = static_cast<float>(args.optNumber(1, 1.0));
		try
		{
			Video *video = gfx->newVideo(stream, dpiscale);
			if (ownsStream)
				stream->release();
			return pushNewObject(env, video);
		}
		catch (...)
		{
			if (ownsStream)
				stream->release();
			throw;
		}
	});
}

void registerGraphicsVideoType(Napi::Env env)
{
	registerType(env, &Video::type, &Drawable::type, {
		{ "getStream", w_Video_getStream },
		{ "getSource", w_Video_getSource },
		{ "_setSource", w_Video__setSource },
		{ "setSource", w_Video_setSource },
		{ "play", w_Video_play },
		{ "pause", w_Video_pause },
		{ "seek", w_Video_seek },
		{ "rewind", w_Video_rewind },
		{ "tell", w_Video_tell },
		{ "isPlaying", w_Video_isPlaying },
		{ "getWidth", w_Video_getWidth },
		{ "getHeight", w_Video_getHeight },
		{ "getDimensions", w_Video_getDimensions },
		{ "getPixelWidth", w_Video_getPixelWidth },
		{ "getPixelHeight", w_Video_getPixelHeight },
		{ "getPixelDimensions", w_Video_getPixelDimensions },
		{ "setFilter", w_Video_setFilter },
		{ "getFilter", w_Video_getFilter },
		{ "getDPIScale", w_Video_getDPIScale },
	});
}

std::vector<MethodDef> getGraphicsVideoFactoryMethods()
{
	return {
		{ "_newVideo", w_newVideo },
	};
}

} // namespace lovejs
