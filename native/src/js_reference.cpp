/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "js_reference.h"
#include "js_runtime.h"

namespace lovejs
{

JsReference::JsReference(Napi::Env env, Napi::Value value)
	: env(env)
	, ref(nullptr)
	, state(getEnvState(env))
	, boxed(false)
{
	// In Node-API v9, napi_create_reference only accepts objects/functions.
	// Box primitives (strings, numbers, booleans, etc.) in a 1-element Array.
	napi_value target = value;
	if (!value.IsObject() && !value.IsFunction())
	{
		Napi::Array box = Napi::Array::New(env, 1);
		box.Set(uint32_t(0), value);
		target = box;
		boxed = true;
	}
	napi_create_reference(env, target, 1, &ref);
	if (state != nullptr)
		state->liveRefs.insert(this);
}

JsReference::~JsReference()
{
	if (state != nullptr)
		state->liveRefs.erase(this);

	if (env != nullptr && ref != nullptr)
	{
		napi_delete_reference(env, ref);
		ref = nullptr;
	}
}

Napi::Value JsReference::getValue() const
{
	if (!isValid())
		return Napi::Value();

	napi_value val = nullptr;
	if (napi_get_reference_value(env, ref, &val) != napi_ok || val == nullptr)
		return Napi::Env(env).Undefined();

	Napi::Value out(env, val);
	if (boxed && out.IsArray())
		return out.As<Napi::Array>().Get(uint32_t(0));
	return out;
}

void JsReference::invalidateFromEnvTeardown()
{
	if (env != nullptr && ref != nullptr)
	{
		napi_delete_reference(env, ref);
		ref = nullptr;
	}
	env = nullptr;
	state = nullptr;
}

} // namespace lovejs
