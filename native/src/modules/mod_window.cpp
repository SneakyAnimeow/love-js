/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/window/Window.h"
#include "modules/window/sdl/Window.h"
#include "modules/image/ImageData.h"

namespace lovejs
{

using namespace love::window;

static Window *windowInstance()
{
	return love::Module::getInstance<Window>(love::Module::M_WINDOW);
}

static void readWindowSettings(Napi::Env env, Napi::Value val, WindowSettings &s)
{
	if (!val.IsObject() || val.IsNull())
		return;

	Napi::Object obj = val.As<Napi::Object>();

	auto hasKey = [&](const char *k) -> bool {
		if (!obj.Has(k))
			return false;
		Napi::Value v = obj.Get(k);
		return !v.IsUndefined() && !v.IsNull();
	};

	if (hasKey("fullscreen"))
		s.fullscreen = obj.Get("fullscreen").ToBoolean().Value();
	if (hasKey("fullscreentype"))
		s.fstype = checkEnum<Window::FullscreenType>(env, obj.Get("fullscreentype"), Window::getConstant, "fullscreen type");
	if (hasKey("vsync"))
	{
		Napi::Value v = obj.Get("vsync");
		if (v.IsBoolean())
			s.vsync = v.As<Napi::Boolean>().Value() ? 1 : 0;
		else if (v.IsNumber())
			s.vsync = v.As<Napi::Number>().Int32Value();
	}
	if (hasKey("msaa"))
		s.msaa = obj.Get("msaa").As<Napi::Number>().Int32Value();
	if (hasKey("stencil"))
	{
		Napi::Value v = obj.Get("stencil");
		s.stencil = v.IsBoolean() ? v.As<Napi::Boolean>().Value() : (v.As<Napi::Number>().Int32Value() != 0);
	}
	if (hasKey("depth"))
	{
		Napi::Value v = obj.Get("depth");
		s.depth = v.IsBoolean() ? (v.As<Napi::Boolean>().Value() ? 24 : 0) : v.As<Napi::Number>().Int32Value();
	}
	if (hasKey("resizable"))
		s.resizable = obj.Get("resizable").ToBoolean().Value();
	if (hasKey("minwidth"))
		s.minwidth = obj.Get("minwidth").As<Napi::Number>().Int32Value();
	if (hasKey("minheight"))
		s.minheight = obj.Get("minheight").As<Napi::Number>().Int32Value();
	if (hasKey("borderless"))
		s.borderless = obj.Get("borderless").ToBoolean().Value();
	if (hasKey("centered"))
		s.centered = obj.Get("centered").ToBoolean().Value();
	if (hasKey("display"))
		s.display = obj.Get("display").As<Napi::Number>().Int32Value() - 1;
	if (hasKey("highdpi"))
		s.highdpi = obj.Get("highdpi").ToBoolean().Value();
	if (hasKey("usedpiscale"))
		s.usedpiscale = obj.Get("usedpiscale").ToBoolean().Value();
	if (hasKey("x"))
	{
		s.x = obj.Get("x").As<Napi::Number>().Int32Value();
		s.useposition = true;
	}
	if (hasKey("y"))
	{
		s.y = obj.Get("y").As<Napi::Number>().Int32Value();
		s.useposition = true;
	}
}

static Napi::Object writeWindowSettings(Napi::Env env, const WindowSettings &s)
{
	Napi::Object obj = Napi::Object::New(env);
	const char *fstype = "desktop";
	Window::getConstant(s.fstype, fstype);

	obj.Set("fullscreen", Napi::Boolean::New(env, s.fullscreen));
	obj.Set("fullscreentype", Napi::String::New(env, fstype));
	obj.Set("vsync", Napi::Number::New(env, s.vsync));
	obj.Set("msaa", Napi::Number::New(env, s.msaa));
	obj.Set("stencil", Napi::Boolean::New(env, s.stencil));
	obj.Set("depth", Napi::Number::New(env, s.depth));
	obj.Set("resizable", Napi::Boolean::New(env, s.resizable));
	obj.Set("minwidth", Napi::Number::New(env, s.minwidth));
	obj.Set("minheight", Napi::Number::New(env, s.minheight));
	obj.Set("borderless", Napi::Boolean::New(env, s.borderless));
	obj.Set("centered", Napi::Boolean::New(env, s.centered));
	obj.Set("display", Napi::Number::New(env, s.display + 1));
	obj.Set("highdpi", Napi::Boolean::New(env, s.highdpi));
	obj.Set("usedpiscale", Napi::Boolean::New(env, s.usedpiscale));
	obj.Set("refreshrate", Napi::Number::New(env, s.refreshrate));
	obj.Set("x", Napi::Number::New(env, s.x));
	obj.Set("y", Napi::Number::New(env, s.y));
	return obj;
}

static napi_value w_setMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int w = args.checkInt(0);
		int h = args.checkInt(1);
		if (args.isNoneOrNil(2))
			return Napi::Boolean::New(env, windowInstance()->setWindow(w, h, nullptr));
		WindowSettings settings;
		readWindowSettings(env, args[2], settings);
		return Napi::Boolean::New(env, windowInstance()->setWindow(w, h, &settings));
	});
}

