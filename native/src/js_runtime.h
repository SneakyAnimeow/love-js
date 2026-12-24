/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#pragma once

#include <napi.h>

#include "common/Object.h"
#include "common/Module.h"
#include "common/types.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace lovejs
{

class JsReference;
struct EnvState;

// Unique type tag for all wrapped love::Object instances.
extern const napi_type_tag LOVE_OBJECT_TYPE_TAG;

struct ObjectWrapper
{
	love::Type *type = nullptr;
	love::Object *object = nullptr;
	int64_t externalBytes = 0;
	EnvState *state = nullptr;
};

struct MethodDef
{
	const char *name;
	napi_callback cb;
};

struct EnvState
{
	napi_env env = nullptr;
	std::unordered_map<const love::Type *, Napi::FunctionReference> constructors;
	std::unordered_map<love::Object *, napi_ref> objectCache;
	std::unordered_map<int, Napi::ObjectReference> moduleExports;
	std::unordered_set<JsReference *> liveRefs;
	Napi::ObjectReference loveObject;

	explicit EnvState(napi_env env) : env(env) {}
	~EnvState();
};

EnvState *getEnvState(Napi::Env env);

// Register a love::Type constructor/prototype (inheriting from parentType if non-null).
void registerType(
	Napi::Env env,
	love::Type *type,
	love::Type *parentType,
	const std::vector<MethodDef> &methods);

// Register the base love::Object prototype (called once per EnvState).
void registerBaseObjectType(Napi::Env env);

// Push/wrap a love::Object* into JS, reusing cached JS wrapper for === identity.
// Note: retains object (+1) on first wrap; caller still owns its own reference.
Napi::Value pushObject(Napi::Env env, love::Type &type, love::Object *object, int64_t externalBytes = 0);

template <typename T>
inline Napi::Value pushObject(Napi::Env env, T *object, int64_t externalBytes = 0)
{
	return pushObject(env, T::type, object, externalBytes);
}

// Push a newly allocated object and release the caller's initial +1 refcount.
template <typename T>
inline Napi::Value pushNewObject(Napi::Env env, T *object, int64_t externalBytes = 0)
{
	if (object == nullptr)
		return env.Null();
	Napi::Value v = pushObject(env, T::type, object, externalBytes);
	object->release();
	return v;
}

// Unwrap helpers
ObjectWrapper *tryUnwrapObject(Napi::Env env, Napi::Value val);
bool isObjectType(Napi::Env env, Napi::Value val, const love::Type &type);
love::Object *checkObjectRaw(Napi::Env env, Napi::Value val, const love::Type &type, const char *argDesc = nullptr);

template <typename T>
inline T *checkObject(Napi::Env env, Napi::Value val, const char *argDesc = nullptr)
{
	return static_cast<T *>(checkObjectRaw(env, val, T::type, argDesc));
}

template <typename T>
inline T *optObject(Napi::Env env, Napi::Value val)
{
	if (val.IsUndefined() || val.IsNull())
		return nullptr;
	return checkObject<T>(env, val);
}

template <typename T>
inline bool isObject(Napi::Env env, Napi::Value val)
{
	return isObjectType(env, val, T::type);
}

// Register a C++ Module instance and attach its JS exports object to love.<name>.
Napi::Object registerModule(
	Napi::Env env,
	love::Module *module,
	const char *name,
	const std::vector<MethodDef> &functions);

} // namespace lovejs
