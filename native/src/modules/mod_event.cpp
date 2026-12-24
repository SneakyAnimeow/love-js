/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"
#include "js_variant.h"

#include "modules/event/Event.h"
#include "modules/event/sdl/Event.h"

namespace lovejs
{

using namespace love::event;

static Event *eventInstance()
{
	return love::Module::getInstance<Event>(love::Module::M_EVENT);
}

static Napi::Value messageToJSArray(Napi::Env env, Message *msg)
{
	Napi::Array arr = Napi::Array::New(env, msg->args.size() + 1);
	arr.Set(uint32_t(0), Napi::String::New(env, msg->name));
	for (size_t i = 0; i < msg->args.size(); i++)
		arr.Set(static_cast<uint32_t>(i + 1), variantToJS(env, msg->args[i]));
	return arr;
}

static napi_value w_pump(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		eventInstance()->pump();
		return env.Undefined();
	});
}

static napi_value w_poll_i(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Message *msg = nullptr;
		if (!eventInstance()->poll(msg) || msg == nullptr)
			return env.Null();
		Napi::Value arr = messageToJSArray(env, msg);
		msg->release();
		return arr;
	});
}

static napi_value w_wait(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Message *msg = eventInstance()->wait();
		if (msg == nullptr)
			return env.Null();
		Napi::Value arr = messageToJSArray(env, msg);
		msg->release();
		return arr;
	});
}

static napi_value w_push(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string name = args.checkString(0);
		std::vector<love::Variant> vargs;
		for (size_t i = 1; i < args.length(); i++)
		{
			if (args.isNoneOrNil(i))
				break;
			love::Variant v = variantFromJS(env, args[i]);
			if (v.getType() == love::Variant::UNKNOWN)
				throw Napi::TypeError::New(env, "Argument #" + std::to_string(i + 1) + " cannot be stored in event Message.");
			vargs.push_back(std::move(v));
		}
		Message *msg = new Message(name, vargs);
		eventInstance()->push(msg);
		msg->release();
		return env.Undefined();
	});
}

static napi_value w_clear(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		eventInstance()->clear();
		return env.Undefined();
	});
}

static napi_value w_quit(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<love::Variant> vargs;
		if (!args.isNoneOrNil(0))
			vargs.push_back(variantFromJS(env, args[0]));
		Message *msg = new Message("quit", vargs);
		eventInstance()->push(msg);
		msg->release();
		return env.Undefined();
	});
}

Napi::Object openEvent(Napi::Env env)
{
	Event *inst = eventInstance();
	if (inst == nullptr)
		inst = new sdl::Event();

	return registerModule(env, inst, "event", {
		{ "pump", w_pump },
		{ "poll_i", w_poll_i },
		{ "wait", w_wait },
		{ "push", w_push },
		{ "clear", w_clear },
		{ "quit", w_quit },
	});
}

} // namespace lovejs