static napi_value w_updateMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int w = args.checkInt(0);
		int h = args.checkInt(1);
		int curW = 0, curH = 0;
		WindowSettings settings;
		windowInstance()->getWindow(curW, curH, settings);
		readWindowSettings(env, args[2], settings);
		return Napi::Boolean::New(env, windowInstance()->setWindow(w, h, &settings));
	});
}

static napi_value w_getMode(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		int w = 0, h = 0;
		WindowSettings settings;
		windowInstance()->getWindow(w, h, settings);
		return makeTuple(env, {
			Napi::Number::New(env, w),
			Napi::Number::New(env, h),
			writeWindowSettings(env, settings),
		});
	});
}

static napi_value w_close(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		windowInstance()->close();
		return env.Undefined();
	});
}

static napi_value w_isOpen(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, windowInstance()->isOpen());
	});
}

static napi_value w_setTitle(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		windowInstance()->setWindowTitle(args.checkString(0));
		return env.Undefined();
	});
}

static napi_value w_getTitle(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::String::New(env, windowInstance()->getWindowTitle());
	});
}

static napi_value w_setFullscreen(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		bool fs = args.checkBool(0);
		if (args.isNoneOrNil(1))
			return Napi::Boolean::New(env, windowInstance()->setFullscreen(fs));
		auto fstype = checkEnum<Window::FullscreenType>(env, args[1], Window::getConstant, "fullscreen type");
		return Napi::Boolean::New(env, windowInstance()->setFullscreen(fs, fstype));
	});
}

static napi_value w_getFullscreen(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		int w = 0, h = 0;
		WindowSettings settings;
		windowInstance()->getWindow(w, h, settings);
		const char *fstype = "desktop";
		Window::getConstant(settings.fstype, fstype);
		return makeTuple(env, { Napi::Boolean::New(env, settings.fullscreen), Napi::String::New(env, fstype) });
	});
}

static napi_value w_setVSync(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int v = args[0].IsBoolean() ? (args.checkBool(0) ? 1 : 0) : args.checkInt(0);
		windowInstance()->setVSync(v);
		return env.Undefined();
	});
}

static napi_value w_getVSync(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, windowInstance()->getVSync());
	});
}

static napi_value w_getDisplayCount(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, windowInstance()->getDisplayCount());
	});
}

static napi_value w_getDisplayName(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int idx = args.optInt(0, 1) - 1;
		return Napi::String::New(env, windowInstance()->getDisplayName(idx));
	});
}

static napi_value w_getDesktopDimensions(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int idx = args.optInt(0, 1) - 1;
		int w = 0, h = 0;
		windowInstance()->getDesktopDimensions(idx, w, h);
		return makeTuple(env, { Napi::Number::New(env, w), Napi::Number::New(env, h) });
	});
}

static napi_value w_getFullscreenModes(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int idx = args.optInt(0, 1) - 1;
		auto modes = windowInstance()->getFullscreenSizes(idx);
		Napi::Array arr = Napi::Array::New(env, modes.size());
		for (uint32_t i = 0; i < modes.size(); i++)
		{
			Napi::Object o = Napi::Object::New(env);
			o.Set("width", Napi::Number::New(env, modes[i].width));
			o.Set("height", Napi::Number::New(env, modes[i].height));
			arr.Set(i, o);
		}
		return arr;
	});
}

static napi_value w_setPosition(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int x = args.checkInt(0);
		int y = args.checkInt(1);
		int display = args.optInt(2, 1) - 1;
		windowInstance()->setPosition(x, y, display);
		return env.Undefined();
	});
}

static napi_value w_getPosition(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		int x = 0, y = 0, display = 0;
		windowInstance()->getPosition(x, y, display);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
			Napi::Number::New(env, display + 1),
		});
	});
}

static napi_value w_getSafeArea(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		love::Rect r = windowInstance()->getSafeArea();
		return makeTuple(env, {
			Napi::Number::New(env, r.x),
			Napi::Number::New(env, r.y),
			Napi::Number::New(env, r.w),
			Napi::Number::New(env, r.h),
		});
	});
}

static napi_value w_getDPIScale(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, windowInstance()->getDPIScale());
	});
}

static napi_value w_toPixels(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		double wx = args.checkNumber(0);
		if (args.isNoneOrNil(1))
			return Napi::Number::New(env, windowInstance()->toPixels(wx));
		double wy = args.checkNumber(1);
		double px = 0, py = 0;
		windowInstance()->toPixels(wx, wy, px, py);
		return makeTuple(env, { Napi::Number::New(env, px), Napi::Number::New(env, py) });
	});
}

