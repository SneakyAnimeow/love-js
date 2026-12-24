/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/joystick/Joystick.h"
#include "modules/joystick/JoystickModule.h"
#include "modules/joystick/sdl/JoystickModule.h"

#include "modules/filesystem/Filesystem.h"
#include "modules/filesystem/FileData.h"

#include <SDL.h>

namespace lovejs
{

using namespace love::joystick;

static JoystickModule *joystickInstance()
{
	return love::Module::getInstance<JoystickModule>(love::Module::M_JOYSTICK);
}

static Joystick::GamepadInput parseGamepadInput(Napi::Env env, const std::string &name)
{
	Joystick::GamepadInput gpinput = {};
	if (Joystick::getConstant(name.c_str(), gpinput.axis))
		gpinput.type = Joystick::INPUT_TYPE_AXIS;
	else if (Joystick::getConstant(name.c_str(), gpinput.button))
		gpinput.type = Joystick::INPUT_TYPE_BUTTON;
	else
		throw Napi::Error::New(env, "Invalid gamepad axis/button: " + name);
	return gpinput;
}

// --- Joystick methods ---

static napi_value w_Joystick_isConnected(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<Joystick>()->isConnected());
	});
}

static napi_value w_Joystick_getName(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::String::New(env, args.checkSelf<Joystick>()->getName());
	});
}

static napi_value w_Joystick_getID(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joystick *j = args.checkSelf<Joystick>();

		int id = j->getID();
		int instanceid = j->getInstanceID();

		Napi::Value instanceVal = instanceid >= 0
			? Napi::Value(Napi::Number::New(env, instanceid + 1))
			: Napi::Value(env.Null());

		return makeTuple(env, {
			Napi::Number::New(env, id + 1),
			instanceVal,
		});
	});
}

static napi_value w_Joystick_getGUID(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::String::New(env, args.checkSelf<Joystick>()->getGUID());
	});
}

static napi_value w_Joystick_getDeviceInfo(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int vendorID = 0, productID = 0, productVersion = 0;
		args.checkSelf<Joystick>()->getDeviceInfo(vendorID, productID, productVersion);
		return makeTuple(env, {
			Napi::Number::New(env, vendorID),
			Napi::Number::New(env, productID),
			Napi::Number::New(env, productVersion),
		});
	});
}

static napi_value w_Joystick_getAxisCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Joystick>()->getAxisCount());
	});
}

static napi_value w_Joystick_getButtonCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Joystick>()->getButtonCount());
	});
}

static napi_value w_Joystick_getHatCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Joystick>()->getHatCount());
	});
}

static napi_value w_Joystick_getAxis(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joystick *j = args.checkSelf<Joystick>();
		int axisindex = args.checkInt(1) - 1;
		return Napi::Number::New(env, j->getAxis(axisindex));
	});
}

static napi_value w_Joystick_getAxes(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<float> axes = args.checkSelf<Joystick>()->getAxes();
		Napi::Array arr = Napi::Array::New(env, axes.size());
		for (uint32_t i = 0; i < axes.size(); i++)
			arr.Set(i, Napi::Number::New(env, axes[i]));
		return arr;
	});
}

static napi_value w_Joystick_getHat(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joystick *j = args.checkSelf<Joystick>();
		int hatindex = args.checkInt(1) - 1;
		Joystick::Hat h = j->getHat(hatindex);

		const char *direction = "";
		Joystick::getConstant(h, direction);
		return Napi::String::New(env, direction ? direction : "");
	});
}

