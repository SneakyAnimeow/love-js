/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/audio/Audio.h"
#include "modules/audio/Source.h"
#include "modules/audio/RecordingDevice.h"
#include "modules/audio/Effect.h"
#include "modules/audio/Filter.h"
#include "modules/audio/openal/Audio.h"
#include "modules/audio/null/Audio.h"
#include "modules/sound/Sound.h"
#include "modules/sound/Decoder.h"
#include "modules/sound/SoundData.h"
#include "modules/sound/lullaby/Sound.h"
#include "modules/filesystem/Filesystem.h"
#include "modules/filesystem/File.h"
#include "modules/filesystem/FileData.h"
#include "common/Data.h"

#include <cmath>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace lovejs
{

using namespace love::audio;

static Audio *audioInstance()
{
	return love::Module::getInstance<Audio>(love::Module::M_AUDIO);
}

static love::sound::Sound *soundInstance()
{
	auto *sound = love::Module::getInstance<love::sound::Sound>(love::Module::M_SOUND);
	if (sound == nullptr)
	{
		auto *created = new love::sound::lullaby::Sound();
		love::Module::registerInstance(created);
		sound = created;
	}
	return sound;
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

static std::map<Filter::Parameter, float> readFilterParams(Napi::Env env, Napi::Value val)
{
	if (!val.IsObject())
		throw Napi::TypeError::New(env, "Expected object for filter");

	Napi::Object obj = val.As<Napi::Object>();
	std::map<Filter::Parameter, float> params;

	const char *typeKey = nullptr;
	Filter::getConstant(Filter::FILTER_TYPE, typeKey, Filter::TYPE_BASIC);
	Napi::Value typeVal = obj.Get(typeKey != nullptr ? typeKey : "type");
	if (typeVal.IsUndefined() || typeVal.IsNull())
		throw love::Exception("Filter type not specified.");

	Filter::Type type = checkEnum<Filter::Type>(env, typeVal, Filter::getConstant, "filter type");
	const char *typeName = nullptr;
	if (!Filter::getConstant(type, typeName) || typeName == nullptr)
		typeName = "filter";

	params[Filter::FILTER_TYPE] = static_cast<float>(static_cast<int>(type));

	Napi::Array names = obj.GetPropertyNames();
	for (uint32_t i = 0; i < names.Length(); i++)
	{
		Napi::Value keyVal = names.Get(i);
		if (!keyVal.IsString())
			continue;
		std::string keystr = keyVal.As<Napi::String>().Utf8Value();

		Filter::Parameter param;
		bool found = Filter::getConstant(keystr.c_str(), param, type);
		if (!found)
			found = Filter::getConstant(keystr.c_str(), param, Filter::TYPE_BASIC);
		if (!found)
			throw love::Exception("Invalid '%s' Filter parameter: %s", typeName, keystr.c_str());

		Napi::Value propVal = obj.Get(keyVal);
		switch (Filter::getParameterType(param))
		{
			case Filter::PARAM_FLOAT:
				if (!propVal.IsNumber())
					throw love::Exception("Bad parameter type for %s %s: number expected", typeName, keystr.c_str());
				params[param] = propVal.As<Napi::Number>().FloatValue();
				break;
			case Filter::PARAM_TYPE:
			case Filter::PARAM_MAX_ENUM:
				break;
		}
	}

	return params;
}

static Napi::Object filterToJS(Napi::Env env, const std::map<Filter::Parameter, float> &params)
{
	Napi::Object obj = Napi::Object::New(env);

	Filter::Type type = Filter::TYPE_BASIC;
	auto typeIt = params.find(Filter::FILTER_TYPE);
	if (typeIt != params.end())
		type = static_cast<Filter::Type>(static_cast<int>(typeIt->second));

	for (const auto &p : params)
	{
		const char *keystr = nullptr;
		const char *valstr = nullptr;
		if (!Filter::getConstant(p.first, keystr, type))
			Filter::getConstant(p.first, keystr, Filter::TYPE_BASIC);
		if (keystr == nullptr)
			continue;

		switch (Filter::getParameterType(p.first))
		{
			case Filter::PARAM_FLOAT:
				obj.Set(keystr, Napi::Number::New(env, p.second));
				break;
			case Filter::PARAM_TYPE:
				if (Filter::getConstant(static_cast<Filter::Type>(static_cast<int>(p.second)), valstr))
					obj.Set(keystr, Napi::String::New(env, valstr));
				break;
			case Filter::PARAM_MAX_ENUM:
				break;
		}
	}

	return obj;
}

static std::map<Effect::Parameter, float> readEffectParams(Napi::Env env, Napi::Value val)
{
	if (!val.IsObject())
		throw Napi::TypeError::New(env, "Expected object for effect");

	Napi::Object obj = val.As<Napi::Object>();
	std::map<Effect::Parameter, float> params;

	const char *typeKey = nullptr;
	Effect::getConstant(Effect::EFFECT_TYPE, typeKey, Effect::TYPE_BASIC);
	Napi::Value typeVal = obj.Get(typeKey != nullptr ? typeKey : "type");
	if (typeVal.IsUndefined() || typeVal.IsNull())
		throw love::Exception("Effect type not specified.");

	Effect::Type type = checkEnum<Effect::Type>(env, typeVal, Effect::getConstant, "effect type");
	const char *typeName = nullptr;
	if (!Effect::getConstant(type, typeName) || typeName == nullptr)
		typeName = "effect";

	params[Effect::EFFECT_TYPE] = static_cast<float>(static_cast<int>(type));

	Napi::Array names = obj.GetPropertyNames();
	for (uint32_t i = 0; i < names.Length(); i++)
	{
		Napi::Value keyVal = names.Get(i);
		if (!keyVal.IsString())
			continue;
		std::string keystr = keyVal.As<Napi::String>().Utf8Value();

		Effect::Parameter param;
		bool found = Effect::getConstant(keystr.c_str(), param, type);
		if (!found)
			found = Effect::getConstant(keystr.c_str(), param, Effect::TYPE_BASIC);
		if (!found)
			throw love::Exception("Invalid '%s' Effect parameter: %s", typeName, keystr.c_str());

		Napi::Value propVal = obj.Get(keyVal);
		switch (Effect::getParameterType(param))
		{
			case Effect::PARAM_FLOAT:
				if (!propVal.IsNumber())
					throw love::Exception("Bad parameter type for %s %s: number expected", typeName, keystr.c_str());
				params[param] = propVal.As<Napi::Number>().FloatValue();
				break;
			case Effect::PARAM_BOOL:
				if (!propVal.IsBoolean())
					throw love::Exception("Bad parameter type for %s %s: boolean expected", typeName, keystr.c_str());
				params[param] = propVal.As<Napi::Boolean>().Value() ? 1.0f : 0.0f;
				break;
			case Effect::PARAM_WAVEFORM:
			{
				if (!propVal.IsString())
					throw love::Exception("Bad parameter type for %s %s: string expected", typeName, keystr.c_str());
				std::string wfstr = propVal.As<Napi::String>().Utf8Value();
				Effect::Waveform waveform;
				if (!Effect::getConstant(wfstr.c_str(), waveform))
					throw love::Exception("Invalid waveform type: %s", wfstr.c_str());
				params[param] = static_cast<float>(static_cast<int>(waveform));
				break;
			}
			case Effect::PARAM_TYPE:
			case Effect::PARAM_MAX_ENUM:
				break;
		}
	}

	return params;
}

static Napi::Object effectToJS(Napi::Env env, const std::map<Effect::Parameter, float> &params)
{
	Napi::Object obj = Napi::Object::New(env);

	Effect::Type type = Effect::TYPE_BASIC;
	auto typeIt = params.find(Effect::EFFECT_TYPE);
	if (typeIt != params.end())
		type = static_cast<Effect::Type>(static_cast<int>(typeIt->second));

	for (const auto &p : params)
	{
		const char *keystr = nullptr;
		const char *valstr = nullptr;
		if (!Effect::getConstant(p.first, keystr, type))
			Effect::getConstant(p.first, keystr, Effect::TYPE_BASIC);
		if (keystr == nullptr)
			continue;

		switch (Effect::getParameterType(p.first))
		{
			case Effect::PARAM_FLOAT:
				obj.Set(keystr, Napi::Number::New(env, p.second));
				break;
			case Effect::PARAM_BOOL:
				obj.Set(keystr, Napi::Boolean::New(env, p.second > 0.5f));
				break;
			case Effect::PARAM_WAVEFORM:
				if (Effect::getConstant(static_cast<Effect::Waveform>(static_cast<int>(p.second)), valstr))
					obj.Set(keystr, Napi::String::New(env, valstr));
				break;
			case Effect::PARAM_TYPE:
				if (Effect::getConstant(static_cast<Effect::Type>(static_cast<int>(p.second)), valstr))
					obj.Set(keystr, Napi::String::New(env, valstr));
				break;
			case Effect::PARAM_MAX_ENUM:
				break;
		}
	}

	return obj;
}

static void readVec3(const Args &args, size_t idx, float out[3], bool zOptional, float zDefault)
{
	if (idx < args.length() && args[idx].IsArray())
	{
		Napi::Array arr = args[idx].As<Napi::Array>();
		auto readAt = [&](uint32_t i, float def) -> float {
			Napi::Value v = arr.Get(i);
			if (v.IsUndefined() || v.IsNull())
				return def;
			if (!v.IsNumber())
				throw Napi::TypeError::New(args.env, "Expected number in vector");
			return v.As<Napi::Number>().FloatValue();
		};
		out[0] = readAt(0, 0.0f);
		out[1] = readAt(1, 0.0f);
		out[2] = readAt(2, zOptional ? zDefault : 0.0f);
		return;
	}

	out[0] = static_cast<float>(args.checkNumber(idx));
	out[1] = static_cast<float>(args.checkNumber(idx + 1));
	out[2] = zOptional
		? static_cast<float>(args.optNumber(idx + 2, zDefault))
		: static_cast<float>(args.checkNumber(idx + 2));
}

static void readVec6(const Args &args, size_t idx, float out[6])
{
	if (idx < args.length() && args[idx].IsArray())
	{
		Napi::Array arr = args[idx].As<Napi::Array>();
		for (uint32_t i = 0; i < 6; i++)
		{
			Napi::Value v = arr.Get(i);
			if (v.IsUndefined() || v.IsNull())
				out[i] = 0.0f;
			else if (!v.IsNumber())
				throw Napi::TypeError::New(args.env, "Expected number in vector");
			else
				out[i] = v.As<Napi::Number>().FloatValue();
		}
		return;
	}

	for (size_t i = 0; i < 6; i++)
		out[i] = static_cast<float>(args.checkNumber(idx + i));
}

// --- Source methods ---

static napi_value w_Source_clone(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		Source *cloned = t->clone();
		return pushNewObject(env, cloned);
	});
}

