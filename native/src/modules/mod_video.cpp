/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/video/Video.h"
#include "modules/video/VideoStream.h"
#include "modules/video/theora/Video.h"
#include "modules/filesystem/File.h"
#include "modules/filesystem/Filesystem.h"
#include "modules/audio/Source.h"

#include <string>

namespace lovejs
{

static love::video::Video *videoInstance()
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

static love::video::VideoStream *createVideoStream(Napi::Env env, const Args &args, size_t idx)
{
	auto *videoMod = videoInstance();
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

// --- VideoStream methods ---

static napi_value w_VideoStream_getFilename(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::video::VideoStream *stream = args.checkSelf<love::video::VideoStream>();
		return Napi::String::New(env, stream->getFilename());
	});
}

static napi_value w_VideoStream_play(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<love::video::VideoStream>()->play();
		return env.Undefined();
	});
}

static napi_value w_VideoStream_pause(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<love::video::VideoStream>()->pause();
		return env.Undefined();
	});
}

static napi_value w_VideoStream_seek(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::video::VideoStream *stream = args.checkSelf<love::video::VideoStream>();
		stream->seek(args.checkNumber(0));
		return env.Undefined();
	});
}

static napi_value w_VideoStream_rewind(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<love::video::VideoStream>()->seek(0);
		return env.Undefined();
	});
}

static napi_value w_VideoStream_tell(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<love::video::VideoStream>()->tell());
	});
}

static napi_value w_VideoStream_isPlaying(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<love::video::VideoStream>()->isPlaying());
	});
}

static napi_value w_VideoStream_setSync(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::video::VideoStream *stream = args.checkSelf<love::video::VideoStream>();

		if (args.isNoneOrNil(1))
		{
			auto *newSync = new love::video::VideoStream::DeltaSync();
			auto *oldSync = stream->getSync();
			if (oldSync != nullptr)
				newSync->copyState(oldSync);
			stream->setSync(newSync);
			newSync->release();
		}
		else if (isObject<love::audio::Source>(env, args[1]))
		{
			auto *src = args.checkObj<love::audio::Source>(1);
			auto *sync = new love::video::VideoStream::SourceSync(src);
			stream->setSync(sync);
			sync->release();
		}
		else if (isObject<love::video::VideoStream>(env, args[1]))
		{
			auto *other = args.checkObj<love::video::VideoStream>(1);
			stream->setSync(other->getSync());
		}
		else
		{
			throw Napi::TypeError::New(env, "Bad argument #2: expected Source, VideoStream, or nil");
		}

		return env.Undefined();
	});
}

// --- Video module functions ---

static napi_value w_newVideoStream(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::video::VideoStream *stream = createVideoStream(env, args, 0);
		return pushNewObject(env, stream);
	});
}

Napi::Object openVideo(Napi::Env env)
{
	love::video::Video *inst = videoInstance();
	if (inst == nullptr)
	{
		auto *created = new love::video::theora::Video();
		love::Module::registerInstance(created);
		inst = created;
	}

	registerType(env, &love::video::VideoStream::type, &love::Object::type, {
		{ "getFilename", w_VideoStream_getFilename },
		{ "play", w_VideoStream_play },
		{ "pause", w_VideoStream_pause },
		{ "seek", w_VideoStream_seek },
		{ "rewind", w_VideoStream_rewind },
		{ "tell", w_VideoStream_tell },
		{ "isPlaying", w_VideoStream_isPlaying },
		{ "setSync", w_VideoStream_setSync },
	});

	return registerModule(env, inst, "video", {
		{ "newVideoStream", w_newVideoStream },
	});
}

} // namespace lovejs
