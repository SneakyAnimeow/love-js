/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/sound/Sound.h"
#include "modules/sound/Decoder.h"
#include "modules/sound/SoundData.h"
#include "modules/sound/lullaby/Sound.h"
#include "modules/filesystem/Filesystem.h"
#include "modules/filesystem/File.h"
#include "modules/filesystem/FileData.h"
#include "common/Data.h"

#include <string>
#include <vector>

namespace lovejs
{

using namespace love::sound;

static Sound *soundInstance()
{
	return love::Module::getInstance<Sound>(love::Module::M_SOUND);
}

static love::filesystem::Filesystem *filesystemInstance()
{
	auto *fs = love::Module::getInstance<love::filesystem::Filesystem>(love::Module::M_FILESYSTEM);
	if (fs == nullptr)
		throw love::Exception("love.filesystem must be loaded.");
	return fs;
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

// Resolves a filename, File, FileData, or generic Data argument into a FileData.
// Any objects created/retained while resolving are added to `owned`.
static love::filesystem::FileData *resolveFileData(Napi::Env env, Napi::Value val, ReleaseList &owned)
{
	if (val.IsString())
	{
		std::string path = val.As<Napi::String>().Utf8Value();
		love::filesystem::FileData *fd = filesystemInstance()->read(path.c_str());
		if (fd == nullptr)
			throw love::Exception("Could not open sound file: %s", path.c_str());
		owned.add(fd);
		return fd;
	}

	if (isObject<love::filesystem::File>(env, val))
	{
		love::filesystem::File *file = checkObject<love::filesystem::File>(env, val);
		love::filesystem::FileData *fd = file->read();
		if (fd == nullptr)
			throw love::Exception("Could not read sound file.");
		owned.add(fd);
		return fd;
	}

	if (isObject<love::filesystem::FileData>(env, val))
	{
		love::filesystem::FileData *fd = checkObject<love::filesystem::FileData>(env, val);
		fd->retain();
		owned.add(fd);
		return fd;
	}

	if (isObject<love::Data>(env, val))
	{
		love::Data *data = checkObject<love::Data>(env, val);
		love::filesystem::FileData *fd = filesystemInstance()->newFileData(data->getData(), data->getSize(), "sound");
		owned.add(fd);
		return fd;
	}

	throw Napi::TypeError::New(env, "Expected filename, File, FileData, or Data");
}

// --- Decoder methods ---

static napi_value w_Decoder_clone(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Decoder *t = args.checkSelf<Decoder>();
		Decoder *cloned = t->clone();
		return pushNewObject(env, cloned);
	});
}

static napi_value w_Decoder_getChannelCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Decoder *t = args.checkSelf<Decoder>();
		return Napi::Number::New(env, t->getChannelCount());
	});
}

static napi_value w_Decoder_getChannels(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Decoder *t = args.checkSelf<Decoder>();
		return Napi::Number::New(env, t->getChannelCount());
	});
}

static napi_value w_Decoder_getBitDepth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Decoder *t = args.checkSelf<Decoder>();
		return Napi::Number::New(env, t->getBitDepth());
	});
}

static napi_value w_Decoder_getSampleRate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Decoder *t = args.checkSelf<Decoder>();
		return Napi::Number::New(env, t->getSampleRate());
	});
}

static napi_value w_Decoder_getDuration(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Decoder *t = args.checkSelf<Decoder>();
		return Napi::Number::New(env, t->getDuration());
	});
}

static napi_value w_Decoder_decode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Decoder *t = args.checkSelf<Decoder>();

		int decoded = t->decode();
		if (decoded <= 0)
			return env.Null();

		int bytesPerSample = (t->getBitDepth() / 8) * t->getChannelCount();
		if (bytesPerSample <= 0)
			return env.Null();

		int samples = decoded / bytesPerSample;
		SoundData *s = soundInstance()->newSoundData(
			t->getBuffer(), samples, t->getSampleRate(), t->getBitDepth(), t->getChannelCount());
		return pushNewObject(env, s, static_cast<int64_t>(s->getSize()));
	});
}

static napi_value w_Decoder_seek(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Decoder *t = args.checkSelf<Decoder>();
		double offset = args.checkNumber(0);

		if (offset < 0)
			throw love::Exception("can't seek to a negative position");
		else if (offset == 0)
			t->rewind();
		else
			t->seek(offset);

		return env.Undefined();
	});
}

// --- SoundData methods ---

static napi_value w_SoundData_clone(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SoundData *t = args.checkSelf<SoundData>();
		SoundData *cloned = t->clone();
		return pushNewObject(env, cloned, static_cast<int64_t>(cloned->getSize()));
	});
}

static napi_value w_SoundData_getChannelCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SoundData *t = args.checkSelf<SoundData>();
		return Napi::Number::New(env, t->getChannelCount());
	});
}

