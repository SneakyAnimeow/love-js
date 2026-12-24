/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "graphics_internal.h"

#include "modules/graphics/ParticleSystem.h"

namespace lovejs
{

using namespace love::graphics;
using love::uint32;

static love::Colorf readColorValue(Napi::Env env, Napi::Value val)
{
	if (!val.IsArray())
		throw Napi::TypeError::New(env, "Expected a color table");

	Napi::Array arr = val.As<Napi::Array>();
	uint32_t len = arr.Length();
	float r = len > 0 ? arr.Get(uint32_t(0)).As<Napi::Number>().FloatValue() : 1.0f;
	float g = len > 1 ? arr.Get(uint32_t(1)).As<Napi::Number>().FloatValue() : 1.0f;
	float b = len > 2 ? arr.Get(uint32_t(2)).As<Napi::Number>().FloatValue() : 1.0f;
	Napi::Value av = len > 3 ? arr.Get(uint32_t(3)) : env.Undefined();
	float a = (len > 3 && !av.IsUndefined() && !av.IsNull())
		? av.As<Napi::Number>().FloatValue()
		: 1.0f;
	return love::Colorf(r, g, b, a);
}

static std::vector<love::Colorf> readColors(const Args &args)
{
	std::vector<love::Colorf> colors;
	if (args.length() == 0)
		return colors;

	if (args.length() == 1 && args[0].IsArray())
	{
		Napi::Array arr = args[0].As<Napi::Array>();
		uint32_t len = arr.Length();
		if (len > 0 && arr.Get(uint32_t(0)).IsArray())
		{
			for (uint32_t i = 0; i < len; i++)
				colors.push_back(readColorValue(args.env, arr.Get(i)));
			return colors;
		}
		if (len > 0)
			colors.push_back(readColorValue(args.env, args[0]));
		return colors;
	}

	if (args[0].IsArray())
	{
		for (size_t i = 0; i < args.length(); i++)
			colors.push_back(readColorValue(args.env, args[i]));
		return colors;
	}

	size_t n = args.length();
	if (n != 3 && (n == 0 || n % 4 != 0))
		throw love::Exception("Expected red, green, blue, and alpha. Only got %d of 4 components.", (int) (n % 4));

	size_t nColors = (n + 3) / 4;
	for (size_t i = 0; i < nColors; i++)
		colors.push_back(readColorArg(args, i * 4));
	return colors;
}

static napi_value w_ParticleSystem_clone(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		return pushNewObject(env, ps->clone());
	});
}

static napi_value w_ParticleSystem_start(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<ParticleSystem>()->start();
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_stop(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<ParticleSystem>()->stop();
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_pause(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<ParticleSystem>()->pause();
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_reset(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<ParticleSystem>()->reset();
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_emit(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		ps->emit(static_cast<uint32>(args.checkInt(0)));
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_update(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		ps->update(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_setTexture(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<ParticleSystem>()->setTexture(args.checkObj<Texture>(0));
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getTexture(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *tex = args.checkSelf<ParticleSystem>()->getTexture();
		if (tex == nullptr)
			return env.Null();
		if (dynamic_cast<Image *>(tex) != nullptr)
			return pushObject(env, static_cast<Image *>(tex));
		if (dynamic_cast<Canvas *>(tex) != nullptr)
			return pushObject(env, static_cast<Canvas *>(tex));
		return pushObject(env, tex);
	});
}

static napi_value w_ParticleSystem_setBufferSize(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		double size = args.checkNumber(0);
		if (size < 1.0 || size > static_cast<double>(ParticleSystem::MAX_PARTICLES))
			throw love::Exception("Invalid buffer size");
		ps->setBufferSize(static_cast<uint32>(size));
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getBufferSize(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<ParticleSystem>()->getBufferSize());
	});
}

static napi_value w_ParticleSystem_setEmissionRate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		ps->setEmissionRate(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getEmissionRate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<ParticleSystem>()->getEmissionRate());
	});
}

static napi_value w_ParticleSystem_setEmitterLifetime(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		ps->setEmitterLifetime(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getEmitterLifetime(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<ParticleSystem>()->getEmitterLifetime());
	});
}

