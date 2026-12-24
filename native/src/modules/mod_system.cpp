/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/system/System.h"
#include "modules/system/sdl/System.h"

namespace lovejs
{

using namespace love::system;

static System *systemInstance()
{
	return love::Module::getInstance<System>(love::Module::M_SYSTEM);
}

static napi_value w_getOS(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::String::New(env, systemInstance()->getOS());
	});
}

static napi_value w_getProcessorCount(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, systemInstance()->getProcessorCount());
	});
}

static napi_value w_setClipboardText(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		systemInstance()->setClipboardText(args.checkString(0));
		return env.Undefined();
	});
}

static napi_value w_getClipboardText(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::String::New(env, systemInstance()->getClipboardText());
	});
}

static napi_value w_getPowerInfo(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		int seconds = -1;
		int percent = -1;
		System::PowerState state = systemInstance()->getPowerInfo(seconds, percent);
		const char *stateStr = "unknown";
		System::getConstant(state, stateStr);

		return makeTuple(env, {
			Napi::String::New(env, stateStr),
			percent >= 0 ? Napi::Value(Napi::Number::New(env, percent)) : env.Null(),
			seconds >= 0 ? Napi::Value(Napi::Number::New(env, seconds)) : env.Null(),
		});
	});
}

static napi_value w_openURL(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, systemInstance()->openURL(args.checkString(0)));
	});
}

static napi_value w_vibrate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		systemInstance()->vibrate(args.optNumber(0, 0.5));
		return env.Undefined();
	});
}

static napi_value w_hasBackgroundMusic(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, systemInstance()->hasBackgroundMusic());
	});
}

Napi::Object openSystem(Napi::Env env)
{
	System *inst = systemInstance();
	if (inst == nullptr)
		inst = new sdl::System();

	return registerModule(env, inst, "system", {
		{ "getOS", w_getOS },
		{ "getProcessorCount", w_getProcessorCount },
		{ "setClipboardText", w_setClipboardText },
		{ "getClipboardText", w_getClipboardText },
		{ "getPowerInfo", w_getPowerInfo },
		{ "openURL", w_openURL },
		{ "vibrate", w_vibrate },
		{ "hasBackgroundMusic", w_hasBackgroundMusic },
	});
}

} // namespace lovejs
