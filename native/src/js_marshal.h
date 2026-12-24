/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#pragma once

#include <napi.h>
#include "js_runtime.h"
#include "common/Data.h"
#include "common/Exception.h"

#include <string>
#include <utility>
#include <vector>

namespace lovejs
{

// Execute a lambda, converting C++ exceptions into JS Error exceptions.
template <typename Fn>
inline napi_value wrapNative(napi_env rawEnv, Fn &&fn)
{
	Napi::Env env(rawEnv);
	try
	{
		return fn(env);
	}
	catch (const Napi::Error &e)
	{
		e.ThrowAsJavaScriptException();
		return nullptr;
	}
	catch (const std::exception &e)
	{
		Napi::Error::New(env, e.what()).ThrowAsJavaScriptException();
		return nullptr;
	}
}

// Helper for extracting CallbackInfo safely inside napi_callback functions.
struct Args
{
	Napi::Env env;
	napi_value thisVal = nullptr;
	std::vector<napi_value> values;

	Args(napi_env rawEnv, napi_callback_info info) : env(rawEnv)
	{
		size_t argc = 0;
		napi_get_cb_info(rawEnv, info, &argc, nullptr, &thisVal, nullptr);
		values.resize(argc);
		if (argc > 0)
			napi_get_cb_info(rawEnv, info, &argc, values.data(), &thisVal, nullptr);
	}

	size_t length() const { return values.size(); }

	Napi::Value operator[](size_t idx) const
	{
		if (idx >= values.size())
			return env.Undefined();
		return Napi::Value(env, values[idx]);
	}

	Napi::Value thisValue() const { return Napi::Value(env, thisVal); }

	bool isNoneOrNil(size_t idx) const
	{
		if (idx >= values.size())
			return true;
		Napi::Value v(env, values[idx]);
		return v.IsUndefined() || v.IsNull();
	}

	double checkNumber(size_t idx) const
	{
		Napi::Value v = (*this)[idx];
		if (!v.IsNumber())
			throw Napi::TypeError::New(env, "Bad argument #" + std::to_string(idx + 1) + ": number expected");
		return v.As<Napi::Number>().DoubleValue();
	}

	double optNumber(size_t idx, double def) const
	{
		return isNoneOrNil(idx) ? def : checkNumber(idx);
	}

	int checkInt(size_t idx) const
	{
		return static_cast<int>(checkNumber(idx));
	}

	int optInt(size_t idx, int def) const
	{
		return isNoneOrNil(idx) ? def : checkInt(idx);
	}

	int64_t checkInt64(size_t idx) const
	{
		return static_cast<int64_t>(checkNumber(idx));
	}

	int64_t optInt64(size_t idx, int64_t def) const
	{
		return isNoneOrNil(idx) ? def : checkInt64(idx);
	}

	bool checkBool(size_t idx) const
	{
		Napi::Value v = (*this)[idx];
		if (!v.IsBoolean())
			throw Napi::TypeError::New(env, "Bad argument #" + std::to_string(idx + 1) + ": boolean expected");
		return v.As<Napi::Boolean>().Value();
	}

	bool toBool(size_t idx) const
	{
		if (idx >= values.size())
			return false;
		return (*this)[idx].ToBoolean().Value();
	}

	bool optBool(size_t idx, bool def) const
	{
		return isNoneOrNil(idx) ? def : checkBool(idx);
	}

	std::string checkString(size_t idx) const
	{
		Napi::Value v = (*this)[idx];
		if (!v.IsString())
			throw Napi::TypeError::New(env, "Bad argument #" + std::to_string(idx + 1) + ": string expected");
		return v.As<Napi::String>().Utf8Value();
	}

	std::string optString(size_t idx, const std::string &def) const
	{
		return isNoneOrNil(idx) ? def : checkString(idx);
	}

	template <typename T>
	T *checkSelf() const
	{
		return checkObject<T>(env, thisValue(), "self");
	}

	template <typename T>
	T *checkObj(size_t idx) const
	{
		return checkObject<T>(env, (*this)[idx]);
	}

	template <typename T>
	T *optObj(size_t idx) const
	{
		return optObject<T>(env, (*this)[idx]);
	}
};

// Enum checking helper matching LÖVE's StringMap getConstant pattern.
template <typename EnumT>
inline EnumT checkEnum(
	Napi::Env env,
	Napi::Value val,
	bool (*getConst)(const char *, EnumT &),
	const char *enumName)
{
	if (!val.IsString())
		throw Napi::TypeError::New(env, std::string("Expected string for ") + enumName);
	std::string s = val.As<Napi::String>().Utf8Value();
	EnumT out;
	if (!getConst(s.c_str(), out))
		throw Napi::Error::New(env, std::string("Invalid ") + enumName + ": " + s);
	return out;
}

inline Napi::Array makeTuple(Napi::Env env, std::initializer_list<Napi::Value> items)
{
	Napi::Array arr = Napi::Array::New(env, items.size());
	uint32_t i = 0;
	for (Napi::Value v : items)
		arr.Set(i++, v);
	return arr;
}

// Create a zero-copy external ArrayBuffer backed by a retained love::Data*.
inline Napi::ArrayBuffer createExternalDataBuffer(Napi::Env env, love::Data *data)
{
	if (data == nullptr || data->getSize() == 0)
		return Napi::ArrayBuffer::New(env, 0);

	data->retain();
	return Napi::ArrayBuffer::New(
		env,
		data->getData(),
		data->getSize(),
		[](Napi::Env /*env*/, void * /*raw*/, love::Data *hint)
		{
			if (hint != nullptr)
				hint->release();
		},
		data);
}

// Extract raw byte slice from string, ArrayBuffer, TypedArray/Buffer, or love::Data.
struct ByteSpan
{
	const char *ptr = nullptr;
	size_t size = 0;
	std::string ownedString; // keeps string alive if input was a JS string
};

inline bool tryExtractBytes(Napi::Env env, Napi::Value val, ByteSpan &out)
{
	if (val.IsString())
	{
		out.ownedString = val.As<Napi::String>().Utf8Value();
		out.ptr = out.ownedString.data();
		out.size = out.ownedString.size();
		return true;
	}
	if (val.IsTypedArray())
	{
		Napi::TypedArray ta = val.As<Napi::TypedArray>();
		Napi::ArrayBuffer ab = ta.ArrayBuffer();
		out.ptr = static_cast<const char *>(ab.Data()) + ta.ByteOffset();
		out.size = ta.ByteLength();
		return true;
	}
	if (val.IsArrayBuffer())
	{
		Napi::ArrayBuffer ab = val.As<Napi::ArrayBuffer>();
		out.ptr = static_cast<const char *>(ab.Data());
		out.size = ab.ByteLength();
		return true;
	}
	if (val.IsDataView())
	{
		Napi::DataView dv = val.As<Napi::DataView>();
		out.ptr = static_cast<const char *>(dv.ArrayBuffer().Data()) + dv.ByteOffset();
		out.size = dv.ByteLength();
		return true;
	}
	if (isObject<love::Data>(env, val))
	{
		love::Data *d = checkObject<love::Data>(env, val);
		out.ptr = static_cast<const char *>(d->getData());
		out.size = d->getSize();
		return true;
	}
	return false;
}

} // namespace lovejs
