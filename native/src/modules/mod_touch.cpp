/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/touch/Touch.h"
#include "modules/touch/sdl/Touch.h"

namespace lovejs
{

using namespace love::touch;

static Touch *touchInstance()
{
	return love::Module::getInstance<Touch>(love::Module::M_TOUCH);
}

// Touch IDs are int64_t in LÖVE (lightuserdata in Lua). Accept Number, BigInt,
// and External (from SDL touch event Variants) for interoperability, and return
// them as Numbers for JS ergonomics.
static int64_t checkTouchId(Napi::Env env, Napi::Value val)
{
	if (val.IsNumber())
		return static_cast<int64_t>(val.As<Napi::Number>().DoubleValue());

	if (val.IsBigInt())
	{
		bool lossless = false;
		return val.As<Napi::BigInt>().Int64Value(&lossless);
	}

	if (val.IsExternal())
		return static_cast<int64_t>(reinterpret_cast<intptr_t>(val.As<Napi::External<void>>().Data()));

	throw Napi::TypeError::New(env, "Bad argument #1: touch id (number, bigint, or external) expected");
}

static napi_value w_getTouches(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		const std::vector<Touch::TouchInfo> &touches = touchInstance()->getTouches();
		Napi::Array arr = Napi::Array::New(env, touches.size());
		for (size_t i = 0; i < touches.size(); i++)
			arr.Set(static_cast<uint32_t>(i), Napi::Number::New(env, static_cast<double>(touches[i].id)));
		return arr;
	});
}

static napi_value w_getPosition(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int64_t id = checkTouchId(env, args[0]);
		const Touch::TouchInfo &touch = touchInstance()->getTouch(id);
		return makeTuple(env, {
			Napi::Number::New(env, touch.x),
			Napi::Number::New(env, touch.y),
		});
	});
}

static napi_value w_getPressure(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int64_t id = checkTouchId(env, args[0]);
		const Touch::TouchInfo &touch = touchInstance()->getTouch(id);
		return Napi::Number::New(env, touch.pressure);
	});
}

Napi::Object openTouch(Napi::Env env)
{
	Touch *inst = touchInstance();
	if (inst == nullptr)
		inst = new sdl::Touch();

	return registerModule(env, inst, "touch", {
		{ "getTouches", w_getTouches },
		{ "getPosition", w_getPosition },
		{ "getPressure", w_getPressure },
	});
}

} // namespace lovejs