static napi_value w_Source_play(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		return Napi::Boolean::New(env, t->play());
	});
}

static napi_value w_Source_stop(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<Source>()->stop();
		return env.Undefined();
	});
}

static napi_value w_Source_pause(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<Source>()->pause();
		return env.Undefined();
	});
}

static napi_value w_Source_isPlaying(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<Source>()->isPlaying());
	});
}

static napi_value w_Source_setPitch(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float p = static_cast<float>(args.checkNumber(0));
		if (std::isnan(p))
			throw love::Exception("Pitch cannot be NaN.");
		if (!std::isfinite(p) || p <= 0.0f)
			throw love::Exception("Pitch has to be non-zero, positive, finite number.");
		t->setPitch(p);
		return env.Undefined();
	});
}

static napi_value w_Source_getPitch(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Source>()->getPitch());
	});
}

static napi_value w_Source_setVolume(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		t->setVolume(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Source_getVolume(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Source>()->getVolume());
	});
}

static napi_value w_Source_seek(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		double offset = args.checkNumber(0);
		if (offset < 0)
			throw love::Exception("can't seek to a negative position");

		Source::Unit u = Source::UNIT_SECONDS;
		if (!args.isNoneOrNil(1))
			u = checkEnum<Source::Unit>(env, args[1], Source::getConstant, "time unit");

		t->seek(offset, u);
		return env.Undefined();
	});
}

