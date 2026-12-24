/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "graphics_internal.h"

#include <cstring>
#include <unordered_map>

#include "modules/graphics/SpriteBatch.h"

namespace lovejs
{

using namespace love::graphics;

static napi_value w_SpriteBatch_add(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SpriteBatch *sb = args.checkSelf<SpriteBatch>();

		Quad *quad = nullptr;
		size_t idx = 0;
		if (isObject<Quad>(env, args[0]))
		{
			quad = args.checkObj<Quad>(0);
			idx = 1;
		}

		love::Matrix4 m = readTransformMatrixArg(env, args, idx);
		int index = quad ? sb->add(quad, m) : sb->add(m);
		return Napi::Number::New(env, index + 1);
	});
}

static napi_value w_SpriteBatch_set(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SpriteBatch *sb = args.checkSelf<SpriteBatch>();
		int index = args.checkInt(0) - 1;

		Quad *quad = nullptr;
		size_t idx = 1;
		if (isObject<Quad>(env, args[1]))
		{
			quad = args.checkObj<Quad>(1);
			idx = 2;
		}

		love::Matrix4 m = readTransformMatrixArg(env, args, idx);
		if (quad)
			sb->add(quad, m, index);
		else
			sb->add(m, index);
		return env.Undefined();
	});
}

static napi_value w_SpriteBatch_clear(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<SpriteBatch>()->clear();
		return env.Undefined();
	});
}

static napi_value w_SpriteBatch_flush(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<SpriteBatch>()->flush();
		return env.Undefined();
	});
}

static napi_value w_SpriteBatch_setTexture(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<SpriteBatch>()->setTexture(args.checkObj<Texture>(0));
		return env.Undefined();
	});
}

static napi_value w_SpriteBatch_getTexture(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *tex = args.checkSelf<SpriteBatch>()->getTexture();
		if (tex == nullptr)
			return env.Null();

		if (dynamic_cast<Image *>(tex) != nullptr)
			return pushObject(env, static_cast<Image *>(tex));
		if (dynamic_cast<Canvas *>(tex) != nullptr)
			return pushObject(env, static_cast<Canvas *>(tex));
		return pushObject(env, tex);
	});
}

static napi_value w_SpriteBatch_setColor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SpriteBatch *sb = args.checkSelf<SpriteBatch>();
		if (args.length() == 0)
			sb->setColor();
		else
			sb->setColor(readColorArg(args, 0));
		return env.Undefined();
	});
}

static napi_value w_SpriteBatch_getColor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		bool active = false;
		love::Colorf c = args.checkSelf<SpriteBatch>()->getColor(active);
		if (!active)
			return env.Null();
		return makeTuple(env, {
			Napi::Number::New(env, c.r),
			Napi::Number::New(env, c.g),
			Napi::Number::New(env, c.b),
			Napi::Number::New(env, c.a),
		});
	});
}

static napi_value w_SpriteBatch_getCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<SpriteBatch>()->getCount());
	});
}

static napi_value w_SpriteBatch_getBufferSize(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<SpriteBatch>()->getBufferSize());
	});
}

static napi_value w_SpriteBatch_setBufferSize(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		// SpriteBatch automatically grows its buffer in LÖVE 11.x.
		Args args(rawEnv, info);
		args.checkSelf<SpriteBatch>();
		args.checkInt(0);
		return env.Undefined();
	});
}

static napi_value w_SpriteBatch_setDrawRange(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		SpriteBatch *sb = args.checkSelf<SpriteBatch>();
		if (args.isNoneOrNil(0))
			sb->setDrawRange();
		else
			sb->setDrawRange(args.checkInt(0) - 1, args.checkInt(1));
		return env.Undefined();
	});
}

static napi_value w_SpriteBatch_getDrawRange(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int start = 0, count = 0;
		if (!args.checkSelf<SpriteBatch>()->getDrawRange(start, count))
			return env.Null();
		return makeTuple(env, {
			Napi::Number::New(env, start + 1),
			Napi::Number::New(env, count),
		});
	});
}

static napi_value w_SpriteBatch_attachAttribute(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<SpriteBatch>()->attachAttribute(args.checkString(0), args.checkObj<Mesh>(1));
		return env.Undefined();
	});
}

void registerGraphicsSpriteBatchType(Napi::Env env)
{
	registerType(env, &SpriteBatch::type, &Drawable::type, {
		{ "add", w_SpriteBatch_add },
		{ "set", w_SpriteBatch_set },
		{ "clear", w_SpriteBatch_clear },
		{ "flush", w_SpriteBatch_flush },
		{ "setTexture", w_SpriteBatch_setTexture },
		{ "getTexture", w_SpriteBatch_getTexture },
		{ "setColor", w_SpriteBatch_setColor },
		{ "getColor", w_SpriteBatch_getColor },
		{ "getCount", w_SpriteBatch_getCount },
		{ "getBufferSize", w_SpriteBatch_getBufferSize },
		{ "setBufferSize", w_SpriteBatch_setBufferSize },
		{ "setDrawRange", w_SpriteBatch_setDrawRange },
		{ "getDrawRange", w_SpriteBatch_getDrawRange },
		{ "attachAttribute", w_SpriteBatch_attachAttribute },
	});
}

} // namespace lovejs
