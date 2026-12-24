/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "graphics_internal.h"

#include "modules/graphics/Mesh.h"
#include "modules/image/Image.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace lovejs
{

using namespace love::graphics;
using love::uint8;
using love::uint16;
using love::uint32;

static inline float clamp01(float v)
{
	return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

template <typename Getter>
static char *writeAttributeData(Napi::Env env, Getter getValue, vertex::DataType type, int components, char *data)
{
	auto getComponent = [&](int i) -> float {
		Napi::Value v = getValue(i);
		if (v.IsUndefined() || v.IsNull())
			return type == vertex::DATA_FLOAT ? 0.0f : 1.0f;
		if (!v.IsNumber())
			throw Napi::TypeError::New(env, "Expected a number for vertex attribute component");
		return v.As<Napi::Number>().FloatValue();
	};

	switch (type)
	{
	case vertex::DATA_UNORM8:
	{
		uint8 *out = reinterpret_cast<uint8 *>(data);
		for (int i = 0; i < components; i++)
			out[i] = static_cast<uint8>(clamp01(getComponent(i)) * 255.0f);
		return data + sizeof(uint8) * components;
	}
	case vertex::DATA_UNORM16:
	{
		uint16 *out = reinterpret_cast<uint16 *>(data);
		for (int i = 0; i < components; i++)
			out[i] = static_cast<uint16>(clamp01(getComponent(i)) * 65535.0f);
		return data + sizeof(uint16) * components;
	}
	case vertex::DATA_FLOAT:
	{
		float *out = reinterpret_cast<float *>(data);
		for (int i = 0; i < components; i++)
			out[i] = getComponent(i);
		return data + sizeof(float) * components;
	}
	default:
		return data;
	}
}

static const char *readAttributeData(Napi::Env env, Napi::Array &out, uint32_t &outIndex, vertex::DataType type, int components, const char *data)
{
	switch (type)
	{
	case vertex::DATA_UNORM8:
	{
		const uint8 *in = reinterpret_cast<const uint8 *>(data);
		for (int i = 0; i < components; i++)
			out.Set(outIndex++, Napi::Number::New(env, static_cast<double>(in[i]) / 255.0));
		return data + sizeof(uint8) * components;
	}
	case vertex::DATA_UNORM16:
	{
		const uint16 *in = reinterpret_cast<const uint16 *>(data);
		for (int i = 0; i < components; i++)
			out.Set(outIndex++, Napi::Number::New(env, static_cast<double>(in[i]) / 65535.0));
		return data + sizeof(uint16) * components;
	}
	case vertex::DATA_FLOAT:
	{
		const float *in = reinterpret_cast<const float *>(data);
		for (int i = 0; i < components; i++)
			out.Set(outIndex++, Napi::Number::New(env, in[i]));
		return data + sizeof(float) * components;
	}
	default:
		return data;
	}
}

static napi_value w_Mesh_setVertices(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *t = args.checkSelf<Mesh>();

		int vertstart = args.optInt(1, 1) - 1;

		int vertcount = -1;
		if (!args.isNoneOrNil(2))
		{
			vertcount = args.checkInt(2);
			if (vertcount <= 0)
				throw love::Exception("Vertex count must be greater than 0.");
		}

		size_t stride = t->getVertexStride();
		size_t byteoffset = static_cast<size_t>(vertstart) * stride;
		int totalverts = static_cast<int>(t->getVertexCount());

		if (vertstart >= totalverts)
			throw love::Exception("Invalid vertex start index (must be between 1 and %d)", totalverts);

		Napi::Value input = args[0];
		bool isBytes = isObject<love::Data>(env, input) || input.IsTypedArray() || input.IsArrayBuffer() || input.IsDataView();

		if (isBytes)
		{
			ByteSpan span;
			if (!tryExtractBytes(env, input, span))
				throw Napi::TypeError::New(env, "Expected an array or Data");

			int count = vertcount >= 0 ? vertcount : (totalverts - vertstart);
			if (vertstart + count > totalverts)
				throw love::Exception("Too many vertices (expected at most %d, got %d)", totalverts - vertstart, count);

			size_t datasize = std::min(span.size, static_cast<size_t>(count) * stride);
			char *bytedata = reinterpret_cast<char *>(t->mapVertexData()) + byteoffset;
			memcpy(bytedata, span.ptr, datasize);
			t->unmapVertexData(byteoffset, datasize);
			return env.Undefined();
		}

		if (!input.IsArray())
			throw Napi::TypeError::New(env, "Expected an array or Data");

		Napi::Array arr = input.As<Napi::Array>();
		int tablelen = static_cast<int>(arr.Length());
		int count = vertcount >= 0 ? std::min(vertcount, tablelen) : tablelen;
		if (vertstart + count > totalverts)
			throw love::Exception("Too many vertices (expected at most %d, got %d)", totalverts - vertstart, count);

		const std::vector<Mesh::AttribFormat> &format = t->getVertexFormat();
		char *data = reinterpret_cast<char *>(t->mapVertexData()) + byteoffset;

		for (int i = 0; i < count; i++)
		{
			Napi::Value v = arr.Get(static_cast<uint32_t>(i));
			if (!v.IsArray())
				throw Napi::TypeError::New(env, "Expected an array of vertex components");
			Napi::Array va = v.As<Napi::Array>();

			int compIdx = 0;
			for (const Mesh::AttribFormat &f : format)
			{
				data = writeAttributeData(env, [&](int c) -> Napi::Value {
					return va.Get(static_cast<uint32_t>(compIdx + c));
				}, f.type, f.components, data);
				compIdx += f.components;
			}
		}

		t->unmapVertexData(byteoffset, static_cast<size_t>(count) * stride);
		return env.Undefined();
	});
}