static napi_value w_ParticleSystem_setParticleLifetime(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		float min = static_cast<float>(args.checkNumber(0));
		float max = static_cast<float>(args.optNumber(1, min));
		if (min < 0.0f || max < 0.0f)
			throw love::Exception("Invalid particle lifetime (must be >= 0)");
		ps->setParticleLifetime(min, max);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getParticleLifetime(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float min = 0.0f, max = 0.0f;
		args.checkSelf<ParticleSystem>()->getParticleLifetime(min, max);
		return makeTuple(env, {
			Napi::Number::New(env, min),
			Napi::Number::New(env, max),
		});
	});
}

static napi_value w_ParticleSystem_setPosition(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		ps->setPosition(static_cast<float>(args.checkNumber(0)), static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getPosition(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::Vector2 pos = args.checkSelf<ParticleSystem>()->getPosition();
		return makeTuple(env, {
			Napi::Number::New(env, pos.x),
			Napi::Number::New(env, pos.y),
		});
	});
}

static napi_value w_ParticleSystem_moveTo(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		ps->moveTo(static_cast<float>(args.checkNumber(0)), static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_setEmissionArea(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();

		ParticleSystem::AreaSpreadDistribution distribution = ParticleSystem::DISTRIBUTION_NONE;
		float x = 0.0f, y = 0.0f;
		float angle = 0.0f;
		bool directionRelativeToCenter = false;

		if (!args.isNoneOrNil(0))
		{
			distribution = checkEnum<ParticleSystem::AreaSpreadDistribution>(
				env, args[0], ParticleSystem::getConstant, "particle distribution");
		}

		if (distribution != ParticleSystem::DISTRIBUTION_NONE)
		{
			x = static_cast<float>(args.checkNumber(1));
			y = static_cast<float>(args.checkNumber(2));
			if (x < 0.0f || y < 0.0f)
				throw love::Exception("Invalid area spread parameters (must be >= 0)");
			angle = static_cast<float>(args.optNumber(3, 0.0));
			directionRelativeToCenter = args.optBool(4, false);
		}

		ps->setEmissionArea(distribution, x, y, angle, directionRelativeToCenter);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getEmissionArea(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::Vector2 params;
		float angle = 0.0f;
		bool directionRelativeToCenter = false;
		ParticleSystem::AreaSpreadDistribution distribution =
			args.checkSelf<ParticleSystem>()->getEmissionArea(params, angle, directionRelativeToCenter);
		const char *str = nullptr;
		if (!ParticleSystem::getConstant(distribution, str))
			throw love::Exception("Unknown particle distribution.");
		return makeTuple(env, {
			Napi::String::New(env, str),
			Napi::Number::New(env, params.x),
			Napi::Number::New(env, params.y),
			Napi::Number::New(env, angle),
			Napi::Boolean::New(env, directionRelativeToCenter),
		});
	});
}

static napi_value w_ParticleSystem_setDirection(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		ps->setDirection(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getDirection(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<ParticleSystem>()->getDirection());
	});
}

static napi_value w_ParticleSystem_setSpread(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		ps->setSpread(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getSpread(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<ParticleSystem>()->getSpread());
	});
}

static napi_value w_ParticleSystem_setSpeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		float min = static_cast<float>(args.checkNumber(0));
		float max = static_cast<float>(args.optNumber(1, min));
		ps->setSpeed(min, max);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getSpeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float min = 0.0f, max = 0.0f;
		args.checkSelf<ParticleSystem>()->getSpeed(min, max);
		return makeTuple(env, {
			Napi::Number::New(env, min),
			Napi::Number::New(env, max),
		});
	});
}

static napi_value w_ParticleSystem_setLinearAcceleration(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		float xmin = static_cast<float>(args.checkNumber(0));
		float ymin = static_cast<float>(args.checkNumber(1));
		float xmax = static_cast<float>(args.optNumber(2, xmin));
		float ymax = static_cast<float>(args.optNumber(3, ymin));
		ps->setLinearAcceleration(xmin, ymin, xmax, ymax);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getLinearAcceleration(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::Vector2 min, max;
		args.checkSelf<ParticleSystem>()->getLinearAcceleration(min, max);
		return makeTuple(env, {
			Napi::Number::New(env, min.x),
			Napi::Number::New(env, min.y),
			Napi::Number::New(env, max.x),
			Napi::Number::New(env, max.y),
		});
	});
}