static napi_value w_Joystick_isDown(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joystick *j = args.checkSelf<Joystick>();

		std::vector<int> buttons;
		if (args[1].IsArray())
		{
			Napi::Array arr = args[1].As<Napi::Array>();
			uint32_t len = arr.Length();
			buttons.reserve(len);
			for (uint32_t i = 0; i < len; i++)
			{
				Napi::Value v = arr.Get(i);
				if (!v.IsNumber())
					throw Napi::TypeError::New(env, "Bad argument #2: array of numbers expected");
				buttons.push_back(static_cast<int>(v.As<Napi::Number>().DoubleValue()) - 1);
			}
		}
		else
		{
			if (args.length() < 2)
				throw Napi::TypeError::New(env, "Bad argument #2: number or array expected");
			buttons.reserve(args.length() - 1);
			for (size_t i = 1; i < args.length(); i++)
				buttons.push_back(args.checkInt(i) - 1);
		}

		return Napi::Boolean::New(env, j->isDown(buttons));
	});
}

static napi_value w_Joystick_setPlayerIndex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joystick *j = args.checkSelf<Joystick>();
		int index = args.checkInt(1) - 1;

		SDL_Joystick *handle = static_cast<SDL_Joystick *>(j->getHandle());
#if SDL_VERSION_ATLEAST(2, 0, 12)
		if (handle != nullptr)
			SDL_JoystickSetPlayerIndex(handle, index);
#else
		(void) handle;
#endif
		return env.Undefined();
	});
}

static napi_value w_Joystick_getPlayerIndex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joystick *j = args.checkSelf<Joystick>();

		int index = -1;
		SDL_Joystick *handle = static_cast<SDL_Joystick *>(j->getHandle());
#if SDL_VERSION_ATLEAST(2, 0, 12)
		if (handle != nullptr)
			index = SDL_JoystickGetPlayerIndex(handle);
#endif
		return Napi::Number::New(env, index >= 0 ? index + 1 : index);
	});
}

static napi_value w_Joystick_isVibrationSupported(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<Joystick>()->isVibrationSupported());
	});
}

static napi_value w_Joystick_setVibration(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joystick *j = args.checkSelf<Joystick>();
		bool success = false;

		if (args.isNoneOrNil(1))
		{
			success = j->setVibration();
		}
		else
		{
			float left = static_cast<float>(args.checkNumber(1));
			float right = static_cast<float>(args.optNumber(2, left));
			float duration = static_cast<float>(args.optNumber(3, -1.0));
			success = j->setVibration(left, right, duration);
		}

		return Napi::Boolean::New(env, success);
	});
}

static napi_value w_Joystick_getVibration(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float left = 0.0f, right = 0.0f;
		args.checkSelf<Joystick>()->getVibration(left, right);
		return makeTuple(env, {
			Napi::Number::New(env, left),
			Napi::Number::New(env, right),
		});
	});
}

static napi_value w_Joystick_isGamepad(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<Joystick>()->isGamepad());
	});
}

static napi_value w_Joystick_getGamepadAxis(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joystick *j = args.checkSelf<Joystick>();
		auto axis = checkEnum<Joystick::GamepadAxis>(env, args[1], Joystick::getConstant, "gamepad axis");
		return Napi::Number::New(env, j->getGamepadAxis(axis));
	});
}

static napi_value w_Joystick_isGamepadDown(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joystick *j = args.checkSelf<Joystick>();

		std::vector<Joystick::GamepadButton> buttons;
		if (args[1].IsArray())
		{
			Napi::Array arr = args[1].As<Napi::Array>();
			uint32_t len = arr.Length();
			buttons.reserve(len);
			for (uint32_t i = 0; i < len; i++)
				buttons.push_back(checkEnum<Joystick::GamepadButton>(
					env, arr.Get(i), Joystick::getConstant, "gamepad button"));
		}
		else
		{
			if (args.length() < 2)
				throw Napi::TypeError::New(env, "Bad argument #2: string or array expected");
			buttons.reserve(args.length() - 1);
			for (size_t i = 1; i < args.length(); i++)
				buttons.push_back(checkEnum<Joystick::GamepadButton>(
					env, args[i], Joystick::getConstant, "gamepad button"));
		}

		return Napi::Boolean::New(env, j->isGamepadDown(buttons));
	});
}

