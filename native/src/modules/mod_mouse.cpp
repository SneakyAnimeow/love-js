/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/mouse/Mouse.h"
#include "modules/mouse/sdl/Mouse.h"
#include "modules/mouse/Cursor.h"

namespace lovejs
{

using namespace love::mouse;

static Mouse *mouseInstance()
{
	return love::Module::getInstance<Mouse>(love::Module::M_MOUSE);
}

static napi_value w_Cursor_getType(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Cursor *c = args.checkSelf<Cursor>();
		const char *s = nullptr;
		if (!Cursor::getConstant(c->getType(), s))
			throw love::Exception("Unknown cursor type.");
		return Napi::String::New(env, s);
	});
}

static napi_value w_getSystemCursor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto ctype = checkEnum<Cursor::SystemCursor>(env, args[0], Cursor::getConstant, "system cursor type");
		Cursor *c = mouseInstance()->getSystemCursor(ctype);
		return pushObject(env, c);
	});
}

static napi_value w_setCursor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		if (args.isNoneOrNil(0))
			mouseInstance()->setCursor();
		else
			mouseInstance()->setCursor(args.checkObj<Cursor>(0));
		return env.Undefined();
	});
}

static napi_value w_getCursor(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return pushObject(env, mouseInstance()->getCursor());
	});
}

static napi_value w_isCursorSupported(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, mouseInstance()->isCursorSupported());
	});
}

static napi_value w_getX(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, mouseInstance()->getX());
	});
}

static napi_value w_getY(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, mouseInstance()->getY());
	});
}

static napi_value w_getPosition(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		double x = 0, y = 0;
		mouseInstance()->getPosition(x, y);
		return makeTuple(env, { Napi::Number::New(env, x), Napi::Number::New(env, y) });
	});
}

static napi_value w_setX(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		mouseInstance()->setX(args.checkNumber(0));
		return env.Undefined();
	});
}

static napi_value w_setY(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		mouseInstance()->setY(args.checkNumber(0));
		return env.Undefined();
	});
}

static napi_value w_setPosition(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		mouseInstance()->setPosition(args.checkNumber(0), args.checkNumber(1));
		return env.Undefined();
	});
}

static napi_value w_setVisible(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		mouseInstance()->setVisible(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_isVisible(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, mouseInstance()->isVisible());
	});
}

static napi_value w_isDown(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<int> buttons;
		buttons.reserve(args.length());
		for (size_t i = 0; i < args.length(); i++)
			buttons.push_back(args.checkInt(i));
		return Napi::Boolean::New(env, mouseInstance()->isDown(buttons));
	});
}

static napi_value w_setGrabbed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		mouseInstance()->setGrabbed(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_isGrabbed(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, mouseInstance()->isGrabbed());
	});
}

static napi_value w_setRelativeMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, mouseInstance()->setRelativeMode(args.checkBool(0)));
	});
}

static napi_value w_getRelativeMode(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, mouseInstance()->getRelativeMode());
	});
}

Napi::Object openMouse(Napi::Env env)
{
	Mouse *inst = mouseInstance();
	if (inst == nullptr)
		inst = new sdl::Mouse();

	registerType(env, &Cursor::type, &love::Object::type, {
		{ "getType", w_Cursor_getType },
	});

	return registerModule(env, inst, "mouse", {
		{ "getSystemCursor", w_getSystemCursor },
		{ "setCursor", w_setCursor },
		{ "getCursor", w_getCursor },
		{ "isCursorSupported", w_isCursorSupported },
		{ "getX", w_getX },
		{ "getY", w_getY },
		{ "getPosition", w_getPosition },
		{ "setX", w_setX },
		{ "setY", w_setY },
		{ "setPosition", w_setPosition },
		{ "setVisible", w_setVisible },
		{ "isVisible", w_isVisible },
		{ "isDown", w_isDown },
		{ "setGrabbed", w_setGrabbed },
		{ "isGrabbed", w_isGrabbed },
		{ "setRelativeMode", w_setRelativeMode },
		{ "getRelativeMode", w_getRelativeMode },
	});
}

} // namespace lovejs