static napi_value w_Mesh_setVertex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *t = args.checkSelf<Mesh>();
		size_t index = static_cast<size_t>(args.checkInt(0) - 1);

		const std::vector<Mesh::AttribFormat> &format = t->getVertexFormat();
		char *data = reinterpret_cast<char *>(t->getVertexScratchBuffer());

		if (args[1].IsArray())
		{
			Napi::Array va = args[1].As<Napi::Array>();
			int compIdx = 0;
			for (const Mesh::AttribFormat &f : format)
			{
				data = writeAttributeData(env, [&](int c) -> Napi::Value {
					return va.Get(static_cast<uint32_t>(compIdx + c));
				}, f.type, f.components, data);
				compIdx += f.components;
			}
		}
		else
		{
			int compIdx = 0;
			for (const Mesh::AttribFormat &f : format)
			{
				data = writeAttributeData(env, [&](int c) -> Napi::Value {
					return args[1 + compIdx + c];
				}, f.type, f.components, data);
				compIdx += f.components;
			}
		}

		t->setVertex(index, t->getVertexScratchBuffer(), t->getVertexStride());
		return env.Undefined();
	});
}

static napi_value w_Mesh_getVertex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *t = args.checkSelf<Mesh>();
		size_t index = static_cast<size_t>(args.checkInt(0) - 1);

		char *buf = reinterpret_cast<char *>(t->getVertexScratchBuffer());
		t->getVertex(index, buf, t->getVertexStride());

		const std::vector<Mesh::AttribFormat> &format = t->getVertexFormat();
		Napi::Array out = Napi::Array::New(env);
		uint32_t outIdx = 0;
		const char *data = buf;
		for (const Mesh::AttribFormat &f : format)
			data = readAttributeData(env, out, outIdx, f.type, f.components, data);
		return out;
	});
}

static napi_value w_Mesh_setVertexAttribute(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *t = args.checkSelf<Mesh>();
		size_t vertindex = static_cast<size_t>(args.checkInt(0) - 1);
		int attribindex = args.checkInt(1) - 1;

		int components = 0;
		vertex::DataType type = t->getAttributeInfo(attribindex, components);

		char data[sizeof(float) * 4];
		if (args[2].IsArray())
		{
			Napi::Array va = args[2].As<Napi::Array>();
			writeAttributeData(env, [&](int c) -> Napi::Value {
				return va.Get(static_cast<uint32_t>(c));
			}, type, components, data);
		}
		else
		{
			writeAttributeData(env, [&](int c) -> Napi::Value {
				return args[2 + c];
			}, type, components, data);
		}

		t->setVertexAttribute(vertindex, attribindex, data, sizeof(data));
		return env.Undefined();
	});
}

