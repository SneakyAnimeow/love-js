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

#include "modules/thread/ThreadModule.h"
#include "modules/thread/Channel.h"

#include <mutex>
#include <vector>

namespace lovejs
{

using namespace love::thread;
using love::uint64;

static ThreadModule *threadInstance()
{
	return love::Module::getInstance<ThreadModule>(love::Module::M_THREAD);
}

// Ensure the process-global ThreadModule exists. Node worker_threads share
// process globals, so the module (and its named Channel registry) must be
// created/registered exactly once across all threads.
static ThreadModule *ensureThreadInstance()
{
	static std::mutex initMutex;
	std::lock_guard<std::mutex> lock(initMutex);

	ThreadModule *inst = threadInstance();
	if (inst == nullptr)
	{
		inst = new ThreadModule();
		love::Module::registerInstance(inst);
	}
	return inst;
}

static love::Variant checkChannelValue(Napi::Env env, const Args &args, size_t idx)
{
	love::Variant var = variantFromJS(env, args[idx]);
	if (var.getType() == love::Variant::UNKNOWN)
		throw Napi::TypeError::New(env,
			"Bad argument #" + std::to_string(idx + 1) +
			": boolean, number, string, love type, or table expected");
	return var;
}

// --- Channel methods ---

static napi_value w_Channel_push(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Channel *c = args.checkSelf<Channel>();
		love::Variant var = checkChannelValue(env, args, 0);
		uint64 id = c->push(var);
		return Napi::Number::New(env, static_cast<double>(id));
	});
}

static napi_value w_Channel_supply(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Channel *c = args.checkSelf<Channel>();
		love::Variant var = checkChannelValue(env, args, 0);
		bool result;
		if (args.isNoneOrNil(1))
			result = c->supply(var);
		else
			result = c->supply(var, args.checkNumber(1));
		return Napi::Boolean::New(env, result);
	});
}

static napi_value w_Channel_pop(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Channel *c = args.checkSelf<Channel>();
		love::Variant var;
		if (c->pop(&var))
			return variantToJS(env, var);
		return env.Null();
	});
}

static napi_value w_Channel_demand(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Channel *c = args.checkSelf<Channel>();
		love::Variant var;
		bool result;
		if (args.isNoneOrNil(0))
			result = c->demand(&var);
		else
			result = c->demand(&var, args.checkNumber(0));
		if (result)
			return variantToJS(env, var);
		return env.Null();
	});
}

static napi_value w_Channel_peek(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Channel *c = args.checkSelf<Channel>();
		love::Variant var;
		if (c->peek(&var))
			return variantToJS(env, var);
		return env.Null();
	});
}

static napi_value w_Channel_getCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Channel *c = args.checkSelf<Channel>();
		return Napi::Number::New(env, static_cast<double>(c->getCount()));
	});
}

static napi_value w_Channel_hasRead(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Channel *c = args.checkSelf<Channel>();
		uint64 id = static_cast<uint64>(args.checkNumber(0));
		return Napi::Boolean::New(env, c->hasRead(id));
	});
}

static napi_value w_Channel_clear(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Channel *c = args.checkSelf<Channel>();
		c->clear();
		return env.Undefined();
	});
}

static napi_value w_Channel_performAtomic(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Channel *c = args.checkSelf<Channel>();
		Napi::Value fnVal = args[0];
		if (!fnVal.IsFunction())
			throw Napi::TypeError::New(env, "Bad argument #1: function expected");
		Napi::Function fn = fnVal.As<Napi::Function>();
		Napi::Value channelObj = args.thisValue();

		return c->performAtomic([&]() -> napi_value {
			std::vector<napi_value> callArgs;
			callArgs.reserve(args.length());
			callArgs.push_back(channelObj);
			for (size_t i = 1; i < args.length(); i++)
				callArgs.push_back(args.values[i]);
			Napi::Value result = fn.Call(callArgs);
			return result;
		});
	});
}

// --- ThreadModule functions ---

static napi_value w_newChannel(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Channel *c = ensureThreadInstance()->newChannel();
		return pushNewObject(env, c);
	});
}

static napi_value w_getChannel(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string name = args.checkString(0);
		Channel *c = ensureThreadInstance()->getChannel(name);
		// getChannel returns a Channel owned by ThreadModule's StrongRef map,
		// so retain ownership only via pushObject (do NOT release).
		return pushObject(env, c);
	});
}

Napi::Object openThread(Napi::Env env)
{
	ThreadModule *inst = ensureThreadInstance();

	registerType(env, &Channel::type, &love::Object::type, {
		{ "push", w_Channel_push },
		{ "supply", w_Channel_supply },
		{ "pop", w_Channel_pop },
		{ "demand", w_Channel_demand },
		{ "peek", w_Channel_peek },
		{ "getCount", w_Channel_getCount },
		{ "hasRead", w_Channel_hasRead },
		{ "clear", w_Channel_clear },
		{ "performAtomic", w_Channel_performAtomic },
	});

	return registerModule(env, inst, "thread", {
		{ "newChannel", w_newChannel },
		{ "getChannel", w_getChannel },
	});
}

} // namespace lovejs
