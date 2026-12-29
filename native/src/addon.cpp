// Copyright (c) 2026 SneakyAnimeow — MIT License (see LICENSE-MIT)

#include <napi.h>

#include "js_runtime.h"
#include "js_marshal.h"
#include "modules/modules.h"

#include "common/config.h"
#include "common/version.h"
#include "common/deprecation.h"
#include "modules/graphics/Graphics.h"

#include <algorithm>
#include <mutex>
#include <sstream>

namespace lovejs
{

static std::recursive_mutex g_moduleInitMutex;

static napi_value w_getVersion(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return makeTuple(env, {
			Napi::Number::New(env, love::VERSION_MAJOR),
			Napi::Number::New(env, love::VERSION_MINOR),
			Napi::Number::New(env, love::VERSION_REV),
			Napi::String::New(env, love::VERSION_CODENAME),
		});
	});
}

static napi_value w_isVersionCompatible(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string rawVersion;
		std::string version;
		bool isString = args[0].IsString();

		if (isString)
		{
			rawVersion = args.checkString(0);
			version = rawVersion;
			if (version.find('-') == std::string::npos &&
				std::count(version.begin(), version.end(), '.') < 2)
				version.append(".0");
		}
		else
		{
			int major = args.checkInt(0);
			int minor = args.checkInt(1);
			int rev = args.optInt(2, 0);
			std::stringstream ss;
			ss << major << "." << minor << "." << rev;
			version = ss.str();
		}

		for (int i = 0; love::VERSION_COMPATIBILITY[i] != nullptr; i++)
		{
			std::string v(love::VERSION_COMPATIBILITY[i]);

			// Direct exact match first (e.g. "11.5" against "11.5").
			if (isString && rawVersion == v)
				return Napi::Boolean::New(env, true);

			// Numeric dot-normalization fallback for versions without a hyphen.
			if (isString && rawVersion.find('-') != std::string::npos)
				continue;
			if (v.find('-') != std::string::npos)
				continue;
			if (std::count(v.begin(), v.end(), '.') < 2)
				v.append(".0");
			if (version == v)
				return Napi::Boolean::New(env, true);
		}

		return Napi::Boolean::New(env, false);
	});
}

static napi_value w_setGammaCorrect(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::graphics::setGammaCorrect(args.toBool(0));
		return env.Undefined();
	});
}

static napi_value w_setDeprecationOutput(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::setDeprecationOutputEnabled(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_hasDeprecationOutput(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, love::isDeprecationOutputEnabled());
	});
}

static napi_value w_openModule(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		std::lock_guard<std::recursive_mutex> lock(g_moduleInitMutex);
		Args args(rawEnv, info);
		std::string name = args.checkString(0);

		if (name == "data") return openData(env);
		if (name == "filesystem") return openFilesystem(env);
		if (name == "math") return openMath(env);
		if (name == "image") return openImage(env);
		if (name == "font") return openFont(env);
		if (name == "timer") return openTimer(env);
		if (name == "system") return openSystem(env);
		if (name == "event") return openEvent(env);
		if (name == "window") return openWindow(env);
		if (name == "keyboard") return openKeyboard(env);
		if (name == "mouse") return openMouse(env);
		if (name == "joystick") return openJoystick(env);
		if (name == "touch") return openTouch(env);
		if (name == "sound") return openSound(env);
		if (name == "audio") return openAudio(env);
		if (name == "video") return openVideo(env);
		if (name == "physics") return openPhysics(env);
		if (name == "thread") return openThread(env);
		if (name == "enet") return openEnet(env);
		if (name == "_d3model") return openD3Model(env);
		if (name == "_d3physics") return openD3Physics(env);
		if (name == "graphics") return openGraphics(env);

		throw love::Exception("Unknown or not-yet-implemented love module: %s", name.c_str());
	});
}

static Napi::Object init(Napi::Env env, Napi::Object exports)
{
	auto *state = new EnvState(env);
	env.SetInstanceData<EnvState>(state);
	state->loveObject = Napi::Persistent(exports);

	registerBaseObjectType(env);
	{
		std::lock_guard<std::recursive_mutex> lock(g_moduleInitMutex);
		love::initDeprecation();
	}

	exports.Set("_version", Napi::String::New(env, love::VERSION));
	exports.Set("_version_major", Napi::Number::New(env, love::VERSION_MAJOR));
	exports.Set("_version_minor", Napi::Number::New(env, love::VERSION_MINOR));
	exports.Set("_version_revision", Napi::Number::New(env, love::VERSION_REV));
	exports.Set("_version_codename", Napi::String::New(env, love::VERSION_CODENAME));

	Napi::Array compat = Napi::Array::New(env);
	for (uint32_t i = 0; love::VERSION_COMPATIBILITY[i] != nullptr; i++)
		compat.Set(i, Napi::String::New(env, love::VERSION_COMPATIBILITY[i]));
	exports.Set("_version_compat", compat);

#if defined(LOVE_WINDOWS)
	exports.Set("_os", Napi::String::New(env, "Windows"));
#elif defined(LOVE_MACOSX)
	exports.Set("_os", Napi::String::New(env, "OS X"));
#elif defined(LOVE_IOS)
	exports.Set("_os", Napi::String::New(env, "iOS"));
#elif defined(LOVE_ANDROID)
	exports.Set("_os", Napi::String::New(env, "Android"));
#elif defined(LOVE_LINUX)
	exports.Set("_os", Napi::String::New(env, "Linux"));
#else
	exports.Set("_os", Napi::String::New(env, "Unknown"));
#endif

	auto bindFn = [&](const char *name, napi_callback cb) {
		napi_value fn = nullptr;
		napi_create_function(env, name, NAPI_AUTO_LENGTH, cb, nullptr, &fn);
		exports.Set(name, Napi::Value(env, fn));
	};

	bindFn("getVersion", w_getVersion);
	bindFn("isVersionCompatible", w_isVersionCompatible);
	bindFn("_setGammaCorrect", w_setGammaCorrect);
	bindFn("setDeprecationOutput", w_setDeprecationOutput);
	bindFn("hasDeprecationOutput", w_hasDeprecationOutput);
	bindFn("_openModule", w_openModule);

	// Always initialize love.data early so Data subclasses work cleanly.
	{
		std::lock_guard<std::recursive_mutex> lock(g_moduleInitMutex);
		openData(env);
	}

	return exports;
}

} // namespace lovejs

static Napi::Object initLoveNode(Napi::Env env, Napi::Object exports)
{
	return lovejs::init(env, exports);
}

NODE_API_MODULE(liblove_node, initLoveNode)