static napi_value w_ParticleSystem_setRadialAcceleration(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		float min = static_cast<float>(args.checkNumber(0));
		float max = static_cast<float>(args.optNumber(1, min));
		ps->setRadialAcceleration(min, max);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getRadialAcceleration(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float min = 0.0f, max = 0.0f;
		args.checkSelf<ParticleSystem>()->getRadialAcceleration(min, max);
		return makeTuple(env, {
			Napi::Number::New(env, min),
			Napi::Number::New(env, max),
		});
	});
}

static napi_value w_ParticleSystem_setTangentialAcceleration(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		float min = static_cast<float>(args.checkNumber(0));
		float max = static_cast<float>(args.optNumber(1, min));
		ps->setTangentialAcceleration(min, max);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getTangentialAcceleration(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float min = 0.0f, max = 0.0f;
		args.checkSelf<ParticleSystem>()->getTangentialAcceleration(min, max);
		return makeTuple(env, {
			Napi::Number::New(env, min),
			Napi::Number::New(env, max),
		});
	});
}

static napi_value w_ParticleSystem_setLinearDamping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		float min = static_cast<float>(args.checkNumber(0));
		float max = static_cast<float>(args.optNumber(1, min));
		ps->setLinearDamping(min, max);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getLinearDamping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float min = 0.0f, max = 0.0f;
		args.checkSelf<ParticleSystem>()->getLinearDamping(min, max);
		return makeTuple(env, {
			Napi::Number::New(env, min),
			Napi::Number::New(env, max),
		});
	});
}

static napi_value w_ParticleSystem_setSizes(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();

		std::vector<float> sizes;
		if (args.length() == 1 && args[0].IsArray())
		{
			Napi::Array arr = args[0].As<Napi::Array>();
			uint32_t len = arr.Length();
			sizes.reserve(len);
			for (uint32_t i = 0; i < len; i++)
				sizes.push_back(arr.Get(i).As<Napi::Number>().FloatValue());
		}
		else
		{
			if (args.length() == 0)
				throw love::Exception("Expected at least one size.");
			sizes.reserve(args.length());
			for (size_t i = 0; i < args.length(); i++)
				sizes.push_back(static_cast<float>(args.checkNumber(i)));
		}

		if (sizes.size() > 8)
			throw love::Exception("At most eight (8) sizes may be used.");
		if (sizes.size() == 1)
			ps->setSize(sizes[0]);
		else
			ps->setSizes(sizes);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getSizes(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const std::vector<float> &sizes = args.checkSelf<ParticleSystem>()->getSizes();
		Napi::Array arr = Napi::Array::New(env, sizes.size());
		for (size_t i = 0; i < sizes.size(); i++)
			arr.Set(static_cast<uint32_t>(i), Napi::Number::New(env, sizes[i]));
		return arr;
	});
}

static napi_value w_ParticleSystem_setSizeVariation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		float variation = static_cast<float>(args.checkNumber(0));
		if (variation < 0.0f || variation > 1.0f)
			throw love::Exception("Size variation has to be between 0 and 1, inclusive.");
		ps->setSizeVariation(variation);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getSizeVariation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<ParticleSystem>()->getSizeVariation());
	});
}

static napi_value w_ParticleSystem_setRotation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		float min = static_cast<float>(args.checkNumber(0));
		float max = static_cast<float>(args.optNumber(1, min));
		ps->setRotation(min, max);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getRotation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float min = 0.0f, max = 0.0f;
		args.checkSelf<ParticleSystem>()->getRotation(min, max);
		return makeTuple(env, {
			Napi::Number::New(env, min),
			Napi::Number::New(env, max),
		});
	});
}