static napi_value w_Source_tell(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		Source::Unit u = Source::UNIT_SECONDS;
		if (!args.isNoneOrNil(0))
			u = checkEnum<Source::Unit>(env, args[0], Source::getConstant, "time unit");
		return Napi::Number::New(env, t->tell(u));
	});
}

static napi_value w_Source_getDuration(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		Source::Unit u = Source::UNIT_SECONDS;
		if (!args.isNoneOrNil(0))
			u = checkEnum<Source::Unit>(env, args[0], Source::getConstant, "time unit");
		return Napi::Number::New(env, t->getDuration(u));
	});
}

static napi_value w_Source_setPosition(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float v[3];
		readVec3(args, 0, v, true, 0.0f);
		t->setPosition(v);
		return env.Undefined();
	});
}

static napi_value w_Source_getPosition(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float v[3] = { 0.0f, 0.0f, 0.0f };
		t->getPosition(v);
		return makeTuple(env, {
			Napi::Number::New(env, v[0]),
			Napi::Number::New(env, v[1]),
			Napi::Number::New(env, v[2]),
		});
	});
}

static napi_value w_Source_setVelocity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float v[3];
		readVec3(args, 0, v, true, 0.0f);
		t->setVelocity(v);
		return env.Undefined();
	});
}

static napi_value w_Source_getVelocity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float v[3] = { 0.0f, 0.0f, 0.0f };
		t->getVelocity(v);
		return makeTuple(env, {
			Napi::Number::New(env, v[0]),
			Napi::Number::New(env, v[1]),
			Napi::Number::New(env, v[2]),
		});
	});
}

static napi_value w_Source_setDirection(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float v[3];
		readVec3(args, 0, v, true, 0.0f);
		t->setDirection(v);
		return env.Undefined();
	});
}

static napi_value w_Source_getDirection(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float v[3] = { 0.0f, 0.0f, 0.0f };
		t->getDirection(v);
		return makeTuple(env, {
			Napi::Number::New(env, v[0]),
			Napi::Number::New(env, v[1]),
			Napi::Number::New(env, v[2]),
		});
	});
}

static napi_value w_Source_setCone(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float innerAngle = static_cast<float>(args.checkNumber(0));
		float outerAngle = static_cast<float>(args.checkNumber(1));
		float outerVolume = static_cast<float>(args.optNumber(2, 0.0));
		float outerHighGain = static_cast<float>(args.optNumber(3, 1.0));
		t->setCone(innerAngle, outerAngle, outerVolume, outerHighGain);
		return env.Undefined();
	});
}

static napi_value w_Source_getCone(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float innerAngle = 0.0f, outerAngle = 0.0f, outerVolume = 0.0f, outerHighGain = 0.0f;
		t->getCone(innerAngle, outerAngle, outerVolume, outerHighGain);
		return makeTuple(env, {
			Napi::Number::New(env, innerAngle),
			Napi::Number::New(env, outerAngle),
			Napi::Number::New(env, outerVolume),
			Napi::Number::New(env, outerHighGain),
		});
	});
}