static napi_value w_Mesh_getVertexAttribute(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *t = args.checkSelf<Mesh>();
		size_t vertindex = static_cast<size_t>(args.checkInt(0) - 1);
		int attribindex = args.checkInt(1) - 1;

		int components = 0;
		vertex::DataType type = t->getAttributeInfo(attribindex, components);

		char data[sizeof(float) * 4];
		t->getVertexAttribute(vertindex, attribindex, data, sizeof(data));

		Napi::Array out = Napi::Array::New(env);
		uint32_t outIdx = 0;
		readAttributeData(env, out, outIdx, type, components, data);
		return out;
	});
}

static napi_value w_Mesh_getVertexCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, static_cast<double>(args.checkSelf<Mesh>()->getVertexCount()));
	});
}

static napi_value w_Mesh_getVertexFormat(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const std::vector<Mesh::AttribFormat> &format = args.checkSelf<Mesh>()->getVertexFormat();

		Napi::Array out = Napi::Array::New(env, format.size());
		for (size_t i = 0; i < format.size(); i++)
		{
			const char *tname = nullptr;
			if (!vertex::getConstant(format[i].type, tname))
				throw love::Exception("Unknown vertex attribute data type.");
			out.Set(static_cast<uint32_t>(i), makeTuple(env, {
				Napi::String::New(env, format[i].name),
				Napi::String::New(env, tname),
				Napi::Number::New(env, format[i].components),
			}));
		}
		return out;
	});
}

static napi_value w_Mesh_setVertexMap(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *t = args.checkSelf<Mesh>();

		if (args.isNoneOrNil(0))
		{
			t->setVertexMap();
			return env.Undefined();
		}

		Napi::Value input = args[0];
		bool isBytes = isObject<love::Data>(env, input) || input.IsTypedArray() || input.IsArrayBuffer() || input.IsDataView();

		if (isBytes)
		{
			ByteSpan span;
			if (!tryExtractBytes(env, input, span))
				throw Napi::TypeError::New(env, "Expected an array or Data");

			IndexDataType indextype = checkEnum<IndexDataType>(env, args[1], vertex::getConstant, "index data type");
			size_t datatypesize = vertex::getIndexDataSize(indextype);
			int indexcount = args.optInt(2, static_cast<int>(span.size / datatypesize));
			if (indexcount < 1 || static_cast<size_t>(indexcount) * datatypesize > span.size)
				throw love::Exception("Invalid index count: %d", indexcount);

			t->setVertexMap(indextype, span.ptr, static_cast<size_t>(indexcount) * datatypesize);
			return env.Undefined();
		}

		std::vector<uint32> vertexmap;
		if (input.IsArray())
		{
			Napi::Array arr = input.As<Napi::Array>();
			uint32_t len = arr.Length();
			vertexmap.reserve(len);
			for (uint32_t i = 0; i < len; i++)
			{
				Napi::Value v = arr.Get(i);
				if (!v.IsNumber())
					throw Napi::TypeError::New(env, "Expected a number");
				vertexmap.push_back(static_cast<uint32>(v.As<Napi::Number>().DoubleValue()) - 1);
			}
		}
		else
		{
			if (args.length() == 0 || input.IsUndefined() || input.IsNull())
				throw Napi::TypeError::New(env, "Expected an array or Data");
			size_t n = args.length();
			vertexmap.reserve(n);
			for (size_t i = 0; i < n; i++)
				vertexmap.push_back(static_cast<uint32>(args.checkInt(i)) - 1);
		}

		t->setVertexMap(vertexmap);
		return env.Undefined();
	});
}

static napi_value w_Mesh_getVertexMap(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<uint32> vertexmap;
		if (!args.checkSelf<Mesh>()->getVertexMap(vertexmap))
			return env.Null();

		Napi::Array out = Napi::Array::New(env, vertexmap.size());
		for (size_t i = 0; i < vertexmap.size(); i++)
			out.Set(static_cast<uint32_t>(i), Napi::Number::New(env, static_cast<double>(vertexmap[i]) + 1.0));
		return out;
	});
}

static napi_value w_Mesh_setTexture(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *t = args.checkSelf<Mesh>();
		if (args.isNoneOrNil(0))
			t->setTexture();
		else
			t->setTexture(args.checkObj<Texture>(0));
		return env.Undefined();
	});
}

