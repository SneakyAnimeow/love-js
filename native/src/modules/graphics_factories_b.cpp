/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "graphics_internal.h"

#include "common/Data.h"
#include "modules/graphics/Font.h"
#include "modules/graphics/Mesh.h"
#include "modules/graphics/ParticleSystem.h"
#include "modules/graphics/SpriteBatch.h"
#include "modules/graphics/Text.h"
#include "modules/graphics/Texture.h"

#include <string>
#include <vector>

namespace lovejs
{

using namespace love::graphics;

namespace
{

static float clamp01(float v)
{
	return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

static vertex::Usage readMeshUsage(Napi::Env env, const Args &args, size_t idx)
{
	if (args.isNoneOrNil(idx))
		return vertex::USAGE_DYNAMIC;

	return checkEnum<vertex::Usage>(env, args[idx], vertex::getConstant, "usage hint");
}

static PrimitiveType readMeshDrawMode(Napi::Env env, const Args &args, size_t idx)
{
	if (args.isNoneOrNil(idx))
		return PRIMITIVE_TRIANGLE_FAN;

	return checkEnum<PrimitiveType>(env, args[idx], vertex::getConstant, "mesh draw mode");
}

static Napi::Value getFormatField(Napi::Object obj, const char *name, uint32_t index)
{
	Napi::Value value = obj.Get(name);
	if (value.IsUndefined() || value.IsNull())
		value = obj.Get(index);
	return value;
}

static Mesh::AttribFormat readAttribFormat(Napi::Env env, Napi::Value val)
{
	if (!val.IsObject())
		throw Napi::TypeError::New(env, "Expected a vertex attribute format table or object");

	Napi::Object obj = val.As<Napi::Object>();
	Mesh::AttribFormat format;

	Napi::Value nameVal = getFormatField(obj, "name", 0);
	if (!nameVal.IsString())
		throw Napi::TypeError::New(env, "Vertex attribute format requires a string name");
	format.name = nameVal.As<Napi::String>().Utf8Value();

	format.type = vertex::DATA_FLOAT;
	Napi::Value typeVal = getFormatField(obj, "type", 1);
	if (!typeVal.IsUndefined() && !typeVal.IsNull())
	{
		if (!typeVal.IsString())
			throw Napi::TypeError::New(env, "Vertex attribute data type must be a string");

		std::string typeName = typeVal.As<Napi::String>().Utf8Value();
		if (!vertex::getConstant(typeName.c_str(), format.type))
			throw love::Exception("Invalid Mesh vertex data type name: %s", typeName.c_str());
	}

	int components = 4;
	Napi::Value componentsVal = getFormatField(obj, "components", 2);
	if (!componentsVal.IsUndefined() && !componentsVal.IsNull())
	{
		if (!componentsVal.IsNumber())
			throw Napi::TypeError::New(env, "Vertex attribute components must be a number");
		components = componentsVal.As<Napi::Number>().Int32Value();
	}

	if (components <= 0 || components > 4)
		throw love::Exception("Number of vertex attribute components must be between 1 and 4 (got %d)", components);

	format.components = components;
	return format;
}

static bool looksLikeVertexFormatArray(Napi::Array arr)
{
	if (arr.Length() == 0)
		return false;

	Napi::Value first = arr.Get(uint32_t(0));
	if (first.IsArray())
	{
		Napi::Array entry = first.As<Napi::Array>();
		return entry.Length() > 0 && entry.Get(uint32_t(0)).IsString();
	}

	return first.IsObject();
}

static float readVertexComponent(Napi::Env env, Napi::Array arr, uint32_t index, float def)
{
	Napi::Value value = arr.Get(index);
	if (value.IsUndefined() || value.IsNull())
		return def;

	if (!value.IsNumber())
		throw Napi::TypeError::New(env, "Expected a number for vertex component");

	return value.As<Napi::Number>().FloatValue();
}

static Vertex readStandardVertex(Napi::Env env, Napi::Value val)
{
	if (!val.IsArray())
		throw Napi::TypeError::New(env, "Expected a table of vertex tables");

	Napi::Array arr = val.As<Napi::Array>();

	Vertex v;
	v.x = readVertexComponent(env, arr, 0, 0.0f);
	v.y = readVertexComponent(env, arr, 1, 0.0f);
	v.s = readVertexComponent(env, arr, 2, 0.0f);
	v.t = readVertexComponent(env, arr, 3, 0.0f);

	float r = clamp01(readVertexComponent(env, arr, 4, 1.0f));
	float g = clamp01(readVertexComponent(env, arr, 5, 1.0f));
	float b = clamp01(readVertexComponent(env, arr, 6, 1.0f));
	float a = clamp01(readVertexComponent(env, arr, 7, 1.0f));

	v.color.r = static_cast<unsigned char>(r * 255.0f);
	v.color.g = static_cast<unsigned char>(g * 255.0f);
	v.color.b = static_cast<unsigned char>(b * 255.0f);
	v.color.a = static_cast<unsigned char>(a * 255.0f);
	return v;
}

static char *writeAttributeData(Napi::Env env, Napi::Array vertex, uint32_t &componentIndex,
	vertex::DataType type, int components, char *data)
{
	auto readComponent = [&](int i) -> float {
		float value = readVertexComponent(env, vertex, componentIndex + static_cast<uint32_t>(i), 0.0f);
		return value;
	};

	switch (type)
	{
	case vertex::DATA_UNORM8:
	{
		unsigned char *out = reinterpret_cast<unsigned char *>(data);
		for (int i = 0; i < components; i++)
			out[i] = static_cast<unsigned char>(clamp01(readComponent(i)) * 255.0f);
		componentIndex += static_cast<uint32_t>(components);
		return data + sizeof(unsigned char) * components;
	}
	case vertex::DATA_UNORM16:
	{
		love::uint16 *out = reinterpret_cast<love::uint16 *>(data);
		for (int i = 0; i < components; i++)
			out[i] = static_cast<love::uint16>(clamp01(readComponent(i)) * 65535.0f);
		componentIndex += static_cast<uint32_t>(components);
		return data + sizeof(love::uint16) * components;
	}
	case vertex::DATA_FLOAT:
	{
		float *out = reinterpret_cast<float *>(data);
		for (int i = 0; i < components; i++)
			out[i] = readComponent(i);
		componentIndex += static_cast<uint32_t>(components);
		return data + sizeof(float) * components;
	}
	default:
		throw love::Exception("Unknown vertex attribute data type.");
	}
}

} // namespace

static napi_value w_newSpriteBatch(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);