static napi_value w_Source_setRelative(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		t->setRelative(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_Source_isRelative(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<Source>()->isRelative());
	});
}

static napi_value w_Source_setLooping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		t->setLooping(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_Source_isLooping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<Source>()->isLooping());
	});
}

static napi_value w_Source_setMinVolume(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float v = static_cast<float>(args.checkNumber(0));
		if (v < 0.0f || v > 1.0f)
			throw love::Exception("Invalid volume limit: %f. Must be in [0:1]", v);
		t->setMinVolume(v);
		return env.Undefined();
	});
}

static napi_value w_Source_setMaxVolume(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float v = static_cast<float>(args.checkNumber(0));
		if (v < 0.0f || v > 1.0f)
			throw love::Exception("Invalid volume limit: %f. Must be in [0:1]", v);
		t->setMaxVolume(v);
		return env.Undefined();
	});
}

static napi_value w_Source_getMinVolume(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Source>()->getMinVolume());
	});
}

static napi_value w_Source_getMaxVolume(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Source>()->getMaxVolume());
	});
}

static napi_value w_Source_setVolumeLimits(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float vmin = static_cast<float>(args.checkNumber(0));
		float vmax = static_cast<float>(args.checkNumber(1));
		if (vmin < 0.0f || vmin > 1.0f || vmax < 0.0f || vmax > 1.0f)
			throw love::Exception("Invalid volume limits: [%f:%f]. Must be in [0:1]", vmin, vmax);
		t->setMinVolume(vmin);
		t->setMaxVolume(vmax);
		return env.Undefined();
	});
}

static napi_value w_Source_getVolumeLimits(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		return makeTuple(env, {
			Napi::Number::New(env, t->getMinVolume()),
			Napi::Number::New(env, t->getMaxVolume()),
		});
	});
}

static napi_value w_Source_setAttenuationDistances(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float dref = static_cast<float>(args.checkNumber(0));
		float dmax = static_cast<float>(args.checkNumber(1));
		if (dref < 0.0f || dmax < 0.0f)
			throw love::Exception("Invalid distances: %f, %f. Must be > 0", dref, dmax);
		t->setReferenceDistance(dref);
		t->setMaxDistance(dmax);
		return env.Undefined();
	});
}

static napi_value w_Source_getAttenuationDistances(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		return makeTuple(env, {
			Napi::Number::New(env, t->getReferenceDistance()),
			Napi::Number::New(env, t->getMaxDistance()),
		});
	});
}

static napi_value w_Source_setRolloff(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float rolloff = static_cast<float>(args.checkNumber(0));
		if (rolloff < 0.0f)
			throw love::Exception("Invalid rolloff: %f. Must be > 0.", rolloff);
		t->setRolloffFactor(rolloff);
		return env.Undefined();
	});
}

static napi_value w_Source_getRolloff(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		return Napi::Number::New(env, t->getRolloffFactor());
	});
}

static napi_value w_Source_setAirAbsorption(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		float factor = static_cast<float>(args.checkNumber(0));
		if (factor < 0.0f)
			throw love::Exception("Invalid air absorption factor: %f. Must be > 0.", factor);
		t->setAirAbsorptionFactor(factor);
		return env.Undefined();
	});
}

static napi_value w_Source_getAirAbsorption(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		return Napi::Number::New(env, t->getAirAbsorptionFactor());
	});
}

static napi_value w_Source_getChannelCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Source>()->getChannelCount());
	});
}

static napi_value w_Source_getChannels(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Source>()->getChannelCount());
	});
}

static napi_value w_Source_getFreeBufferCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Source>()->getFreeBufferCount());
	});
}

static napi_value w_Source_queue(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		bool success = false;

		if (isObject<love::sound::SoundData>(env, args[0]))
		{
			love::sound::SoundData *sd = args.checkObj<love::sound::SoundData>(0);
			int64_t offset = 0;
			int64_t length = static_cast<int64_t>(sd->getSize());

			if (args.length() == 3)
			{
				offset = args.checkInt64(1);
				length = args.checkInt64(2);
			}
			else if (args.length() == 2)
				length = args.checkInt64(1);

			if (offset < 0 || length < 0 || static_cast<size_t>(offset) > sd->getSize() ||
				static_cast<size_t>(length) > sd->getSize() - static_cast<size_t>(offset))
				throw love::Exception("Data region out of bounds.");

			success = t->queue(
				static_cast<unsigned char *>(sd->getData()) + offset,
				static_cast<size_t>(length),
				sd->getSampleRate(),
				sd->getBitDepth(),
				sd->getChannelCount());
		}
		else
		{
			ByteSpan bytes;
			if (!tryExtractBytes(env, args[0], bytes))
				throw Napi::TypeError::New(env, "Expected SoundData or binary data");

			int64_t offset = args.checkInt64(1);
			int64_t length = args.checkInt64(2);
			int sampleRate = args.checkInt(3);
			int bitDepth = args.checkInt(4);
			int channels = args.checkInt(5);

			if (offset < 0 || length < 0 || static_cast<size_t>(offset) > bytes.size ||
				static_cast<size_t>(length) > bytes.size - static_cast<size_t>(offset))
				throw love::Exception("Data region out of bounds.");

			success = t->queue(
				const_cast<char *>(bytes.ptr) + offset,
				static_cast<size_t>(length),
				sampleRate,
				bitDepth,
				channels);
		}

		return Napi::Boolean::New(env, success);
	});
}