static napi_value w_Joystick_getGamepadMapping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joystick *j = args.checkSelf<Joystick>();

		std::string gpbindstr = args.checkString(1);
		Joystick::GamepadInput gpinput = parseGamepadInput(env, gpbindstr);

		Joystick::JoystickInput jinput = {};
		jinput = j->getGamepadMapping(gpinput);

		if (jinput.type == Joystick::INPUT_TYPE_MAX_ENUM)
			return env.Null();

		const char *inputtypestr = nullptr;
		if (!Joystick::getConstant(jinput.type, inputtypestr))
			throw love::Exception("Unknown joystick input type.");

		Napi::String typeVal = Napi::String::New(env, inputtypestr);

		switch (jinput.type)
		{
		case Joystick::INPUT_TYPE_AXIS:
			return makeTuple(env, {
				typeVal,
				Napi::Number::New(env, jinput.axis + 1),
			});
		case Joystick::INPUT_TYPE_BUTTON:
			return makeTuple(env, {
				typeVal,
				Napi::Number::New(env, jinput.button + 1),
			});
		case Joystick::INPUT_TYPE_HAT:
		{
			const char *hatstr = nullptr;
			if (!Joystick::getConstant(jinput.hat.value, hatstr))
				throw love::Exception("Unknown joystick hat.");
			return makeTuple(env, {
				typeVal,
				Napi::Number::New(env, jinput.hat.index + 1),
				Napi::String::New(env, hatstr),
			});
		}
		default:
			throw love::Exception("Unknown joystick input type.");
		}
	});
}

static napi_value w_Joystick_getGamepadMappingString(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string mapping = args.checkSelf<Joystick>()->getGamepadMappingString();
		if (mapping.empty())
			return env.Null();
		return Napi::String::New(env, mapping);
	});
}

static napi_value w_Joystick_getConnectedIndex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joystick *j = args.checkSelf<Joystick>();
		JoystickModule *mod = joystickInstance();
		if (mod == nullptr)
			return env.Null();
		int index = mod->getIndex(j);
		if (index < 0)
			return env.Null();
		return Napi::Number::New(env, index + 1);
	});
}

// --- JoystickModule functions ---

static napi_value w_getJoysticks(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		JoystickModule *mod = joystickInstance();
		int count = mod->getJoystickCount();
		Napi::Array arr = Napi::Array::New(env, count > 0 ? count : 0);
		for (int i = 0; i < count; i++)
		{
			Joystick *stick = mod->getJoystick(i);
			if (stick != nullptr)
				arr.Set(static_cast<uint32_t>(i), pushObject(env, stick));
		}
		return arr;
	});
}

static napi_value w_getJoystickCount(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, joystickInstance()->getJoystickCount());
	});
}

static napi_value w_setGamepadMapping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);

		std::string guid = args.checkString(0);
		std::string gpbindstr = args.checkString(1);
		Joystick::GamepadInput gpinput = parseGamepadInput(env, gpbindstr);

		auto jinputtype = checkEnum<Joystick::InputType>(
			env, args[2], Joystick::getConstant, "joystick input type");

		Joystick::JoystickInput jinput = {};
		jinput.type = jinputtype;

		switch (jinput.type)
		{
		case Joystick::INPUT_TYPE_AXIS:
			jinput.axis = args.checkInt(3) - 1;
			break;
		case Joystick::INPUT_TYPE_BUTTON:
			jinput.button = args.checkInt(3) - 1;
			break;
		case Joystick::INPUT_TYPE_HAT:
			jinput.hat.index = args.checkInt(3) - 1;
			jinput.hat.value = checkEnum<Joystick::Hat>(
				env, args[4], Joystick::getConstant, "joystick hat");
			break;
		default:
			throw Napi::Error::New(env, "Invalid joystick input type.");
		}

		bool success = joystickInstance()->setGamepadMapping(guid, gpinput, jinput);
		return Napi::Boolean::New(env, success);
	});
}

