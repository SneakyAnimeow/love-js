/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "graphics_internal.h"

#include "modules/graphics/Shader.h"
#include "modules/graphics/Texture.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace lovejs
{

using namespace love::graphics;

// --- Value collection helpers ---

static void collectFloats(Napi::Env env, Napi::Value val, std::vector<float> &out)
{
	if (val.IsArray())
	{
		Napi::Array arr = val.As<Napi::Array>();
		uint32_t len = arr.Length();
		for (uint32_t i = 0; i < len; i++)
			collectFloats(env, arr.Get(i), out);
	}
	else if (val.IsNumber())
	{
		out.push_back(val.As<Napi::Number>().FloatValue());
	}
	else
	{
		throw Napi::TypeError::New(env, "Expected a number or array of numbers");
	}
}

static void collectInts(Napi::Env env, Napi::Value val, std::vector<int> &out)
{
	if (val.IsArray())
	{
		Napi::Array arr = val.As<Napi::Array>();
		uint32_t len = arr.Length();
		for (uint32_t i = 0; i < len; i++)
			collectInts(env, arr.Get(i), out);
	}
	else if (val.IsBoolean())
	{
		out.push_back(val.As<Napi::Boolean>().Value() ? 1 : 0);
	}
	else if (val.IsNumber())
	{
		out.push_back(static_cast<int>(val.As<Napi::Number>().DoubleValue()));
	}
	else
	{
		throw Napi::TypeError::New(env, "Expected a boolean, number, or array of them");
	}
}

static void collectUInts(Napi::Env env, Napi::Value val, std::vector<unsigned int> &out)
{
	if (val.IsArray())
	{
		Napi::Array arr = val.As<Napi::Array>();
		uint32_t len = arr.Length();
		for (uint32_t i = 0; i < len; i++)
			collectUInts(env, arr.Get(i), out);
	}
	else if (val.IsNumber())
	{
		out.push_back(static_cast<unsigned int>(static_cast<int64_t>(val.As<Napi::Number>().DoubleValue())));
	}
	else
	{
		throw Napi::TypeError::New(env, "Expected a number or array of numbers");
	}
}

static float readFloat(Napi::Env env, Napi::Value val)
{
	if (!val.IsNumber())
		throw Napi::TypeError::New(env, "Expected a number");
	return val.As<Napi::Number>().FloatValue();
}

// --- Data upload helper ---

static void sendData(Shader *shader, const Shader::UniformInfo *info, love::Data *data,
	const Args &args, size_t offsetIdx, bool columnmajor, bool colors)
{
	if (info->baseType == Shader::UNIFORM_SAMPLER)
		throw love::Exception("Uniform sampler values (textures) cannot be sent to Shaders via Data objects.");
	if (info->count <= 0)
		throw love::Exception("Invalid shader uniform.");

	size_t stride = info->dataSize / static_cast<size_t>(info->count);
	if (stride == 0)
		throw love::Exception("Invalid shader uniform.");

	int64_t offset = args.optInt64(offsetIdx, 0);
	if (offset < 0)
		throw love::Exception("Offset cannot be negative.");

	size_t dataSize = data->getSize();
	if (static_cast<size_t>(offset) >= dataSize)
		throw love::Exception("Offset must be less than the size of the Data.");

	size_t available = dataSize - static_cast<size_t>(offset);
	size_t size = available;

	if (!args.isNoneOrNil(offsetIdx + 1))
	{
		int64_t sizearg = args.checkInt64(offsetIdx + 1);
		if (sizearg <= 0)
			throw love::Exception("Size must be greater than 0.");
		else if (static_cast<size_t>(sizearg) > available)
			throw love::Exception("Size and offset must fit within the Data's bounds.");
		else if (static_cast<size_t>(sizearg) % stride != 0)
			throw love::Exception("Size (%d) must be a multiple of the uniform's size in bytes (%d).",
				static_cast<int>(sizearg), static_cast<int>(stride));
		else if (static_cast<size_t>(sizearg) > info->dataSize)
			throw love::Exception("Size must not be greater than the uniform's total size in bytes.");
		size = static_cast<size_t>(sizearg);
	}
	else
	{
		size = std::min((available / stride) * stride, info->dataSize);
	}

	if (size == 0)
		throw love::Exception("Size to copy must be greater than 0.");

	int count = static_cast<int>(size / stride);
	const char *src = static_cast<const char *>(data->getData()) + static_cast<size_t>(offset);

	if (info->baseType != Shader::UNIFORM_MATRIX || columnmajor)
	{
		std::memcpy(info->data, src, size);
	}
	else
	{
		int columns = info->matrix.columns;
		int rows = info->matrix.rows;
		const float *source = reinterpret_cast<const float *>(src);
		float *dest = info->floats;

		for (int i = 0; i < count; i++)
		{
			for (int row = 0; row < rows; row++)
			{
				for (int column = 0; column < columns; column++)
					dest[column * rows + row] = source[row * columns + column];
			}
			source += columns * rows;
			dest += columns * rows;
		}
	}

	if (colors && love::graphics::isGammaCorrect())
	{
		int components = info->components;
		float *values = info->floats;
		for (int i = 0; i < count; i++)
		{
			float *v = values + i * components;
			love::Colorf c(v[0], v[1], components > 2 ? v[2] : 0.0f, 1.0f);
			love::graphics::gammaCorrectColor(c);
			v[0] = c.r;
			if (components > 1)
				v[1] = c.g;
			if (components > 2)
				v[2] = c.b;
		}
	}

	shader->updateUniform(info, count);
}

// --- Typed send helpers ---

static void sendFloats(Shader *shader, const Shader::UniformInfo *info, const std::vector<float> &values)
{
	int components = info->components;
	if (components <= 0)
		throw love::Exception("Invalid shader uniform.");

	int count = std::min<int>(info->count, static_cast<int>(values.size() / components));
	if (count <= 0)
		throw love::Exception("Not enough values for shader uniform '%s'.", info->name.c_str());

	std::memcpy(info->floats, values.data(), static_cast<size_t>(count) * components * sizeof(float));
	shader->updateUniform(info, count);
}

static void sendFloats(Shader *shader, const Shader::UniformInfo *info, const Args &args, size_t start,
	Napi::Env env)
{
	if (start < args.length() && isObject<love::Data>(env, args[start]))
	{
		sendData(shader, info, args.checkObj<love::Data>(start), args, start + 1, false, false);
		return;
	}

	std::vector<float> values;
	for (size_t i = start; i < args.length(); i++)
		collectFloats(env, args[i], values);
	sendFloats(shader, info, values);
}

static void sendInts(Shader *shader, const Shader::UniformInfo *info, const Args &args, size_t start,
	Napi::Env env)
{
	if (start < args.length() && isObject<love::Data>(env, args[start]))
	{
		sendData(shader, info, args.checkObj<love::Data>(start), args, start + 1, false, false);
		return;
	}

	std::vector<int> values;
	for (size_t i = start; i < args.length(); i++)
		collectInts(env, args[i], values);

	int components = info->components;
	if (components <= 0)
		throw love::Exception("Invalid shader uniform.");

	int count = std::min<int>(info->count, static_cast<int>(values.size() / components));
	if (count <= 0)
		throw love::Exception("Not enough values for shader uniform '%s'.", info->name.c_str());

	std::memcpy(info->ints, values.data(), static_cast<size_t>(count) * components * sizeof(int));
	shader->updateUniform(info, count);
}

static void sendUInts(Shader *shader, const Shader::UniformInfo *info, const Args &args, size_t start,
	Napi::Env env)
{
	if (start < args.length() && isObject<love::Data>(env, args[start]))
	{
		sendData(shader, info, args.checkObj<love::Data>(start), args, start + 1, false, false);
		return;
	}

	std::vector<unsigned int> values;
	for (size_t i = start; i < args.length(); i++)
		collectUInts(env, args[i], values);

	int components = info->components;
	if (components <= 0)
		throw love::Exception("Invalid shader uniform.");

	int count = std::min<int>(info->count, static_cast<int>(values.size() / components));
	if (count <= 0)
		throw love::Exception("Not enough values for shader uniform '%s'.", info->name.c_str());

	std::memcpy(info->uints, values.data(), static_cast<size_t>(count) * components * sizeof(unsigned int));
	shader->updateUniform(info, count);
}

static bool parseMatrixLayout(Napi::Env env, Napi::Value val, bool &columnmajor)
{
	typedef love::math::Transform::MatrixLayout MatrixLayout;
	if (!val.IsString())
		throw Napi::TypeError::New(env, "Expected string for matrix layout");

	std::string s = val.As<Napi::String>().Utf8Value();
	MatrixLayout layout;
	if (!love::math::Transform::getConstant(s.c_str(), layout))
		throw love::Exception("Invalid matrix layout: %s", s.c_str());

	columnmajor = (layout == love::math::Transform::MATRIX_COLUMN_MAJOR);
	return true;
}

static void sendMatrices(Shader *shader, const Shader::UniformInfo *info, const Args &args, size_t start,
	Napi::Env env)
{
	bool columnmajor = false;
	size_t idx = start;

	if (idx < args.length() && args[idx].IsString())
	{
		parseMatrixLayout(env, args[idx], columnmajor);
		idx++;
	}

	if (idx < args.length() && isObject<love::Data>(env, args[idx]))
	{
		love::Data *data = args.checkObj<love::Data>(idx);
		size_t rest = idx + 1;
		if (rest < args.length() && args[rest].IsString())
		{
			parseMatrixLayout(env, args[rest], columnmajor);
			rest++;
		}
		sendData(shader, info, data, args, rest, columnmajor, false);
		return;
	}

	if (idx >= args.length())
		throw Napi::TypeError::New(env, "Expected a matrix, Transform, or array of numbers");

	if (info->count <= 0)
		throw love::Exception("Invalid shader uniform.");

	int count = std::min<int>(info->count, static_cast<int>(args.length() - idx));
	int columns = info->matrix.columns;
	int rows = info->matrix.rows;
	int elements = columns * rows;
	float *values = info->floats;

	for (int i = 0; i < count; i++)
	{
		Napi::Value val = args[idx + i];

		if (columns == 4 && rows == 4 && isObject<love::math::Transform>(env, val))
		{
			love::math::Transform *t = checkObject<love::math::Transform>(env, val);
			std::memcpy(&values[i * elements], t->getMatrix().getElements(), sizeof(float) * 16);
			continue;
		}

		if (!val.IsArray())
			throw Napi::TypeError::New(env, "Expected a matrix array, Transform, or array of numbers");

		Napi::Array arr = val.As<Napi::Array>();
		uint32_t len = arr.Length();
		bool nested = len > 0 && arr.Get(uint32_t(0)).IsArray();
		int n = i * elements;

		if (nested)
		{
			if (columnmajor)
			{
				for (int column = 0; column < columns; column++)
				{
					Napi::Value colVal = arr.Get(static_cast<uint32_t>(column));
					if (!colVal.IsArray())
						throw Napi::TypeError::New(env, "Invalid matrix array");
					Napi::Array colArr = colVal.As<Napi::Array>();
					for (int row = 0; row < rows; row++)
						values[n + column * rows + row] =
							readFloat(env, colArr.Get(static_cast<uint32_t>(row)));
				}
			}
			else
			{
				for (int row = 0; row < rows; row++)
				{
					Napi::Value rowVal = arr.Get(static_cast<uint32_t>(row));
					if (!rowVal.IsArray())
						throw Napi::TypeError::New(env, "Invalid matrix array");
					Napi::Array rowArr = rowVal.As<Napi::Array>();
					for (int column = 0; column < columns; column++)
						values[n + column * rows + row] =
							readFloat(env, rowArr.Get(static_cast<uint32_t>(column)));
				}
			}
		}
		else if (columnmajor)
		{
			for (int column = 0; column < columns; column++)
			{
				for (int row = 0; row < rows; row++)
					values[n + column * rows + row] =
						readFloat(env, arr.Get(static_cast<uint32_t>(column * rows + row)));
			}
		}
		else
		{
			for (int column = 0; column < columns; column++)
			{
				for (int row = 0; row < rows; row++)
					values[n + column * rows + row] =
						readFloat(env, arr.Get(static_cast<uint32_t>(row * columns + column)));
			}
		}
	}

	shader->updateUniform(info, count);
}

static void sendTextures(Shader *shader, const Shader::UniformInfo *info, const Args &args, size_t start,
	Napi::Env env)
{
	if (start < args.length() && isObject<love::Data>(env, args[start]))
		throw love::Exception("Uniform sampler values (textures) cannot be sent to Shaders via Data objects.");

	if (start >= args.length())
		throw Napi::TypeError::New(env, "Expected a Texture");

	if (info->count <= 0)
		throw love::Exception("Invalid shader uniform.");

	int count = std::min<int>(info->count, static_cast<int>(args.length() - start));
	std::vector<Texture *> textures;
	textures.reserve(static_cast<size_t>(count));

	for (int i = 0; i < count; i++)
	{
		Texture *tex = args.checkObj<Texture>(start + static_cast<size_t>(i));
		if (tex->getTextureType() != info->textureType)
			throw love::Exception("Invalid texture type for uniform.");
		textures.push_back(tex);
	}

	shader->sendTextures(info, textures.data(), count);
}

// --- Shader methods ---

static napi_value w_Shader_hasUniform(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Shader *shader = args.checkSelf<Shader>();
		return Napi::Boolean::New(env, shader->getUniformInfo(args.checkString(0)) != nullptr);
	});
}