static napi_value w_Source_getType(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		const char *str = nullptr;
		if (!Source::getConstant(t->getType(), str))
			throw love::Exception("Unknown Source type.");
		return Napi::String::New(env, str);
	});
}

static napi_value w_Source_setFilter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();

		if (args.length() == 0 || args.isNoneOrNil(0))
			return Napi::Boolean::New(env, t->setFilter());

		std::map<Filter::Parameter, float> params = readFilterParams(env, args[0]);
		return Napi::Boolean::New(env, t->setFilter(params));
	});
}

static napi_value w_Source_getFilter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		std::map<Filter::Parameter, float> params;
		if (!t->getFilter(params))
			return env.Null();
		return filterToJS(env, params);
	});
}

static napi_value w_Source_setEffect(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		std::string name = args.checkString(0);

		bool isBool = args.length() >= 2 && args[1].IsBoolean();
		if (isBool && !args.checkBool(1))
			return Napi::Boolean::New(env, t->unsetEffect(name.c_str()));

		if (isBool || args.length() < 2 || args.isNoneOrNil(1))
			return Napi::Boolean::New(env, t->setEffect(name.c_str()));

		std::map<Filter::Parameter, float> params = readFilterParams(env, args[1]);
		return Napi::Boolean::New(env, t->setEffect(name.c_str(), params));
	});
}

static napi_value w_Source_getEffect(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		std::string name = args.checkString(0);

		std::map<Filter::Parameter, float> params;
		if (!t->getEffect(name.c_str(), params))
			return Napi::Boolean::New(env, false);

		if (params.empty())
			return Napi::Boolean::New(env, true);

		return makeTuple(env, {
			Napi::Boolean::New(env, true),
			filterToJS(env, params),
		});
	});
}

static napi_value w_Source_getActiveEffects(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Source *t = args.checkSelf<Source>();
		std::vector<std::string> list;
		t->getActiveEffects(list);

		Napi::Array arr = Napi::Array::New(env, list.size());
		for (size_t i = 0; i < list.size(); i++)
			arr.Set(static_cast<uint32_t>(i), Napi::String::New(env, list[i]));
		return arr;
	});
}

// --- RecordingDevice methods ---

static napi_value w_RecordingDevice_start(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RecordingDevice *d = args.checkSelf<RecordingDevice>();

		int samples = d->getMaxSamples();
		int samplerate = d->getSampleRate();
		int bitdepth = d->getBitDepth();
		int channels = d->getChannelCount();

		if (args.length() > 0 && !args.isNoneOrNil(0))
		{
			samples = args.checkInt(0);
			samplerate = args.optInt(1, RecordingDevice::DEFAULT_SAMPLE_RATE);
			bitdepth = args.optInt(2, RecordingDevice::DEFAULT_BIT_DEPTH);
			channels = args.optInt(3, RecordingDevice::DEFAULT_CHANNELS);
		}

		bool success = d->start(samples, samplerate, bitdepth, channels);
		return Napi::Boolean::New(env, success);
	});
}

static napi_value w_RecordingDevice_stop(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RecordingDevice *d = args.checkSelf<RecordingDevice>();

		love::sound::SoundData *s = d->getData();
		d->stop();

		if (s == nullptr)
			return env.Null();
		return pushNewObject(env, s, static_cast<int64_t>(s->getSize()));
	});
}

static napi_value w_RecordingDevice_getData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RecordingDevice *d = args.checkSelf<RecordingDevice>();

		love::sound::SoundData *s = d->getData();
		if (s == nullptr)
			return env.Null();
		return pushNewObject(env, s, static_cast<int64_t>(s->getSize()));
	});
}

static napi_value w_RecordingDevice_getSampleCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<RecordingDevice>()->getSampleCount());
	});
}

static napi_value w_RecordingDevice_getSampleRate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<RecordingDevice>()->getSampleRate());
	});
}

static napi_value w_RecordingDevice_getBitDepth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<RecordingDevice>()->getBitDepth());
	});
}

static napi_value w_RecordingDevice_getChannelCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<RecordingDevice>()->getChannelCount());
	});
}

static napi_value w_RecordingDevice_getName(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RecordingDevice *d = args.checkSelf<RecordingDevice>();
		const char *name = d->getName();
		return Napi::String::New(env, name != nullptr ? name : "");
	});
}

static napi_value w_RecordingDevice_isRecording(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<RecordingDevice>()->isRecording());
	});
}

// --- audio module functions ---

static std::vector<Source *> readSourceArray(Napi::Env env, Napi::Array arr)
{
	uint32_t len = arr.Length();
	std::vector<Source *> sources;
	sources.reserve(len);
	for (uint32_t i = 0; i < len; i++)
		sources.push_back(checkObject<Source>(env, arr.Get(i), "source"));
	return sources;
}

