/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "js_runtime.h"
#include "js_reference.h"

#include <cstdio>
#include <sstream>

namespace lovejs
{

// Random 128-bit UUID tag identifying wrapped love::Object instances.
const napi_type_tag LOVE_OBJECT_TYPE_TAG = {
	0x6c6f76656a733131ULL,
	0x4f424a4543545441ULL
};

EnvState::~EnvState()
{
	// Detach any surviving JsReferences before V8 tears down the env.
	for (JsReference *r : liveRefs)
		r->invalidateFromEnvTeardown();
	liveRefs.clear();

	// Delete weak refs in objectCache (finalizers will still release objects).
	for (auto &kv : objectCache)
	{
		if (kv.second != nullptr)
			napi_delete_reference(env, kv.second);
	}
	objectCache.clear();
	constructors.clear();
	moduleExports.clear();
	loveObject.Reset();
}

EnvState *getEnvState(Napi::Env env)
{
	return env.GetInstanceData<EnvState>();
}

static void finalizeObjectWrapper(napi_env env, void *data, void * /*hint*/)
{
	auto *wrapper = static_cast<ObjectWrapper *>(data);
	if (wrapper == nullptr)
		return;

	if (wrapper->object != nullptr)
	{
		if (wrapper->state != nullptr)
		{
			auto it = wrapper->state->objectCache.find(wrapper->object);
			if (it != wrapper->state->objectCache.end())
			{
				if (it->second != nullptr)
					napi_delete_reference(env, it->second);
				wrapper->state->objectCache.erase(it);
			}
		}

		if (wrapper->externalBytes > 0)
		{
			int64_t ignored = 0;
			napi_adjust_external_memory(env, -wrapper->externalBytes, &ignored);
			wrapper->externalBytes = 0;
		}

		love::Object *obj = wrapper->object;
		wrapper->object = nullptr;
		obj->release();
	}

	delete wrapper;
}

static napi_value jsObjectConstructor(napi_env env, napi_callback_info info)
{
	napi_value thisVal = nullptr;
	napi_get_cb_info(env, info, nullptr, nullptr, &thisVal, nullptr);
	return thisVal;
}

static napi_value w_Object_type(napi_env env, napi_callback_info info)
{
	napi_value thisVal = nullptr;
	napi_get_cb_info(env, info, nullptr, nullptr, &thisVal, nullptr);
	ObjectWrapper *w = tryUnwrapObject(env, Napi::Value(env, thisVal));
	if (!w || !w->type)
	{
		Napi::TypeError::New(env, "Expected love Object").ThrowAsJavaScriptException();
		return nullptr;
	}
	return Napi::String::New(env, w->type->getName());
}

static napi_value w_Object_typeOf(napi_env env, napi_callback_info info)
{
	size_t argc = 1;
	napi_value args[1] = { nullptr };
	napi_value thisVal = nullptr;
	napi_get_cb_info(env, info, &argc, args, &thisVal, nullptr);

	ObjectWrapper *w = tryUnwrapObject(env, Napi::Value(env, thisVal));
	if (!w || !w->type)
	{
		Napi::TypeError::New(env, "Expected love Object").ThrowAsJavaScriptException();
		return nullptr;
	}

	if (argc < 1 || !Napi::Value(env, args[0]).IsString())
	{
		Napi::TypeError::New(env, "Expected string argument to typeOf").ThrowAsJavaScriptException();
		return nullptr;
	}

	std::string name = Napi::Value(env, args[0]).As<Napi::String>().Utf8Value();
	love::Type *t = love::Type::byName(name.c_str());
	bool match = (t != nullptr) && w->type->isa(*t);
	return Napi::Boolean::New(env, match);
}

static napi_value w_Object_release(napi_env env, napi_callback_info info)
{
	napi_value thisVal = nullptr;
	napi_get_cb_info(env, info, nullptr, nullptr, &thisVal, nullptr);
	ObjectWrapper *w = tryUnwrapObject(env, Napi::Value(env, thisVal));
	if (!w)
	{
		Napi::TypeError::New(env, "Expected love Object").ThrowAsJavaScriptException();
		return nullptr;
	}

	love::Object *obj = w->object;
	if (obj != nullptr)
	{
		if (w->state != nullptr)
		{
			auto it = w->state->objectCache.find(obj);
			if (it != w->state->objectCache.end())
			{
				if (it->second != nullptr)
					napi_delete_reference(env, it->second);
				w->state->objectCache.erase(it);
			}
		}

		if (w->externalBytes > 0)
		{
			int64_t ignored = 0;
			napi_adjust_external_memory(env, -w->externalBytes, &ignored);
			w->externalBytes = 0;
		}

		w->object = nullptr;
		obj->release();
		return Napi::Boolean::New(env, true);
	}

	return Napi::Boolean::New(env, false);
}

static napi_value w_Object_toString(napi_env env, napi_callback_info info)
{
	napi_value thisVal = nullptr;
	napi_get_cb_info(env, info, nullptr, nullptr, &thisVal, nullptr);
	ObjectWrapper *w = tryUnwrapObject(env, Napi::Value(env, thisVal));
	if (!w || !w->type)
		return Napi::String::New(env, "[Object]");

	char buf[128];
	std::snprintf(buf, sizeof(buf), "%s: %p", w->type->getName(), static_cast<void *>(w->object));
	return Napi::String::New(env, buf);
}

void registerBaseObjectType(Napi::Env env)
{
	auto *state = getEnvState(env);
	if (state->constructors.count(&love::Object::type))
		return;

	registerType(env, &love::Object::type, nullptr, {
		{ "type", w_Object_type },
		{ "typeOf", w_Object_typeOf },
		{ "release", w_Object_release },
		{ "toString", w_Object_toString },
	});
}

void registerType(
	Napi::Env env,
	love::Type *type,
	love::Type *parentType,
	const std::vector<MethodDef> &methods)
{
	type->init();
	auto *state = getEnvState(env);

	if (parentType != nullptr && !state->constructors.count(parentType))
	{
		if (parentType == &love::Object::type)
			registerBaseObjectType(env);
		else
			registerType(env, parentType, &love::Object::type, {});
	}

	napi_value ctor = nullptr;
	napi_define_class(
		env,
		type->getName(),
		NAPI_AUTO_LENGTH,
		jsObjectConstructor,
		nullptr,
		0,
		nullptr,
		&ctor);

	Napi::Object proto = Napi::Object(env, ctor).Get("prototype").As<Napi::Object>();

	// Define methods directly on the prototype (not via napi_define_class properties)
	// so inherited methods on subclasses don't trigger V8 FunctionTemplate receiver checks;
	// type safety is enforced by LOVE_OBJECT_TYPE_TAG + love::Type::isa().
	if (!methods.empty())
	{
		std::vector<napi_property_descriptor> props;
		props.reserve(methods.size());
		for (const auto &m : methods)
		{
			napi_property_descriptor desc = {};
			desc.utf8name = m.name;
			desc.method = m.cb;
			desc.attributes = static_cast<napi_property_attributes>(napi_writable | napi_configurable);
			props.push_back(desc);
		}
		napi_define_properties(env, proto, props.size(), props.data());
	}

	if (parentType != nullptr)
	{
		auto it = state->constructors.find(parentType);
		if (it != state->constructors.end())
		{
			Napi::Object parentProto = it->second.Value().Get("prototype").As<Napi::Object>();
			Napi::Function setPrototypeOf = env.Global().Get("Object").As<Napi::Object>().Get("setPrototypeOf").As<Napi::Function>();
			setPrototypeOf.Call({ proto, parentProto });
		}
	}

	state->constructors[type] = Napi::Persistent(Napi::Function(env, ctor));
}

Napi::Value pushObject(Napi::Env env, love::Type &type, love::Object *object, int64_t externalBytes)
{
	if (object == nullptr)
		return env.Null();

	auto *state = getEnvState(env);

	// Check weak identity cache first so === always holds for the same C++ object.
	auto cacheIt = state->objectCache.find(object);
	if (cacheIt != state->objectCache.end() && cacheIt->second != nullptr)
	{
		napi_value existing = nullptr;
		if (napi_get_reference_value(env, cacheIt->second, &existing) == napi_ok && existing != nullptr)
			return Napi::Value(env, existing);
		// Collected already — clean up stale weak ref.
		napi_delete_reference(env, cacheIt->second);
		state->objectCache.erase(cacheIt);
	}

	// Ensure type is registered (fall back to Object if a worker thread didn't open the module).
	auto ctorIt = state->constructors.find(&type);
	if (ctorIt == state->constructors.end())
	{
		registerBaseObjectType(env);
		ctorIt = state->constructors.find(&love::Object::type);
	}

	Napi::Object instance = ctorIt->second.New({});

	auto *wrapper = new ObjectWrapper();
	wrapper->type = &type;
	wrapper->object = object;
	wrapper->externalBytes = externalBytes;
	wrapper->state = state;

	object->retain();

	napi_type_tag_object(env, instance, &LOVE_OBJECT_TYPE_TAG);
	napi_wrap(env, instance, wrapper, finalizeObjectWrapper, nullptr, nullptr);

	if (externalBytes > 0)
	{
		int64_t ignored = 0;
		napi_adjust_external_memory(env, externalBytes, &ignored);
	}

	// Store weak ref (initial_refcount = 0) in identity cache.
	napi_ref weakRef = nullptr;
	if (napi_create_reference(env, instance, 0, &weakRef) == napi_ok && weakRef != nullptr)
		state->objectCache[object] = weakRef;

	return instance;
}

ObjectWrapper *tryUnwrapObject(Napi::Env env, Napi::Value val)
{
	if (!val.IsObject())
		return nullptr;

	bool matches = false;
	if (napi_check_object_type_tag(env, val, &LOVE_OBJECT_TYPE_TAG, &matches) != napi_ok || !matches)
		return nullptr;

	void *nativePtr = nullptr;
	if (napi_unwrap(env, val, &nativePtr) != napi_ok || nativePtr == nullptr)
		return nullptr;

	return static_cast<ObjectWrapper *>(nativePtr);
}

bool isObjectType(Napi::Env env, Napi::Value val, const love::Type &type)
{
	ObjectWrapper *w = tryUnwrapObject(env, val);
	return w != nullptr && w->type != nullptr && w->type->isa(type);
}

love::Object *checkObjectRaw(Napi::Env env, Napi::Value val, const love::Type &type, const char *argDesc)
{
	ObjectWrapper *w = tryUnwrapObject(env, val);
	if (w == nullptr || w->type == nullptr || !w->type->isa(type))
	{
		std::string msg = "Bad argument";
		if (argDesc != nullptr)
		{
			msg += " (";
			msg += argDesc;
			msg += ")";
		}
		msg += ": expected ";
		msg += type.getName();
		throw Napi::TypeError::New(env, msg);
	}

	if (w->object == nullptr)
		throw Napi::Error::New(env, "Cannot use object after it has been released.");

	return w->object;
}

Napi::Object registerModule(
	Napi::Env env,
	love::Module *module,
	const char *name,
	const std::vector<MethodDef> &functions)
{
	auto *state = getEnvState(env);

	if (module != nullptr)
	{
		love::Module *existing = love::Module::getInstance<love::Module>(module->getModuleType());
		if (existing == nullptr)
			love::Module::registerInstance(module);
	}

	Napi::Object modObj = Napi::Object::New(env);
	for (const auto &fn : functions)
	{
		napi_value jsFn = nullptr;
		napi_create_function(env, fn.name, NAPI_AUTO_LENGTH, fn.cb, nullptr, &jsFn);
		modObj.Set(fn.name, Napi::Value(env, jsFn));
	}

	if (module != nullptr)
		state->moduleExports[static_cast<int>(module->getModuleType())] = Napi::Persistent(modObj);

	if (!state->loveObject.IsEmpty())
		state->loveObject.Value().Set(name, modObj);

	return modObj;
}

} // namespace lovejs