		Texture *texture = args.checkObj<Texture>(0);
		int maxSprites = args.optInt(1, 1000);
		vertex::Usage usage = readMeshUsage(env, args, 2);

		SpriteBatch *obj = gfxInstance()->newSpriteBatch(texture, maxSprites, usage);
		return pushNewObject(env, obj);
	});
}

static napi_value w_newParticleSystem(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);

		Texture *texture = args.checkObj<Texture>(0);
		int buffer = args.optInt(1, 1000);
		if (buffer < 1 || static_cast<love::uint32>(buffer) > ParticleSystem::MAX_PARTICLES)
			throw love::Exception("Invalid ParticleSystem size");

		ParticleSystem *obj = gfxInstance()->newParticleSystem(texture, buffer);
		return pushNewObject(env, obj);
	});
}

static napi_value w_newText(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);

		Font *font = args.checkObj<Font>(0);

		std::vector<Font::ColoredString> strings;
		if (args.length() > 1 && !args.isNoneOrNil(1))
			readColoredStringsArg(env, args[1], strings);

		Text *obj = gfxInstance()->newText(font, strings);
		return pushNewObject(env, obj);
	});
}

static napi_value w_newMesh(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Graphics *gfx = gfxInstance();
		Mesh *obj = nullptr;

		Napi::Value first = args[0];

		if (first.IsNumber())
		{
			int count = args.checkInt(0);
			PrimitiveType mode = readMeshDrawMode(env, args, 1);
			vertex::Usage usage = readMeshUsage(env, args, 2);
			obj = gfx->newMesh(count, mode, usage);
		}
		else if (first.IsArray())
		{
			Napi::Array arr = first.As<Napi::Array>();
			bool isFormat = looksLikeVertexFormatArray(arr);

			if (!isFormat)
			{
				PrimitiveType mode = readMeshDrawMode(env, args, 1);
				vertex::Usage usage = readMeshUsage(env, args, 2);

				uint32_t len = arr.Length();
				std::vector<Vertex> vertices;
				vertices.reserve(len);
				for (uint32_t i = 0; i < len; i++)
					vertices.push_back(readStandardVertex(env, arr.Get(i)));

				if (vertices.empty())
					throw love::Exception("Invalid number of vertices (0).");

				obj = gfx->newMesh(vertices, mode, usage);
			}
			else
			{
				PrimitiveType mode = readMeshDrawMode(env, args, 2);
				vertex::Usage usage = readMeshUsage(env, args, 3);

				uint32_t formatLen = arr.Length();
				std::vector<Mesh::AttribFormat> formats;
				formats.reserve(formatLen);
				for (uint32_t i = 0; i < formatLen; i++)
					formats.push_back(readAttribFormat(env, arr.Get(i)));

				if (formats.empty())
					throw love::Exception("Vertex format cannot be empty.");

				if (args.length() > 1 && args[1].IsNumber())
				{
					int vertexCount = args.checkInt(1);
					obj = gfx->newMesh(formats, vertexCount, mode, usage);
				}
				else if (args.length() > 1 && args[1].IsArray())
				{
					Napi::Array vertices = args[1].As<Napi::Array>();
					uint32_t vertexCount = vertices.Length();

					size_t stride = 0;
					for (const Mesh::AttribFormat &format : formats)
						stride += vertex::getDataTypeSize(format.type) * static_cast<size_t>(format.components);

					if (vertexCount == 0 || stride == 0)
						throw love::Exception("Data size is too small for specified vertex attribute formats.");

					std::vector<char> data(stride * static_cast<size_t>(vertexCount));
					for (uint32_t i = 0; i < vertexCount; i++)
					{
						Napi::Value vertexVal = vertices.Get(i);
						if (!vertexVal.IsArray())
							throw Napi::TypeError::New(env, "Expected a table of vertex tables");
						Napi::Array vertex = vertexVal.As<Napi::Array>();

						char *dst = data.data() + static_cast<size_t>(i) * stride;
						uint32_t componentIndex = 0;
						for (const Mesh::AttribFormat &format : formats)
							dst = writeAttributeData(env, vertex, componentIndex, format.type, format.components, dst);
					}

					obj = gfx->newMesh(formats, data.data(), data.size(), mode, usage);
				}
				else if (args.length() > 1 &&
					(isObject<love::Data>(env, args[1]) || args[1].IsTypedArray() ||
						args[1].IsArrayBuffer() || args[1].IsDataView()))
				{
					ByteSpan span;
					if (!tryExtractBytes(env, args[1], span))
						throw Napi::TypeError::New(env, "Expected vertex data or a Data object");
					obj = gfx->newMesh(formats, span.ptr, span.size, mode, usage);
				}
				else
				{
					throw love::Exception("Expected a vertex count, vertex data, or table of vertices.");
				}
			}
		}
		else
		{
			throw Napi::TypeError::New(env, "Expected a number, table of vertices, or vertex format table");
		}

		if (obj == nullptr)
			return env.Null();

		return pushNewObject(env, obj);
	});
}

std::vector<MethodDef> getGraphicsFactoryMethodsB()
{
	return {
		{ "newSpriteBatch", w_newSpriteBatch },
		{ "newParticleSystem", w_newParticleSystem },
		{ "newText", w_newText },
		{ "newMesh", w_newMesh },
	};
}

} // namespace lovejs