static std::vector<Source *> readSourceVararg(Napi::Env env, const Args &args, size_t start)
{
	std::vector<Source *> sources;
	for (size_t i = start; i < args.length(); i++)
		sources.push_back(checkObject<Source>(env, args[i], "source"));
	return sources;
}

static napi_value w_getActiveSourceCount(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, audioInstance()->getActiveSourceCount());
	});
}

static napi_value w_getActiveSources(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		auto *state = getEnvState(env);
		std::vector<Source *> active;
		for (auto &kv : state->objectCache)
		{
			auto *src = dynamic_cast<Source *>(kv.first);
			if (src != nullptr && src->isPlaying())
			{
				src->retain();
				active.push_back(src);
			}
		}

		Napi::Array arr = Napi::Array::New(env, active.size());
		size_t pushed = 0;
		try
		{
			for (; pushed < active.size(); pushed++)
			{
				arr.Set(static_cast<uint32_t>(pushed), pushObject(env, active[pushed]));
				active[pushed]->release();
			}
		}
		catch (...)
		{
			for (size_t i = pushed; i < active.size(); i++)
				active[i]->release();
			throw;
		}

		return arr;
	});
}

static napi_value w_newSource(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Audio *audio = audioInstance();
		if (audio == nullptr)
			throw love::Exception("love.audio must be loaded.");

		Source::Type stype = Source::TYPE_STREAM;
		bool hasType = false;
		if (!args.isNoneOrNil(1))
		{
			stype = checkEnum<Source::Type>(env, args[1], Source::getConstant, "source type");
			hasType = true;
			if (stype == Source::TYPE_QUEUE)
				throw love::Exception("Cannot create queueable sources using newSource. Use newQueueableSource instead.");
		}

		if (isObject<love::sound::SoundData>(env, args[0]))
		{
			auto *sd = args.checkObj<love::sound::SoundData>(0);
			Source *t = audio->newSource(sd);
			return pushNewObject(env, t);
		}

		if (isObject<love::sound::Decoder>(env, args[0]))
		{
			auto *decoder = args.checkObj<love::sound::Decoder>(0);
			if (hasType && stype == Source::TYPE_STATIC)
			{
				love::sound::SoundData *sd = soundInstance()->newSoundData(decoder);
				ReleaseList owned;
				owned.add(sd);
				Source *t = audio->newSource(sd);
				return pushNewObject(env, t);
			}

			Source *t = audio->newSource(decoder);
			return pushNewObject(env, t);
		}

		ReleaseList owned;
		love::filesystem::FileData *fd = resolveFileData(env, args[0], owned);
		love::sound::Decoder *decoder = soundInstance()->newDecoder(fd, love::sound::Decoder::DEFAULT_BUFFER_SIZE);
		if (decoder == nullptr)
			throw love::Exception("Extension \"%s\" not supported.", fd->getExtension().c_str());
		owned.add(decoder);

		if (hasType && stype == Source::TYPE_STATIC)
		{
			love::sound::SoundData *sd = soundInstance()->newSoundData(decoder);
			owned.add(sd);
			Source *t = audio->newSource(sd);
			return pushNewObject(env, t);
		}

		Source *t = audio->newSource(decoder);
		return pushNewObject(env, t);
	});
}

static napi_value w_newQueueableSource(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int sampleRate = args.checkInt(0);
		int bitDepth = args.checkInt(1);
		int channels = args.checkInt(2);
		int buffers = args.optInt(3, 0);

		Source *t = audioInstance()->newSource(sampleRate, bitDepth, channels, buffers);
		return pushNewObject(env, t);
	});
}

static napi_value w_play(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Audio *audio = audioInstance();

		if (args.length() == 0)
			throw Napi::TypeError::New(env, "Expected Source");

		if (args[0].IsArray())
			return Napi::Boolean::New(env, audio->play(readSourceArray(env, args[0].As<Napi::Array>())));

		if (args.length() > 1)
			return Napi::Boolean::New(env, audio->play(readSourceVararg(env, args, 0)));

		Source *s = args.checkObj<Source>(0);
		return Napi::Boolean::New(env, audio->play(s));
	});
}

static napi_value w_stop(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Audio *audio = audioInstance();

		if (args.length() == 0)
		{
			audio->stop();
			return env.Undefined();
		}

		if (args[0].IsArray())
		{
			audio->stop(readSourceArray(env, args[0].As<Napi::Array>()));
			return env.Undefined();
		}

		if (args.length() > 1)
		{
			audio->stop(readSourceVararg(env, args, 0));
			return env.Undefined();
		}

		Source *s = args.checkObj<Source>(0);
		s->stop();
		return env.Undefined();
	});
}

static napi_value w_pause(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Audio *audio = audioInstance();

		if (args.length() == 0)
		{
			std::vector<Source *> sources = audio->pause();
			Napi::Array arr = Napi::Array::New(env, sources.size());
			for (size_t i = 0; i < sources.size(); i++)
				arr.Set(static_cast<uint32_t>(i), pushObject(env, sources[i]));
			return arr;
		}

		if (args[0].IsArray())
		{
			audio->pause(readSourceArray(env, args[0].As<Napi::Array>()));
			return env.Undefined();
		}

		if (args.length() > 1)
		{
			audio->pause(readSourceVararg(env, args, 0));
			return env.Undefined();
		}

		Source *s = args.checkObj<Source>(0);
		s->pause();
		return env.Undefined();
	});
}