static napi_value w_loadGamepadMappings(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string mappings;

		if (isObject<love::Data>(env, args[0]))
		{
			love::Data *d = args.checkObj<love::Data>(0);
			mappings.assign(static_cast<const char *>(d->getData()), d->getSize());
		}
		else
		{
			std::string input = args.checkString(0);
			bool isfile = false;

			auto fs = love::Module::getInstance<love::filesystem::Filesystem>(love::Module::M_FILESYSTEM);
			if (fs != nullptr)
			{
				love::filesystem::Filesystem::Info fileinfo = {};
				if (fs->getInfo(input.c_str(), fileinfo) && fileinfo.type == love::filesystem::Filesystem::FILETYPE_FILE)
				{
					love::filesystem::FileData *fd = fs->read(input.c_str());
					mappings.assign(static_cast<const char *>(fd->getData()), fd->getSize());
					fd->release();
					isfile = true;
				}
			}

			if (!isfile)
				mappings = input;
		}

		joystickInstance()->loadGamepadMappings(mappings);
		return env.Undefined();
	});
}

static napi_value w_saveGamepadMappings(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string mappings = joystickInstance()->saveGamepadMappings();

		if (!args.isNoneOrNil(0))
		{
			std::string filename = args.checkString(0);
			auto fs = love::Module::getInstance<love::filesystem::Filesystem>(love::Module::M_FILESYSTEM);
			if (fs == nullptr)
				throw love::Exception("Could not write gamepad mappings: love.filesystem is not loaded.");
			fs->write(filename.c_str(), mappings.data(), static_cast<love::int64>(mappings.size()));
		}

		return Napi::String::New(env, mappings);
	});
}

static napi_value w_getGamepadMappingString(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string guid = args.checkString(0);
		std::string mapping = joystickInstance()->getGamepadMappingString(guid);
		if (mapping.empty())
			return env.Null();
		return Napi::String::New(env, mapping);
	});
}

Napi::Object openJoystick(Napi::Env env)
{
	JoystickModule *inst = joystickInstance();
	if (inst == nullptr)
		inst = new sdl::JoystickModule();

	registerType(env, &Joystick::type, &love::Object::type, {
		{ "isConnected", w_Joystick_isConnected },
		{ "getName", w_Joystick_getName },
		{ "getID", w_Joystick_getID },
		{ "getGUID", w_Joystick_getGUID },
		{ "getDeviceInfo", w_Joystick_getDeviceInfo },
		{ "getAxisCount", w_Joystick_getAxisCount },
		{ "getButtonCount", w_Joystick_getButtonCount },
		{ "getHatCount", w_Joystick_getHatCount },
		{ "getAxis", w_Joystick_getAxis },
		{ "getAxes", w_Joystick_getAxes },
		{ "getHat", w_Joystick_getHat },
		{ "isDown", w_Joystick_isDown },
		{ "setPlayerIndex", w_Joystick_setPlayerIndex },
		{ "getPlayerIndex", w_Joystick_getPlayerIndex },
		{ "isVibrationSupported", w_Joystick_isVibrationSupported },
		{ "setVibration", w_Joystick_setVibration },
		{ "getVibration", w_Joystick_getVibration },
		{ "isGamepad", w_Joystick_isGamepad },
		{ "getGamepadAxis", w_Joystick_getGamepadAxis },
		{ "isGamepadDown", w_Joystick_isGamepadDown },
		{ "getGamepadMapping", w_Joystick_getGamepadMapping },
		{ "getGamepadMappingString", w_Joystick_getGamepadMappingString },
		{ "getConnectedIndex", w_Joystick_getConnectedIndex },
	});

	return registerModule(env, inst, "joystick", {
		{ "getJoysticks", w_getJoysticks },
		{ "getJoystickCount", w_getJoystickCount },
		{ "setGamepadMapping", w_setGamepadMapping },
		{ "loadGamepadMappings", w_loadGamepadMappings },
		{ "saveGamepadMappings", w_saveGamepadMappings },
		{ "getGamepadMappingString", w_getGamepadMappingString },
	});
}

} // namespace lovejs
