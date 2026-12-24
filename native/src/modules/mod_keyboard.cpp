/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/keyboard/Keyboard.h"
#include "modules/keyboard/sdl/Keyboard.h"

namespace lovejs
{

using namespace love::keyboard;

static Keyboard *kbInstance()
{
	return love::Module::getInstance<Keyboard>(love::Module::M_KEYBOARD);
}

static napi_value w_setKeyRepeat(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		kbInstance()->setKeyRepeat(args.toBool(0));
		return env.Undefined();
	});
}

static napi_value w_hasKeyRepeat(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, kbInstance()->hasKeyRepeat());
	});
}

static napi_value w_isDown(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<Keyboard::Key> keys;
		keys.reserve(args.length());
		for (size_t i = 0; i < args.length(); i++)
			keys.push_back(checkEnum<Keyboard::Key>(env, args[i], Keyboard::getConstant, "key constant"));
		return Napi::Boolean::New(env, kbInstance()->isDown(keys));
	});
}

static napi_value w_isScancodeDown(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<Keyboard::Scancode> scancodes;
		scancodes.reserve(args.length());
		for (size_t i = 0; i < args.length(); i++)
			scancodes.push_back(checkEnum<Keyboard::Scancode>(env, args[i], Keyboard::getConstant, "scancode"));
		return Napi::Boolean::New(env, kbInstance()->isScancodeDown(scancodes));
	});
}

static napi_value w_getKeyFromScancode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto sc = checkEnum<Keyboard::Scancode>(env, args[0], Keyboard::getConstant, "scancode");
		Keyboard::Key key = kbInstance()->getKeyFromScancode(sc);
		const char *name = "unknown";
		Keyboard::getConstant(key, name);
		return Napi::String::New(env, name);
	});
}

static napi_value w_getScancodeFromKey(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto key = checkEnum<Keyboard::Key>(env, args[0], Keyboard::getConstant, "key constant");
		Keyboard::Scancode sc = kbInstance()->getScancodeFromKey(key);
		const char *name = "unknown";
		Keyboard::getConstant(sc, name);
		return Napi::String::New(env, name);
	});
}

static napi_value w_setTextInput(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		bool enable = args.toBool(0);
		if (args.length() >= 5)
		{
			double x = args.checkNumber(1);
			double y = args.checkNumber(2);
			double w = args.checkNumber(3);
			double h = args.checkNumber(4);
			kbInstance()->setTextInput(enable, x, y, w, h);
		}
		else
		{
			kbInstance()->setTextInput(enable);
		}
		return env.Undefined();
	});
}

static napi_value w_hasTextInput(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, kbInstance()->hasTextInput());
	});
}

static napi_value w_hasScreenKeyboard(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, kbInstance()->hasScreenKeyboard());
	});
}

Napi::Object openKeyboard(Napi::Env env)
{
	Keyboard *inst = kbInstance();
	if (inst == nullptr)
		inst = new sdl::Keyboard();

	return registerModule(env, inst, "keyboard", {
		{ "setKeyRepeat", w_setKeyRepeat },
		{ "hasKeyRepeat", w_hasKeyRepeat },
		{ "isDown", w_isDown },
		{ "isScancodeDown", w_isScancodeDown },
		{ "getKeyFromScancode", w_getKeyFromScancode },
		{ "getScancodeFromKey", w_getScancodeFromKey },
		{ "setTextInput", w_setTextInput },
		{ "hasTextInput", w_hasTextInput },
		{ "hasScreenKeyboard", w_hasScreenKeyboard },
	});
}

} // namespace lovejs