static napi_value w_Mesh_getTexture(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Texture *tex = args.checkSelf<Mesh>()->getTexture();
		if (tex == nullptr)
			return env.Null();

		if (dynamic_cast<Image *>(tex) != nullptr)
			return pushObject(env, static_cast<Image *>(tex));
		if (dynamic_cast<Canvas *>(tex) != nullptr)
			return pushObject(env, static_cast<Canvas *>(tex));
		return pushObject(env, tex);
	});
}

static napi_value w_Mesh_setDrawMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *t = args.checkSelf<Mesh>();
		PrimitiveType mode = checkEnum<PrimitiveType>(env, args[0], vertex::getConstant, "mesh draw mode");
		t->setDrawMode(mode);
		return env.Undefined();
	});
}

static napi_value w_Mesh_getDrawMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const char *str = nullptr;
		if (!vertex::getConstant(args.checkSelf<Mesh>()->getDrawMode(), str))
			throw love::Exception("Unknown mesh draw mode.");
		return Napi::String::New(env, str);
	});
}

static napi_value w_Mesh_setDrawRange(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *t = args.checkSelf<Mesh>();
		if (args.isNoneOrNil(0))
			t->setDrawRange();
		else
			t->setDrawRange(args.checkInt(0) - 1, args.checkInt(1));
		return env.Undefined();
	});
}

static napi_value w_Mesh_getDrawRange(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int start = 0, count = 1;
		if (!args.checkSelf<Mesh>()->getDrawRange(start, count))
			return env.Null();
		return makeTuple(env, {
			Napi::Number::New(env, start + 1),
			Napi::Number::New(env, count),
		});
	});
}

static napi_value w_Mesh_attachAttribute(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *t = args.checkSelf<Mesh>();
		std::string name = args.checkString(0);
		Mesh *mesh = args.checkObj<Mesh>(1);
		AttributeStep step = STEP_PER_VERTEX;
		if (!args.isNoneOrNil(2))
			step = checkEnum<AttributeStep>(env, args[2], vertex::getConstant, "vertex attribute step");
		std::string attachname = args.optString(3, name);
		t->attachAttribute(name, mesh, attachname, step);
		return env.Undefined();
	});
}

static napi_value w_Mesh_detachAttribute(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *t = args.checkSelf<Mesh>();
		bool success = t->detachAttribute(args.checkString(0));
		return Napi::Boolean::New(env, success);
	});
}

static napi_value w_Mesh_isAttributeEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *t = args.checkSelf<Mesh>();
		return Napi::Boolean::New(env, t->isAttributeEnabled(args.checkString(0)));
	});
}

static napi_value w_Mesh_setAttributeEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Mesh *t = args.checkSelf<Mesh>();
		t->setAttributeEnabled(args.checkString(0), args.checkBool(1));
		return env.Undefined();
	});
}

static napi_value w_Mesh_flush(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<Mesh>()->flush();
		return env.Undefined();
	});
}

void registerGraphicsMeshType(Napi::Env env)
{
	registerType(env, &Mesh::type, &Drawable::type, {
		{ "setVertices", w_Mesh_setVertices },
		{ "setVertex", w_Mesh_setVertex },
		{ "getVertex", w_Mesh_getVertex },
		{ "setVertexAttribute", w_Mesh_setVertexAttribute },
		{ "getVertexAttribute", w_Mesh_getVertexAttribute },
		{ "getVertexCount", w_Mesh_getVertexCount },
		{ "getVertexFormat", w_Mesh_getVertexFormat },
		{ "setVertexMap", w_Mesh_setVertexMap },
		{ "getVertexMap", w_Mesh_getVertexMap },
		{ "setTexture", w_Mesh_setTexture },
		{ "getTexture", w_Mesh_getTexture },
		{ "setDrawMode", w_Mesh_setDrawMode },
		{ "getDrawMode", w_Mesh_getDrawMode },
		{ "setDrawRange", w_Mesh_setDrawRange },
		{ "getDrawRange", w_Mesh_getDrawRange },
		{ "attachAttribute", w_Mesh_attachAttribute },
		{ "detachAttribute", w_Mesh_detachAttribute },
		{ "isAttributeEnabled", w_Mesh_isAttributeEnabled },
		{ "setAttributeEnabled", w_Mesh_setAttributeEnabled },
		{ "flush", w_Mesh_flush },
	});
}

} // namespace lovejs