static napi_value w_setVolume(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		audioInstance()->setVolume(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_getVolume(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, audioInstance()->getVolume());
	});
}

static napi_value w_setPosition(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float v[3];
		readVec3(args, 0, v, true, 0.0f);
		audioInstance()->setPosition(v);
		return env.Undefined();
	});
}

static napi_value w_getPosition(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		float v[3] = { 0.0f, 0.0f, 0.0f };
		audioInstance()->getPosition(v);
		return makeTuple(env, {
			Napi::Number::New(env, v[0]),
			Napi::Number::New(env, v[1]),
			Napi::Number::New(env, v[2]),
		});
	});
}

static napi_value w_setOrientation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float v[6];
		readVec6(args, 0, v);
		audioInstance()->setOrientation(v);
		return env.Undefined();
	});
}

static napi_value w_getOrientation(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		float v[6] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
		audioInstance()->getOrientation(v);
		return makeTuple(env, {
			Napi::Number::New(env, v[0]),
			Napi::Number::New(env, v[1]),
			Napi::Number::New(env, v[2]),
			Napi::Number::New(env, v[3]),
			Napi::Number::New(env, v[4]),
			Napi::Number::New(env, v[5]),
		});
	});
}

static napi_value w_setVelocity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float v[3];
		readVec3(args, 0, v, true, 0.0f);
		audioInstance()->setVelocity(v);
		return env.Undefined();
	});
}

static napi_value w_getVelocity(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		float v[3] = { 0.0f, 0.0f, 0.0f };
		audioInstance()->getVelocity(v);
		return makeTuple(env, {
			Napi::Number::New(env, v[0]),
			Napi::Number::New(env, v[1]),
			Napi::Number::New(env, v[2]),
		});
	});
}

static napi_value w_setDopplerScale(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		audioInstance()->setDopplerScale(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_getDopplerScale(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, audioInstance()->getDopplerScale());
	});
}

static napi_value w_setDistanceModel(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Audio::DistanceModel model = checkEnum<Audio::DistanceModel>(
			env, args[0], Audio::getConstant, "distance model");
		audioInstance()->setDistanceModel(model);
		return env.Undefined();
	});
}

static napi_value w_getDistanceModel(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Audio::DistanceModel model = audioInstance()->getDistanceModel();
		const char *str = nullptr;
		if (!Audio::getConstant(model, str))
			return env.Null();
		return Napi::String::New(env, str);
	});
}

static napi_value w_getRecordingDevices(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		const std::vector<RecordingDevice *> &devices = audioInstance()->getRecordingDevices();
		Napi::Array arr = Napi::Array::New(env, devices.size());
		for (size_t i = 0; i < devices.size(); i++)
			arr.Set(static_cast<uint32_t>(i), pushObject(env, devices[i]));
		return arr;
	});
}

static napi_value w_setEffect(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Audio *audio = audioInstance();
		std::string name = args.checkString(0);

		if (args.length() < 2 || args.isNoneOrNil(1) ||
			(args[1].IsBoolean() && !args.checkBool(1)))
			return Napi::Boolean::New(env, audio->unsetEffect(name.c_str()));

		std::map<Effect::Parameter, float> params = readEffectParams(env, args[1]);
		return Napi::Boolean::New(env, audio->setEffect(name.c_str(), params));
	});
}

static napi_value w_getEffect(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Audio *audio = audioInstance();
		std::string name = args.checkString(0);

		std::map<Effect::Parameter, float> params;
		if (!audio->getEffect(name.c_str(), params))
			return env.Null();

		return effectToJS(env, params);
	});
}

static napi_value w_getActiveEffects(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		std::vector<std::string> list;
		audioInstance()->getActiveEffects(list);
		Napi::Array arr = Napi::Array::New(env, list.size());
		for (size_t i = 0; i < list.size(); i++)
			arr.Set(static_cast<uint32_t>(i), Napi::String::New(env, list[i]));
		return arr;
	});
}

static napi_value w_getMaxSceneEffects(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, audioInstance()->getMaxSceneEffects());
	});
}

static napi_value w_getMaxSourceEffects(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, audioInstance()->getMaxSourceEffects());
	});
}

static napi_value w_isEffectsSupported(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, audioInstance()->isEFXsupported());
	});
}

static napi_value w_setMixWithSystem(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, Audio::setMixWithSystem(args.checkBool(0)));
	});
}