static napi_value w_ParticleSystem_setSpin(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		float start = static_cast<float>(args.checkNumber(0));
		float end = static_cast<float>(args.optNumber(1, start));
		ps->setSpin(start, end);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getSpin(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float start = 0.0f, end = 0.0f;
		args.checkSelf<ParticleSystem>()->getSpin(start, end);
		return makeTuple(env, {
			Napi::Number::New(env, start),
			Napi::Number::New(env, end),
		});
	});
}

static napi_value w_ParticleSystem_setSpinVariation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		ps->setSpinVariation(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getSpinVariation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<ParticleSystem>()->getSpinVariation());
	});
}

static napi_value w_ParticleSystem_setOffset(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		ps->setOffset(static_cast<float>(args.checkNumber(0)), static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getOffset(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::Vector2 offset = args.checkSelf<ParticleSystem>()->getOffset();
		return makeTuple(env, {
			Napi::Number::New(env, offset.x),
			Napi::Number::New(env, offset.y),
		});
	});
}

static napi_value w_ParticleSystem_setColors(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		std::vector<love::Colorf> colors = readColors(args);
		if (colors.size() > 8)
			throw love::Exception("At most eight (8) colors may be used.");
		ps->setColor(colors);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getColors(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<love::Colorf> colors = args.checkSelf<ParticleSystem>()->getColor();
		Napi::Array arr = Napi::Array::New(env, colors.size());
		for (size_t i = 0; i < colors.size(); i++)
		{
			const love::Colorf &c = colors[i];
			arr.Set(static_cast<uint32_t>(i), makeTuple(env, {
				Napi::Number::New(env, c.r),
				Napi::Number::New(env, c.g),
				Napi::Number::New(env, c.b),
				Napi::Number::New(env, c.a),
			}));
		}
		return arr;
	});
}

static napi_value w_ParticleSystem_setQuads(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();

		if (args.length() == 0 || args[0].IsUndefined() || args[0].IsNull())
		{
			ps->setQuads();
			return env.Undefined();
		}

		std::vector<Quad *> quads;
		if (args[0].IsArray())
		{
			Napi::Array arr = args[0].As<Napi::Array>();
			uint32_t len = arr.Length();
			quads.reserve(len);
			for (uint32_t i = 0; i < len; i++)
				quads.push_back(checkObject<Quad>(env, arr.Get(i)));
		}
		else
		{
			quads.reserve(args.length());
			for (size_t i = 0; i < args.length(); i++)
				quads.push_back(args.checkObj<Quad>(i));
		}
		ps->setQuads(quads);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getQuads(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<Quad *> quads = args.checkSelf<ParticleSystem>()->getQuads();
		Napi::Array arr = Napi::Array::New(env, quads.size());
		for (size_t i = 0; i < quads.size(); i++)
			arr.Set(static_cast<uint32_t>(i), pushObject(env, quads[i]));
		return arr;
	});
}

static napi_value w_ParticleSystem_setRelativeRotation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		ps->setRelativeRotation(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_hasRelativeRotation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<ParticleSystem>()->hasRelativeRotation());
	});
}

static napi_value w_ParticleSystem_setInsertMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ParticleSystem *ps = args.checkSelf<ParticleSystem>();
		auto mode = checkEnum<ParticleSystem::InsertMode>(
			env, args[0], ParticleSystem::getConstant, "insert mode");
		ps->setInsertMode(mode);
		return env.Undefined();
	});
}

static napi_value w_ParticleSystem_getInsertMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const char *str = nullptr;
		if (!ParticleSystem::getConstant(args.checkSelf<ParticleSystem>()->getInsertMode(), str))
			throw love::Exception("Unknown insert mode.");
		return Napi::String::New(env, str);
	});
}

static napi_value w_ParticleSystem_getCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<ParticleSystem>()->getCount());
	});
}

static napi_value w_ParticleSystem_isActive(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<ParticleSystem>()->isActive());
	});
}

static napi_value w_ParticleSystem_isPaused(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<ParticleSystem>()->isPaused());
	});
}

static napi_value w_ParticleSystem_isStopped(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<ParticleSystem>()->isStopped());
	});
}