static napi_value w_Shader_getWarnings(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::String::New(env, args.checkSelf<Shader>()->getWarnings());
	});
}

static napi_value w_Shader_send(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Shader *shader = args.checkSelf<Shader>();
		std::string name = args.checkString(0);
		const Shader::UniformInfo *ui = shader->getUniformInfo(name);
		if (ui == nullptr)
			throw love::Exception(
				"Shader uniform '%s' does not exist.\nA common error is to define but not use the variable.",
				name.c_str());

		switch (ui->baseType)
		{
		case Shader::UNIFORM_FLOAT:
			sendFloats(shader, ui, args, 1, env);
			break;
		case Shader::UNIFORM_MATRIX:
			sendMatrices(shader, ui, args, 1, env);
			break;
		case Shader::UNIFORM_INT:
		case Shader::UNIFORM_BOOL:
			sendInts(shader, ui, args, 1, env);
			break;
		case Shader::UNIFORM_UINT:
			sendUInts(shader, ui, args, 1, env);
			break;
		case Shader::UNIFORM_SAMPLER:
			sendTextures(shader, ui, args, 1, env);
			break;
		default:
			throw love::Exception("Unknown variable type for shader uniform '%s'.", name.c_str());
		}
		return env.Undefined();
	});
}

static napi_value w_Shader_sendColor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Shader *shader = args.checkSelf<Shader>();
		std::string name = args.checkString(0);
		const Shader::UniformInfo *ui = shader->getUniformInfo(name);
		if (ui == nullptr)
			throw love::Exception(
				"Shader uniform '%s' does not exist.\nA common error is to define but not use the variable.",
				name.c_str());

		if (ui->baseType != Shader::UNIFORM_FLOAT || ui->components < 3 || ui->components > 4)
			throw love::Exception("sendColor can only be used on vec3 or vec4 uniforms.");

		if (1 < args.length() && isObject<love::Data>(env, args[1]))
		{
			sendData(shader, ui, args.checkObj<love::Data>(1), args, 2, false, true);
			return env.Undefined();
		}

		std::vector<float> values;
		for (size_t i = 1; i < args.length(); i++)
		{
			if (!args[i].IsArray())
				throw Napi::TypeError::New(env, "Expected a color array");

			love::Colorf c = readColorArg(args, i);
			if (love::graphics::isGammaCorrect())
				love::graphics::gammaCorrectColor(c);

			float rgba[4] = { c.r, c.g, c.b, c.a };
			values.insert(values.end(), rgba, rgba + ui->components);
		}

		sendFloats(shader, ui, values);
		return env.Undefined();
	});
}

void registerGraphicsShaderType(Napi::Env env)
{
	registerType(env, &Shader::type, &love::Object::type, {
		{ "hasUniform", w_Shader_hasUniform },
		{ "getWarnings", w_Shader_getWarnings },
		{ "send", w_Shader_send },
		{ "sendColor", w_Shader_sendColor },
	});
}

} // namespace lovejs
