/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"
#include "data_pack.h"

#include "modules/data/DataModule.h"
#include "modules/data/ByteData.h"
#include "modules/data/DataView.h"
#include "modules/data/CompressedData.h"
#include "modules/data/Compressor.h"
#include "modules/data/HashFunction.h"

namespace lovejs
{

using namespace love::data;

static DataModule *dataInstance()
{
	return love::Module::getInstance<DataModule>(love::Module::M_DATA);
}

// --- Data base methods ---

static napi_value w_Data_getSize(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::Data *d = args.checkSelf<love::Data>();
		return Napi::Number::New(env, static_cast<double>(d->getSize()));
	});
}

static napi_value w_Data_getString(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::Data *d = args.checkSelf<love::Data>();
		return Napi::String::New(env, static_cast<const char *>(d->getData()), d->getSize());
	});
}

static napi_value w_Data_getBuffer(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::Data *d = args.checkSelf<love::Data>();
		return createExternalDataBuffer(env, d);
	});
}

static napi_value w_Data_clone(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ObjectWrapper *w = tryUnwrapObject(env, args.thisValue());
		love::Data *d = args.checkSelf<love::Data>();
		love::Data *cloned = d->clone();
		Napi::Value v = pushObject(env, *w->type, cloned, static_cast<int64_t>(cloned->getSize()));
		cloned->release();
		return v;
	});
}

// --- CompressedData methods ---

static napi_value w_CompressedData_getFormat(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		CompressedData *cd = args.checkSelf<CompressedData>();
		const char *fmt = nullptr;
		if (!Compressor::getConstant(cd->getFormat(), fmt))
			throw love::Exception("Unknown compressed data format.");
		return Napi::String::New(env, fmt);
	});
}

// --- DataModule functions ---

static napi_value w_newByteData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ByteData *bd = nullptr;

		if (isObject<love::Data>(env, args[0]))
		{
			love::Data *src = args.checkObj<love::Data>(0);
			int64_t offset = args.optInt64(1, 0);
			int64_t size = args.optInt64(2, static_cast<int64_t>(src->getSize()) - offset);
			if (offset < 0 || size < 0 || static_cast<size_t>(offset + size) > src->getSize())
				throw love::Exception("Invalid offset/size for newByteData.");
			bd = dataInstance()->newByteData(static_cast<const char *>(src->getData()) + offset, static_cast<size_t>(size));
		}
		else if (args[0].IsNumber())
		{
			int64_t sz = args.checkInt64(0);
			if (sz <= 0)
				throw love::Exception("ByteData size must be positive.");
			bd = dataInstance()->newByteData(static_cast<size_t>(sz));
		}
		else
		{
			ByteSpan bytes;
			if (!tryExtractBytes(env, args[0], bytes))
				throw Napi::TypeError::New(env, "Expected size, string, Buffer, ArrayBuffer, or Data");
			bd = dataInstance()->newByteData(bytes.ptr, bytes.size);
		}

		return pushNewObject(env, bd, static_cast<int64_t>(bd->getSize()));
	});
}

static napi_value w_newDataView(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::Data *d = args.checkObj<love::Data>(0);
		int64_t offset = args.checkInt64(1);
		int64_t size = args.checkInt64(2);
		if (offset < 0 || size < 0)
			throw love::Exception("DataView offset and size must be non-negative.");
		DataView *view = dataInstance()->newDataView(d, static_cast<size_t>(offset), static_cast<size_t>(size));
		return pushNewObject(env, view);
	});
}

static napi_value w_compress(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto ctype = checkEnum<ContainerType>(env, args[0], love::data::getConstant, "container type");
		auto fmt = checkEnum<Compressor::Format>(env, args[1], Compressor::getConstant, "compressed data format");
		ByteSpan bytes;
		if (!tryExtractBytes(env, args[2], bytes))
			throw Napi::TypeError::New(env, "Expected string, Buffer, ArrayBuffer, or Data");
		int level = args.optInt(3, -1);

		CompressedData *cd = love::data::compress(fmt, bytes.ptr, bytes.size, level);
		if (ctype == CONTAINER_DATA)
			return pushNewObject(env, cd, static_cast<int64_t>(cd->getSize()));

		Napi::String res = Napi::String::New(env, static_cast<const char *>(cd->getData()), cd->getSize());
		cd->release();
		return res;
	});
}

