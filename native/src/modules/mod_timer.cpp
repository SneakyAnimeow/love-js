/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/timer/Timer.h"

namespace lovejs
{

using namespace love::timer;

static Timer *timerInstance()
{
	return love::Module::getInstance<Timer>(love::Module::M_TIMER);
}

static napi_value w_step(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, timerInstance()->step());
	});
}

static napi_value w_sleep(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		timerInstance()->sleep(args.checkNumber(0));
		return env.Undefined();
	});
}

static napi_value w_getDelta(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, timerInstance()->getDelta());
	});
}

static napi_value w_getFPS(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, timerInstance()->getFPS());
	});
}

static napi_value w_getAverageDelta(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, timerInstance()->getAverageDelta());
	});
}

static napi_value w_getTime(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, Timer::getTime());
	});
}

Napi::Object openTimer(Napi::Env env)
{
	Timer *inst = timerInstance();
	if (inst == nullptr)
		inst = new Timer();

	return registerModule(env, inst, "timer", {
		{ "step", w_step },
		{ "sleep", w_sleep },
		{ "getDelta", w_getDelta },
		{ "getFPS", w_getFPS },
		{ "getAverageDelta", w_getAverageDelta },
		{ "getTime", w_getTime },
	});
}

} // namespace lovejs