Napi::Object openAudio(Napi::Env env)
{
	Audio *inst = love::Module::getInstance<Audio>(love::Module::M_AUDIO);
	if (inst == nullptr)
	{
		try
		{
			auto *openalAudio = new love::audio::openal::Audio();
			love::Module::registerInstance(openalAudio);
			inst = openalAudio;
		}
		catch (const love::Exception &e)
		{
			std::cout << e.what() << std::endl;
		}
		catch (const std::exception &e)
		{
			std::cout << e.what() << std::endl;
		}
	}

	if (inst == nullptr)
	{
		try
		{
			auto *nullAudio = new love::audio::null::Audio();
			love::Module::registerInstance(nullAudio);
			inst = nullAudio;
		}
		catch (const love::Exception &e)
		{
			std::cout << e.what() << std::endl;
		}
		catch (const std::exception &e)
		{
			std::cout << e.what() << std::endl;
		}
	}

	if (inst == nullptr)
		throw love::Exception("Could not open any audio module.");

	registerType(env, &Source::type, &love::Object::type, {
		{ "clone", w_Source_clone },
		{ "play", w_Source_play },
		{ "stop", w_Source_stop },
		{ "pause", w_Source_pause },
		{ "isPlaying", w_Source_isPlaying },
		{ "setPitch", w_Source_setPitch },
		{ "getPitch", w_Source_getPitch },
		{ "setVolume", w_Source_setVolume },
		{ "getVolume", w_Source_getVolume },
		{ "seek", w_Source_seek },
		{ "tell", w_Source_tell },
		{ "getDuration", w_Source_getDuration },
		{ "setPosition", w_Source_setPosition },
		{ "getPosition", w_Source_getPosition },
		{ "setVelocity", w_Source_setVelocity },
		{ "getVelocity", w_Source_getVelocity },
		{ "setDirection", w_Source_setDirection },
		{ "getDirection", w_Source_getDirection },
		{ "setCone", w_Source_setCone },
		{ "getCone", w_Source_getCone },
		{ "setRelative", w_Source_setRelative },
		{ "isRelative", w_Source_isRelative },
		{ "setLooping", w_Source_setLooping },
		{ "isLooping", w_Source_isLooping },
		{ "setMinVolume", w_Source_setMinVolume },
		{ "setMaxVolume", w_Source_setMaxVolume },
		{ "getMinVolume", w_Source_getMinVolume },
		{ "getMaxVolume", w_Source_getMaxVolume },
		{ "setVolumeLimits", w_Source_setVolumeLimits },
		{ "getVolumeLimits", w_Source_getVolumeLimits },
		{ "setAttenuationDistances", w_Source_setAttenuationDistances },
		{ "getAttenuationDistances", w_Source_getAttenuationDistances },
		{ "setRolloff", w_Source_setRolloff },
		{ "getRolloff", w_Source_getRolloff },
		{ "setAirAbsorption", w_Source_setAirAbsorption },
		{ "getAirAbsorption", w_Source_getAirAbsorption },
		{ "getChannelCount", w_Source_getChannelCount },
		{ "getChannels", w_Source_getChannels },
		{ "getFreeBufferCount", w_Source_getFreeBufferCount },
		{ "queue", w_Source_queue },
		{ "getType", w_Source_getType },
		{ "setFilter", w_Source_setFilter },
		{ "getFilter", w_Source_getFilter },
		{ "setEffect", w_Source_setEffect },
		{ "getEffect", w_Source_getEffect },
		{ "getActiveEffects", w_Source_getActiveEffects },
	});

	registerType(env, &RecordingDevice::type, &love::Object::type, {
		{ "start", w_RecordingDevice_start },
		{ "stop", w_RecordingDevice_stop },
		{ "getData", w_RecordingDevice_getData },
		{ "getName", w_RecordingDevice_getName },
		{ "getSampleCount", w_RecordingDevice_getSampleCount },
		{ "getSampleRate", w_RecordingDevice_getSampleRate },
		{ "getBitDepth", w_RecordingDevice_getBitDepth },
		{ "getChannelCount", w_RecordingDevice_getChannelCount },
		{ "isRecording", w_RecordingDevice_isRecording },
	});

	return registerModule(env, inst, "audio", {
		{ "getActiveSourceCount", w_getActiveSourceCount },
		{ "getActiveSources", w_getActiveSources },
		{ "newSource", w_newSource },
		{ "newQueueableSource", w_newQueueableSource },
		{ "play", w_play },
		{ "stop", w_stop },
		{ "pause", w_pause },
		{ "setVolume", w_setVolume },
		{ "getVolume", w_getVolume },
		{ "setPosition", w_setPosition },
		{ "getPosition", w_getPosition },
		{ "setOrientation", w_setOrientation },
		{ "getOrientation", w_getOrientation },
		{ "setVelocity", w_setVelocity },
		{ "getVelocity", w_getVelocity },
		{ "setDopplerScale", w_setDopplerScale },
		{ "getDopplerScale", w_getDopplerScale },
		{ "setDistanceModel", w_setDistanceModel },
		{ "getDistanceModel", w_getDistanceModel },
		{ "setEffect", w_setEffect },
		{ "getEffect", w_getEffect },
		{ "getActiveEffects", w_getActiveEffects },
		{ "getMaxSceneEffects", w_getMaxSceneEffects },
		{ "getMaxSourceEffects", w_getMaxSourceEffects },
		{ "isEffectsSupported", w_isEffectsSupported },
		{ "getRecordingDevices", w_getRecordingDevices },
		{ "setMixWithSystem", w_setMixWithSystem },
	});
}

} // namespace lovejs