static napi_value w_SoundData_getChannels(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SoundData *t = args.checkSelf<SoundData>();
		return Napi::Number::New(env, t->getChannelCount());
	});
}

static napi_value w_SoundData_getBitDepth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SoundData *t = args.checkSelf<SoundData>();
		return Napi::Number::New(env, t->getBitDepth());
	});
}

static napi_value w_SoundData_getSampleRate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SoundData *t = args.checkSelf<SoundData>();
		return Napi::Number::New(env, t->getSampleRate());
	});
}

static napi_value w_SoundData_getSampleCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SoundData *t = args.checkSelf<SoundData>();
		return Napi::Number::New(env, t->getSampleCount());
	});
}

static napi_value w_SoundData_getDuration(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SoundData *t = args.checkSelf<SoundData>();
		return Napi::Number::New(env, t->getDuration());
	});
}

static napi_value w_SoundData_setSample(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SoundData *sd = args.checkSelf<SoundData>();
		int i = args.checkInt(0);

		if (args.length() > 2)
		{
			int channel = args.checkInt(1);
			float sample = static_cast<float>(args.checkNumber(2));
			sd->setSample(i, channel, sample);
		}
		else
		{
			float sample = static_cast<float>(args.checkNumber(1));
			sd->setSample(i, sample);
		}

		return env.Undefined();
	});
}

static napi_value w_SoundData_getSample(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SoundData *sd = args.checkSelf<SoundData>();
		int i = args.checkInt(0);

		if (args.length() > 1)
		{
			int channel = args.checkInt(1);
			return Napi::Number::New(env, sd->getSample(i, channel));
		}

		return Napi::Number::New(env, sd->getSample(i));
	});
}

// --- sound module functions ---

static napi_value w_newDecoder(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ReleaseList owned;
		love::filesystem::FileData *data = resolveFileData(env, args[0], owned);
		int bufferSize = args.optInt(1, Decoder::DEFAULT_BUFFER_SIZE);

		Decoder *t = soundInstance()->newDecoder(data, bufferSize);
		if (t == nullptr)
			throw love::Exception("Extension \"%s\" not supported.", data->getExtension().c_str());

		return pushNewObject(env, t);
	});
}

static napi_value w_newSoundData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SoundData *t = nullptr;

		if (args[0].IsNumber())
		{
			int samples = args.checkInt(0);
			int sampleRate = args.optInt(1, Decoder::DEFAULT_SAMPLE_RATE);
			int bitDepth = args.optInt(2, Decoder::DEFAULT_BIT_DEPTH);
			int channels = args.optInt(3, Decoder::DEFAULT_CHANNELS);
			t = soundInstance()->newSoundData(samples, sampleRate, bitDepth, channels);
		}
		else if (isObject<Decoder>(env, args[0]))
		{
			Decoder *decoder = args.checkObj<Decoder>(0);
			t = soundInstance()->newSoundData(decoder);
		}
		else
		{
			ReleaseList owned;
			love::filesystem::FileData *fd = resolveFileData(env, args[0], owned);
			Decoder *decoder = soundInstance()->newDecoder(fd, Decoder::DEFAULT_BUFFER_SIZE);
			if (decoder == nullptr)
				throw love::Exception("Extension \"%s\" not supported.", fd->getExtension().c_str());
			owned.add(decoder);
			t = soundInstance()->newSoundData(decoder);
		}

		return pushNewObject(env, t, static_cast<int64_t>(t->getSize()));
	});
}

Napi::Object openSound(Napi::Env env)
{
	Sound *inst = soundInstance();
	if (inst == nullptr)
	{
		auto *created = new love::sound::lullaby::Sound();
		love::Module::registerInstance(created);
		inst = created;
	}

	registerType(env, &Decoder::type, &love::Object::type, {
		{ "clone", w_Decoder_clone },
		{ "getChannels", w_Decoder_getChannels },
		{ "getChannelCount", w_Decoder_getChannelCount },
		{ "getBitDepth", w_Decoder_getBitDepth },
		{ "getSampleRate", w_Decoder_getSampleRate },
		{ "getDuration", w_Decoder_getDuration },
		{ "decode", w_Decoder_decode },
		{ "seek", w_Decoder_seek },
	});

	registerType(env, &SoundData::type, &love::Data::type, {
		{ "clone", w_SoundData_clone },
		{ "getBitDepth", w_SoundData_getBitDepth },
		{ "getChannelCount", w_SoundData_getChannelCount },
		{ "getChannels", w_SoundData_getChannels },
		{ "getDuration", w_SoundData_getDuration },
		{ "getSampleCount", w_SoundData_getSampleCount },
		{ "getSampleRate", w_SoundData_getSampleRate },
		{ "setSample", w_SoundData_setSample },
		{ "getSample", w_SoundData_getSample },
	});

	return registerModule(env, inst, "sound", {
		{ "newDecoder", w_newDecoder },
		{ "newSoundData", w_newSoundData },
	});
}

} // namespace lovejs