static napi_value w_decompress(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto ctype = checkEnum<ContainerType>(env, args[0], love::data::getConstant, "container type");

		char *raw = nullptr;
		size_t rawSize = 0;

		if (isObject<CompressedData>(env, args[1]))
		{
			CompressedData *cd = args.checkObj<CompressedData>(1);
			raw = love::data::decompress(cd, rawSize);
		}
		else
		{
			auto fmt = checkEnum<Compressor::Format>(env, args[1], Compressor::getConstant, "compressed data format");
			ByteSpan bytes;
			if (!tryExtractBytes(env, args[2], bytes))
				throw Napi::TypeError::New(env, "Expected string, Buffer, ArrayBuffer, or Data");
			raw = love::data::decompress(fmt, bytes.ptr, bytes.size, rawSize);
		}

		if (ctype == CONTAINER_DATA)
		{
			ByteData *bd = dataInstance()->newByteData(raw, rawSize, true);
			return pushNewObject(env, bd, static_cast<int64_t>(bd->getSize()));
		}

		Napi::String res = Napi::String::New(env, raw, rawSize);
		delete[] raw;
		return res;
	});
}

static napi_value w_encode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto ctype = checkEnum<ContainerType>(env, args[0], love::data::getConstant, "container type");
		auto fmt = checkEnum<EncodeFormat>(env, args[1], love::data::getConstant, "encode format");
		ByteSpan bytes;
		if (!tryExtractBytes(env, args[2], bytes))
			throw Napi::TypeError::New(env, "Expected string, Buffer, ArrayBuffer, or Data");
		size_t linelen = static_cast<size_t>(args.optInt64(3, 0));

		size_t dstlen = 0;
		char *dst = love::data::encode(fmt, bytes.ptr, bytes.size, dstlen, linelen);

		if (ctype == CONTAINER_DATA)
		{
			ByteData *bd = dataInstance()->newByteData(dst, dstlen, true);
			return pushNewObject(env, bd, static_cast<int64_t>(bd->getSize()));
		}
		Napi::String res = Napi::String::New(env, dst, dstlen);
		delete[] dst;
		return res;
	});
}

static napi_value w_decode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto ctype = checkEnum<ContainerType>(env, args[0], love::data::getConstant, "container type");
		auto fmt = checkEnum<EncodeFormat>(env, args[1], love::data::getConstant, "encode format");
		ByteSpan bytes;
		if (!tryExtractBytes(env, args[2], bytes))
			throw Napi::TypeError::New(env, "Expected string, Buffer, ArrayBuffer, or Data");

		size_t dstlen = 0;
		char *dst = love::data::decode(fmt, bytes.ptr, bytes.size, dstlen);

		if (ctype == CONTAINER_DATA)
		{
			ByteData *bd = dataInstance()->newByteData(dst, dstlen, true);
			return pushNewObject(env, bd, static_cast<int64_t>(bd->getSize()));
		}
		Napi::String res = Napi::String::New(env, dst, dstlen);
		delete[] dst;
		return res;
	});
}

static napi_value w_hash(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		auto fn = checkEnum<HashFunction::Function>(env, args[0], HashFunction::getConstant, "hash function");
		ByteSpan bytes;
		if (!tryExtractBytes(env, args[1], bytes))
			throw Napi::TypeError::New(env, "Expected string, Buffer, ArrayBuffer, or Data");

		HashFunction::Value val;
		love::data::hash(fn, bytes.ptr, bytes.size, val);
		// Return as Buffer (Uint8Array) since hashes are raw binary bytes, or hex?
		// Note: LÖVE returns raw bytes in a Lua string (which is binary-safe).
		// Returning Uint8Array / Buffer avoids UTF-8 mangling in JS strings!
		return Napi::Buffer<char>::Copy(env, val.data, val.size);
	});
}

static napi_value w_pack(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return dataPack(env, args);
	});
}

static napi_value w_unpack(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return dataUnpack(env, args);
	});
}

static napi_value w_getPackedSize(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return dataGetPackedSize(env, args);
	});
}

Napi::Object openData(Napi::Env env)
{
	DataModule *inst = dataInstance();
	if (inst == nullptr)
		inst = new DataModule();

	registerType(env, &love::Data::type, &love::Object::type, {
		{ "getSize", w_Data_getSize },
		{ "getString", w_Data_getString },
		{ "getBuffer", w_Data_getBuffer },
		{ "clone", w_Data_clone },
	});
	registerType(env, &ByteData::type, &love::Data::type, {});
	registerType(env, &DataView::type, &love::Data::type, {});
	registerType(env, &CompressedData::type, &love::Data::type, {
		{ "getFormat", w_CompressedData_getFormat },
	});

	return registerModule(env, inst, "data", {
		{ "newByteData", w_newByteData },
		{ "newDataView", w_newDataView },
		{ "compress", w_compress },
		{ "decompress", w_decompress },
		{ "encode", w_encode },
		{ "decode", w_decode },
		{ "hash", w_hash },
		{ "pack", w_pack },
		{ "unpack", w_unpack },
		{ "getPackedSize", w_getPackedSize },
	});
}

} // namespace lovejs