void registerGraphicsParticleSystemType(Napi::Env env)
{
	registerType(env, &ParticleSystem::type, &Drawable::type, {
		{ "clone", w_ParticleSystem_clone },
		{ "start", w_ParticleSystem_start },
		{ "stop", w_ParticleSystem_stop },
		{ "pause", w_ParticleSystem_pause },
		{ "reset", w_ParticleSystem_reset },
		{ "emit", w_ParticleSystem_emit },
		{ "update", w_ParticleSystem_update },
		{ "setTexture", w_ParticleSystem_setTexture },
		{ "getTexture", w_ParticleSystem_getTexture },
		{ "setBufferSize", w_ParticleSystem_setBufferSize },
		{ "getBufferSize", w_ParticleSystem_getBufferSize },
		{ "setEmissionRate", w_ParticleSystem_setEmissionRate },
		{ "getEmissionRate", w_ParticleSystem_getEmissionRate },
		{ "setEmitterLifetime", w_ParticleSystem_setEmitterLifetime },
		{ "getEmitterLifetime", w_ParticleSystem_getEmitterLifetime },
		{ "setParticleLifetime", w_ParticleSystem_setParticleLifetime },
		{ "getParticleLifetime", w_ParticleSystem_getParticleLifetime },
		{ "setPosition", w_ParticleSystem_setPosition },
		{ "getPosition", w_ParticleSystem_getPosition },
		{ "moveTo", w_ParticleSystem_moveTo },
		{ "setEmissionArea", w_ParticleSystem_setEmissionArea },
		{ "getEmissionArea", w_ParticleSystem_getEmissionArea },
		{ "setDirection", w_ParticleSystem_setDirection },
		{ "getDirection", w_ParticleSystem_getDirection },
		{ "setSpread", w_ParticleSystem_setSpread },
		{ "getSpread", w_ParticleSystem_getSpread },
		{ "setSpeed", w_ParticleSystem_setSpeed },
		{ "getSpeed", w_ParticleSystem_getSpeed },
		{ "setLinearAcceleration", w_ParticleSystem_setLinearAcceleration },
		{ "getLinearAcceleration", w_ParticleSystem_getLinearAcceleration },
		{ "setRadialAcceleration", w_ParticleSystem_setRadialAcceleration },
		{ "getRadialAcceleration", w_ParticleSystem_getRadialAcceleration },
		{ "setTangentialAcceleration", w_ParticleSystem_setTangentialAcceleration },
		{ "getTangentialAcceleration", w_ParticleSystem_getTangentialAcceleration },
		{ "setLinearDamping", w_ParticleSystem_setLinearDamping },
		{ "getLinearDamping", w_ParticleSystem_getLinearDamping },
		{ "setSizes", w_ParticleSystem_setSizes },
		{ "getSizes", w_ParticleSystem_getSizes },
		{ "setSizeVariation", w_ParticleSystem_setSizeVariation },
		{ "getSizeVariation", w_ParticleSystem_getSizeVariation },
		{ "setRotation", w_ParticleSystem_setRotation },
		{ "getRotation", w_ParticleSystem_getRotation },
		{ "setSpin", w_ParticleSystem_setSpin },
		{ "getSpin", w_ParticleSystem_getSpin },
		{ "setSpinVariation", w_ParticleSystem_setSpinVariation },
		{ "getSpinVariation", w_ParticleSystem_getSpinVariation },
		{ "setOffset", w_ParticleSystem_setOffset },
		{ "getOffset", w_ParticleSystem_getOffset },
		{ "setColors", w_ParticleSystem_setColors },
		{ "getColors", w_ParticleSystem_getColors },
		{ "setQuads", w_ParticleSystem_setQuads },
		{ "getQuads", w_ParticleSystem_getQuads },
		{ "setRelativeRotation", w_ParticleSystem_setRelativeRotation },
		{ "hasRelativeRotation", w_ParticleSystem_hasRelativeRotation },
		{ "setInsertMode", w_ParticleSystem_setInsertMode },
		{ "getInsertMode", w_ParticleSystem_getInsertMode },
		{ "getCount", w_ParticleSystem_getCount },
		{ "isActive", w_ParticleSystem_isActive },
		{ "isPaused", w_ParticleSystem_isPaused },
		{ "isStopped", w_ParticleSystem_isStopped },
	});
}

} // namespace lovejs