static napi_value w_fromPixels(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		double px = args.checkNumber(0);
		if (args.isNoneOrNil(1))
			return Napi::Number::New(env, windowInstance()->fromPixels(px));
		double py = args.checkNumber(1);
		double wx = 0, wy = 0;
		windowInstance()->fromPixels(px, py, wx, wy);
		return makeTuple(env, { Napi::Number::New(env, wx), Napi::Number::New(env, wy) });
	});
}

static napi_value w_hasFocus(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, windowInstance()->hasFocus());
	});
}

static napi_value w_hasMouseFocus(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, windowInstance()->hasMouseFocus());
	});
}

static napi_value w_isVisible(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, windowInstance()->isVisible());
	});
}

static napi_value w_minimize(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		windowInstance()->minimize();
		return env.Undefined();
	});
}

static napi_value w_maximize(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		windowInstance()->maximize();
		return env.Undefined();
	});
}

static napi_value w_restore(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		windowInstance()->restore();
		return env.Undefined();
	});
}

static napi_value w_isMaximized(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, windowInstance()->isMaximized());
	});
}

static napi_value w_isMinimized(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, windowInstance()->isMinimized());
	});
}

static napi_value w_setDisplaySleepEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		windowInstance()->setDisplaySleepEnabled(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_isDisplaySleepEnabled(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, windowInstance()->isDisplaySleepEnabled());
	});
}

static napi_value w_requestAttention(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		windowInstance()->requestAttention(args.optBool(0, false));
		return env.Undefined();
	});
}

static napi_value w_showMessageBox(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string title = args.checkString(0);
		std::string message = args.checkString(1);

		if (args[2].IsArray())
		{
			Window::MessageBoxData data = {};
			data.title = title;
			data.message = message;
			data.type = Window::MESSAGEBOX_INFO;
			data.enterButtonIndex = -1;
			data.escapeButtonIndex = -1;
			data.attachToWindow = true;

			Napi::Array buttons = args[2].As<Napi::Array>();
			for (uint32_t i = 0; i < buttons.Length(); i++)
				data.buttons.push_back(buttons.Get(i).As<Napi::String>().Utf8Value());

			if (!args.isNoneOrNil(3))
				data.type = checkEnum<Window::MessageBoxType>(env, args[3], Window::getConstant, "message box type");
			if (!args.isNoneOrNil(4))
				data.attachToWindow = args.checkBool(4);

			int pressed = windowInstance()->showMessageBox(data);
			return Napi::Number::New(env, pressed + 1);
		}

		Window::MessageBoxType type = Window::MESSAGEBOX_INFO;
		if (!args.isNoneOrNil(2))
			type = checkEnum<Window::MessageBoxType>(env, args[2], Window::getConstant, "message box type");
		bool attach = args.optBool(3, true);
		return Napi::Boolean::New(env, windowInstance()->showMessageBox(title, message, type, attach));
	});
}

static napi_value w_setIcon(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::image::ImageData *img = args.checkObj<love::image::ImageData>(0);
		bool success = windowInstance()->setIcon(img);
		return Napi::Boolean::New(env, success);
	});
}

static napi_value w_getIcon(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return pushObject(env, windowInstance()->getIcon());
	});
}

Napi::Object openWindow(Napi::Env env)
{
	Window *inst = windowInstance();
	if (inst == nullptr)
		inst = new sdl::Window();

	return registerModule(env, inst, "window", {
		{ "setMode", w_setMode },
		{ "updateMode", w_updateMode },
		{ "getMode", w_getMode },
		{ "close", w_close },
		{ "isOpen", w_isOpen },
		{ "setTitle", w_setTitle },
		{ "getTitle", w_getTitle },
		{ "setIcon", w_setIcon },
		{ "getIcon", w_getIcon },
		{ "setFullscreen", w_setFullscreen },
		{ "getFullscreen", w_getFullscreen },
		{ "setVSync", w_setVSync },
		{ "getVSync", w_getVSync },
		{ "getDisplayCount", w_getDisplayCount },
		{ "getDisplayName", w_getDisplayName },
		{ "getDesktopDimensions", w_getDesktopDimensions },
		{ "getFullscreenModes", w_getFullscreenModes },
		{ "setPosition", w_setPosition },
		{ "getPosition", w_getPosition },
		{ "getSafeArea", w_getSafeArea },
		{ "getDPIScale", w_getDPIScale },
		{ "toPixels", w_toPixels },
		{ "fromPixels", w_fromPixels },
		{ "hasFocus", w_hasFocus },
		{ "hasMouseFocus", w_hasMouseFocus },
		{ "isVisible", w_isVisible },
		{ "minimize", w_minimize },
		{ "maximize", w_maximize },
		{ "restore", w_restore },
		{ "isMaximized", w_isMaximized },
		{ "isMinimized", w_isMinimized },
		{ "setDisplaySleepEnabled", w_setDisplaySleepEnabled },
		{ "isDisplaySleepEnabled", w_isDisplaySleepEnabled },
		{ "requestAttention", w_requestAttention },
		{ "showMessageBox", w_showMessageBox },
	});
}

} // namespace lovejs
