/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "js_variant.h"
#include "js_runtime.h"
#include "common/Exception.h"

#include <vector>

namespace lovejs
{

static love::Variant variantFromJSInternal(Napi::Env env, Napi::Value val, std::vector<Napi::Object> &seen)
{
	if (val.IsUndefined() || val.IsNull())
		return love::Variant();

	if (val.IsBoolean())
		return love::Variant(val.As<Napi::Boolean>().Value());

	if (val.IsNumber())
		return love::Variant(val.As<Napi::Number>().DoubleValue());

	if (val.IsString())
	{
		std::string s = val.As<Napi::String>().Utf8Value();
		return love::Variant(s.data(), s.size());
	}

	if (val.IsExternal())
		return love::Variant(val.As<Napi::External<void>>().Data());

	if (val.IsObject())
	{
		ObjectWrapper *w = tryUnwrapObject(env, val);
		if (w != nullptr)
		{
			if (w->object == nullptr)
				throw love::Exception("Cannot use object after it has been released.");
			return love::Variant(w->type, w->object);
		}

		if (val.IsFunction() || val.IsArrayBuffer() || val.IsTypedArray())
			return love::Variant::unknown();

		Napi::Object obj = val.As<Napi::Object>();
		for (const auto &prev : seen)
		{
			if (prev.StrictEquals(obj))
				throw love::Exception("Cycle detected in object/array");
		}

		seen.push_back(obj);
		auto *table = new std::vector<std::pair<love::Variant, love::Variant>>();
		bool ok = true;

		if (obj.IsArray())
		{
			Napi::Array arr = obj.As<Napi::Array>();
			uint32_t len = arr.Length();
			table->reserve(len);
			for (uint32_t i = 0; i < len; i++)
			{
				love::Variant v = variantFromJSInternal(env, arr.Get(i), seen);
				if (v.getType() == love::Variant::UNKNOWN)
				{
					ok = false;
					break;
				}
				table->emplace_back(love::Variant(static_cast<double>(i + 1)), std::move(v));
			}
		}
		else
		{
			Napi::Array keys = obj.GetPropertyNames();
			uint32_t len = keys.Length();
			table->reserve(len);
			for (uint32_t i = 0; i < len; i++)
			{
				Napi::Value kVal = keys.Get(i);
				love::Variant k = variantFromJSInternal(env, kVal, seen);
				love::Variant v = variantFromJSInternal(env, obj.Get(kVal), seen);
				if (k.getType() == love::Variant::UNKNOWN || v.getType() == love::Variant::UNKNOWN)
				{
					ok = false;
					break;
				}
				table->emplace_back(std::move(k), std::move(v));
			}
		}

		seen.pop_back();
		if (ok)
			return love::Variant(table);
		delete table;
	}

	return love::Variant::unknown();
}

love::Variant variantFromJS(Napi::Env env, Napi::Value val)
{
	std::vector<Napi::Object> seen;
	return variantFromJSInternal(env, val, seen);
}

Napi::Value variantToJS(Napi::Env env, const love::Variant &var)
{
	const auto &d = var.getData();
	switch (var.getType())
	{
	case love::Variant::BOOLEAN:
		return Napi::Boolean::New(env, d.boolean);
	case love::Variant::NUMBER:
		return Napi::Number::New(env, d.number);
	case love::Variant::STRING:
		return Napi::String::New(env, d.string->str, d.string->len);
	case love::Variant::SMALLSTRING:
		return Napi::String::New(env, d.smallstring.str, d.smallstring.len);
	case love::Variant::LUSERDATA:
		return Napi::External<void>::New(env, d.userdata);
	case love::Variant::LOVEOBJECT:
		return pushObject(env, *d.objectproxy.type, d.objectproxy.object);
	case love::Variant::TABLE:
	{
		auto *table = d.table->table;
		// Detect sequential 1..N numeric keys to reconstruct a JS Array.
		bool isSequentialArray = !table->empty();
		for (size_t i = 0; i < table->size(); i++)
		{
			const auto &k = (*table)[i].first;
			if (k.getType() != love::Variant::NUMBER || k.getData().number != static_cast<double>(i + 1))
			{
				isSequentialArray = false;
				break;
			}
		}
		if (isSequentialArray)
		{
			Napi::Array arr = Napi::Array::New(env, table->size());
			for (size_t i = 0; i < table->size(); i++)
				arr.Set(static_cast<uint32_t>(i), variantToJS(env, (*table)[i].second));
			return arr;
		}
		Napi::Object obj = Napi::Object::New(env);
		for (const auto &kv : *table)
			obj.Set(variantToJS(env, kv.first), variantToJS(env, kv.second));
		return obj;
	}
	case love::Variant::NIL:
	default:
		return env.Null();
	}
}

} // namespace lovejs
