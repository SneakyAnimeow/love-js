/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/math/MathModule.h"
#include "modules/math/RandomGenerator.h"
#include "modules/math/BezierCurve.h"
#include "modules/math/Transform.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace lovejs
{

using namespace love::math;
using love::uint32;
using love::uint64;

static Math *mathInstance()
{
	return love::Module::getInstance<Math>(love::Module::M_MATH);
}

static double numberFromValue(Napi::Env env, Napi::Value v, const char *what)
{
	if (!v.IsNumber())
		throw Napi::TypeError::New(env, std::string("Expected number for ") + what);
	return v.As<Napi::Number>().DoubleValue();
}

static double clamp01(double x)
{
	return std::min(std::max(x, 0.0), 1.0);
}

static std::vector<love::Vector2> readVertices(const Args &args, size_t idx)
{
	std::vector<love::Vector2> vertices;

	if (args[idx].IsArray())
	{
		Napi::Array arr = args[idx].As<Napi::Array>();
		uint32_t len = arr.Length();
		if (len > 0 && arr.Get(uint32_t(0)).IsArray())
		{
			vertices.reserve(len);
			for (uint32_t i = 0; i < len; i++)
			{
				Napi::Value item = arr.Get(i);
				if (!item.IsArray())
					throw Napi::TypeError::New(args.env, "Expected vertex array");
				Napi::Array pair = item.As<Napi::Array>();
				vertices.emplace_back(
					static_cast<float>(numberFromValue(args.env, pair.Get(uint32_t(0)), "vertex x")),
					static_cast<float>(numberFromValue(args.env, pair.Get(uint32_t(1)), "vertex y")));
			}
		}
		else
		{
			vertices.reserve(len / 2);
			for (uint32_t i = 0; i < len; i += 2)
			{
				float x = static_cast<float>(numberFromValue(args.env, arr.Get(i), "vertex x"));
				float y = static_cast<float>(numberFromValue(args.env, arr.Get(i + 1), "vertex y"));
				vertices.emplace_back(x, y);
			}
		}
	}
	else
	{
		size_t count = args.length() - idx;
		vertices.reserve(count / 2);
		for (size_t i = idx; i < args.length(); i += 2)
		{
			float x = static_cast<float>(args.checkNumber(i));
			float y = static_cast<float>(args.checkNumber(i + 1));
			vertices.emplace_back(x, y);
		}
	}

	return vertices;
}

// --- RandomGenerator methods ---

static double randomValue(RandomGenerator *rng, const Args &args)
{
	double r = rng->random();
	if (!args.isNoneOrNil(1))
	{
		double l = args.checkNumber(0);
		double u = args.checkNumber(1);
		return std::floor(r * (u - l + 1.0)) + l;
	}
	if (!args.isNoneOrNil(0))
	{
		double l = args.checkNumber(0);
		return std::floor(r * l) + 1.0;
	}
	return r;
}

static double checkRandomSeedPart(const Args &args, size_t idx)
{
	double num = args.checkNumber(idx);
	if (!std::isfinite(num))
		throw love::Exception("invalid random seed");
	return num;
}

static RandomGenerator::Seed readRandomSeed(const Args &args, size_t idx)
{
	RandomGenerator::Seed s;
	if (!args.isNoneOrNil(idx + 1))
	{
		s.b32.low = static_cast<uint32>(checkRandomSeedPart(args, idx));
		s.b32.high = static_cast<uint32>(checkRandomSeedPart(args, idx + 1));
	}
	else
		s.b64 = static_cast<uint64>(checkRandomSeedPart(args, idx));
	return s;
}

static napi_value w_RandomGenerator_random(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RandomGenerator *rng = args.checkSelf<RandomGenerator>();
		return Napi::Number::New(env, randomValue(rng, args));
	});
}

static napi_value w_RandomGenerator_randomNormal(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RandomGenerator *rng = args.checkSelf<RandomGenerator>();
		double stddev = args.optNumber(0, 1.0);
		double mean = args.optNumber(1, 0.0);
		return Napi::Number::New(env, rng->randomNormal(stddev) + mean);
	});
}

static napi_value w_RandomGenerator_setSeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RandomGenerator *rng = args.checkSelf<RandomGenerator>();
		rng->setSeed(readRandomSeed(args, 0));
		return env.Undefined();
	});
}

static napi_value w_RandomGenerator_getSeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RandomGenerator *rng = args.checkSelf<RandomGenerator>();
		RandomGenerator::Seed s = rng->getSeed();
		return makeTuple(env, {
			Napi::Number::New(env, static_cast<double>(s.b32.low)),
			Napi::Number::New(env, static_cast<double>(s.b32.high)),
		});
	});
}

static napi_value w_RandomGenerator_setState(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RandomGenerator *rng = args.checkSelf<RandomGenerator>();
		rng->setState(args.checkString(0));
		return env.Undefined();
	});
}

static napi_value w_RandomGenerator_getState(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RandomGenerator *rng = args.checkSelf<RandomGenerator>();
		return Napi::String::New(env, rng->getState());
	});
}

// --- BezierCurve methods ---

static napi_value w_BezierCurve_getDegree(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		return Napi::Number::New(env, static_cast<double>(curve->getDegree()));
	});
}

static napi_value w_BezierCurve_getDerivative(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		BezierCurve *deriv = new BezierCurve(curve->getDerivative());
		return pushNewObject(env, deriv);
	});
}

static napi_value w_BezierCurve_getControlPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		int idx = args.checkInt(0);
		if (idx > 0)
			idx--;
		love::Vector2 v = curve->getControlPoint(idx);
		return makeTuple(env, {
			Napi::Number::New(env, v.x),
			Napi::Number::New(env, v.y),
		});
	});
}

static napi_value w_BezierCurve_setControlPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		int idx = args.checkInt(0);
		float x = static_cast<float>(args.checkNumber(1));
		float y = static_cast<float>(args.checkNumber(2));
		if (idx > 0)
			idx--;
		curve->setControlPoint(idx, love::Vector2(x, y));
		return env.Undefined();
	});
}

static napi_value w_BezierCurve_insertControlPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		float x = static_cast<float>(args.checkNumber(0));
		float y = static_cast<float>(args.checkNumber(1));
		int idx = args.optInt(2, -1);
		if (idx > 0)
			idx--;
		curve->insertControlPoint(love::Vector2(x, y), idx);
		return env.Undefined();
	});
}

static napi_value w_BezierCurve_removeControlPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		int idx = args.checkInt(0);
		if (idx > 0)
			idx--;
		curve->removeControlPoint(idx);
		return env.Undefined();
	});
}

static napi_value w_BezierCurve_getControlPointCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		return Napi::Number::New(env, static_cast<double>(curve->getControlPointCount()));
	});
}

static napi_value w_BezierCurve_translate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		float dx = static_cast<float>(args.checkNumber(0));
		float dy = static_cast<float>(args.checkNumber(1));
		curve->translate(love::Vector2(dx, dy));
		return env.Undefined();
	});
}

static napi_value w_BezierCurve_rotate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		double phi = args.checkNumber(0);
		float ox = static_cast<float>(args.optNumber(1, 0.0));
		float oy = static_cast<float>(args.optNumber(2, 0.0));
		curve->rotate(phi, love::Vector2(ox, oy));
		return env.Undefined();
	});
}

static napi_value w_BezierCurve_scale(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		double s = args.checkNumber(0);
		float ox = static_cast<float>(args.optNumber(1, 0.0));
		float oy = static_cast<float>(args.optNumber(2, 0.0));
		curve->scale(s, love::Vector2(ox, oy));
		return env.Undefined();
	});
}

static napi_value w_BezierCurve_evaluate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		love::Vector2 v = curve->evaluate(args.checkNumber(0));
		return makeTuple(env, {
			Napi::Number::New(env, v.x),
			Napi::Number::New(env, v.y),
		});
	});
}

static napi_value w_BezierCurve_getSegment(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		double t1 = args.checkNumber(0);
		double t2 = args.checkNumber(1);
		BezierCurve *segment = curve->getSegment(t1, t2);
		return pushNewObject(env, segment);
	});
}

static Napi::Array vector2ArrayToJS(Napi::Env env, const std::vector<love::Vector2> &points)
{
	Napi::Array arr = Napi::Array::New(env, points.size() * 2);
	uint32_t idx = 0;
	for (const auto &p : points)
	{
		arr.Set(idx++, Napi::Number::New(env, p.x));
		arr.Set(idx++, Napi::Number::New(env, p.y));
	}
	return arr;
}

static napi_value w_BezierCurve_render(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		int accuracy = args.optInt(0, 5);
		std::vector<love::Vector2> points = curve->render(accuracy);
		return vector2ArrayToJS(env, points);
	});
}

static napi_value w_BezierCurve_renderSegment(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		BezierCurve *curve = args.checkSelf<BezierCurve>();
		double start = args.checkNumber(0);
		double end = args.checkNumber(1);
		int accuracy = args.optInt(2, 5);
		std::vector<love::Vector2> points = curve->renderSegment(start, end, accuracy);
		return vector2ArrayToJS(env, points);
	});
}

// --- Transform methods ---

static napi_value w_Transform_clone(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = args.checkSelf<Transform>();
		return pushNewObject(env, t->clone());
	});
}

static napi_value w_Transform_inverse(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = args.checkSelf<Transform>();
		return pushNewObject(env, t->inverse());
	});
}

static napi_value w_Transform_apply(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = args.checkSelf<Transform>();
		Transform *other = args.checkObj<Transform>(0);
		t->apply(other);
		return args.thisValue();
	});
}

static napi_value w_Transform_isAffine2DTransform(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = args.checkSelf<Transform>();
		return Napi::Boolean::New(env, t->getMatrix().isAffine2DTransform());
	});
}

static napi_value w_Transform_getMatrix(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = args.checkSelf<Transform>();
		const float *elements = t->getMatrix().getElements();

		// Elements are stored column-major; expose them in row-major order.
		float out[16];
		for (int row = 0; row < 4; row++)
			for (int column = 0; column < 4; column++)
				out[row * 4 + column] = elements[column * 4 + row];

		return makeTuple(env, {
			Napi::Number::New(env, out[0]),  Napi::Number::New(env, out[1]),
			Napi::Number::New(env, out[2]),  Napi::Number::New(env, out[3]),
			Napi::Number::New(env, out[4]),  Napi::Number::New(env, out[5]),
			Napi::Number::New(env, out[6]),  Napi::Number::New(env, out[7]),
			Napi::Number::New(env, out[8]),  Napi::Number::New(env, out[9]),
			Napi::Number::New(env, out[10]), Napi::Number::New(env, out[11]),
			Napi::Number::New(env, out[12]), Napi::Number::New(env, out[13]),
			Napi::Number::New(env, out[14]), Napi::Number::New(env, out[15]),
		});
	});
}

static napi_value w_Transform_setMatrix(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = args.checkSelf<Transform>();

		bool columnmajor = false;
		size_t idx = 0;
		if (args[idx].IsString())
		{
			auto layout = checkEnum<Transform::MatrixLayout>(env, args[idx], Transform::getConstant, "matrix layout");
			columnmajor = (layout == Transform::MATRIX_COLUMN_MAJOR);
			idx++;
		}

		float elements[16] = {};

		if (args[idx].IsArray())
		{
			Napi::Array arr = args[idx].As<Napi::Array>();
			bool nested = arr.Length() > 0 && arr.Get(uint32_t(0)).IsArray();

			if (nested)
			{
				if (columnmajor)
				{
					for (int column = 0; column < 4; column++)
					{
						Napi::Value colVal = arr.Get(static_cast<uint32_t>(column));
						if (!colVal.IsArray())
							throw Napi::TypeError::New(env, "Invalid matrix table");
						Napi::Array columnArr = colVal.As<Napi::Array>();
						for (int row = 0; row < 4; row++)
							elements[column * 4 + row] = static_cast<float>(
								numberFromValue(env, columnArr.Get(static_cast<uint32_t>(row)), "matrix element"));
					}
				}
				else
				{
					for (int row = 0; row < 4; row++)
					{
						Napi::Value rowVal = arr.Get(static_cast<uint32_t>(row));
						if (!rowVal.IsArray())
							throw Napi::TypeError::New(env, "Invalid matrix table");
						Napi::Array rowArr = rowVal.As<Napi::Array>();
						for (int column = 0; column < 4; column++)
							elements[column * 4 + row] = static_cast<float>(
								numberFromValue(env, rowArr.Get(static_cast<uint32_t>(column)), "matrix element"));
					}
				}
			}
			else if (columnmajor)
			{
				for (int i = 0; i < 16; i++)
					elements[i] = static_cast<float>(
						numberFromValue(env, arr.Get(static_cast<uint32_t>(i)), "matrix element"));
			}
			else
			{
				for (int column = 0; column < 4; column++)
				{
					for (int row = 0; row < 4; row++)
					{
						elements[column * 4 + row] = static_cast<float>(
							numberFromValue(env, arr.Get(static_cast<uint32_t>(row * 4 + column)), "matrix element"));
					}
				}
			}
		}
		else if (columnmajor)
		{
			for (int i = 0; i < 16; i++)
				elements[i] = static_cast<float>(args.checkNumber(idx + static_cast<size_t>(i)));
		}
		else
		{
			for (int column = 0; column < 4; column++)
			{
				for (int row = 0; row < 4; row++)
				{
					elements[column * 4 + row] = static_cast<float>(
						args.checkNumber(idx + static_cast<size_t>(row * 4 + column)));
				}
			}
		}

		t->setMatrix(love::Matrix4(elements));
		return args.thisValue();
	});
}

static napi_value w_Transform_setTransformation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = args.checkSelf<Transform>();
		float x = static_cast<float>(args.optNumber(0, 0.0));
		float y = static_cast<float>(args.optNumber(1, 0.0));
		float a = static_cast<float>(args.optNumber(2, 0.0));
		float sx = static_cast<float>(args.optNumber(3, 1.0));
		float sy = static_cast<float>(args.optNumber(4, sx));
		float ox = static_cast<float>(args.optNumber(5, 0.0));
		float oy = static_cast<float>(args.optNumber(6, 0.0));
		float kx = static_cast<float>(args.optNumber(7, 0.0));
		float ky = static_cast<float>(args.optNumber(8, 0.0));
		t->setTransformation(x, y, a, sx, sy, ox, oy, kx, ky);
		return args.thisValue();
	});
}

static napi_value w_Transform_reset(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<Transform>()->reset();
		return args.thisValue();
	});
}

static napi_value w_Transform_translate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = args.checkSelf<Transform>();
		t->translate(static_cast<float>(args.checkNumber(0)), static_cast<float>(args.checkNumber(1)));
		return args.thisValue();
	});
}

static napi_value w_Transform_rotate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = args.checkSelf<Transform>();
		t->rotate(static_cast<float>(args.checkNumber(0)));
		return args.thisValue();
	});
}

static napi_value w_Transform_scale(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = args.checkSelf<Transform>();
		float sx = static_cast<float>(args.checkNumber(0));
		float sy = static_cast<float>(args.optNumber(1, sx));
		t->scale(sx, sy);
		return args.thisValue();
	});
}

static napi_value w_Transform_shear(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = args.checkSelf<Transform>();
		t->shear(static_cast<float>(args.checkNumber(0)), static_cast<float>(args.checkNumber(1)));
		return args.thisValue();
	});
}

static napi_value w_Transform_transformPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = args.checkSelf<Transform>();
		love::Vector2 p(static_cast<float>(args.checkNumber(0)), static_cast<float>(args.checkNumber(1)));
		p = t->transformPoint(p);
		return makeTuple(env, {
			Napi::Number::New(env, p.x),
			Napi::Number::New(env, p.y),
		});
	});
}

static napi_value w_Transform_inverseTransformPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = args.checkSelf<Transform>();
		love::Vector2 p(static_cast<float>(args.checkNumber(0)), static_cast<float>(args.checkNumber(1)));
		p = t->inverseTransformPoint(p);
		return makeTuple(env, {
			Napi::Number::New(env, p.x),
			Napi::Number::New(env, p.y),
		});
	});
}

// --- Math module functions ---

static napi_value w_newRandomGenerator(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RandomGenerator *rng = mathInstance()->newRandomGenerator();
		if (!args.isNoneOrNil(0))
		{
			RandomGenerator::Seed seed = readRandomSeed(args, 0);
			try
			{
				rng->setSeed(seed);
			}
			catch (...)
			{
				rng->release();
				throw;
			}
		}
		return pushNewObject(env, rng);
	});
}

static napi_value w_newBezierCurve(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<love::Vector2> points = readVertices(args, 0);
		return pushNewObject(env, mathInstance()->newBezierCurve(points));
	});
}

static napi_value w_newTransform(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Transform *t = nullptr;
		if (args.isNoneOrNil(0))
		{
			t = mathInstance()->newTransform();
		}
		else
		{
			float x = static_cast<float>(args.checkNumber(0));
			float y = static_cast<float>(args.checkNumber(1));
			float a = static_cast<float>(args.optNumber(2, 0.0));
			float sx = static_cast<float>(args.optNumber(3, 1.0));
			float sy = static_cast<float>(args.optNumber(4, sx));
			float ox = static_cast<float>(args.optNumber(5, 0.0));
			float oy = static_cast<float>(args.optNumber(6, 0.0));
			float kx = static_cast<float>(args.optNumber(7, 0.0));
			float ky = static_cast<float>(args.optNumber(8, 0.0));
			t = mathInstance()->newTransform(x, y, a, sx, sy, ox, oy, kx, ky);
		}
		return pushNewObject(env, t);
	});
}

static napi_value w_random(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, randomValue(mathInstance()->getRandomGenerator(), args));
	});
}

static napi_value w_randomNormal(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		double stddev = args.optNumber(0, 1.0);
		double mean = args.optNumber(1, 0.0);
		return Napi::Number::New(env, mathInstance()->getRandomGenerator()->randomNormal(stddev) + mean);
	});
}

static napi_value w_setRandomSeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		mathInstance()->getRandomGenerator()->setSeed(readRandomSeed(args, 0));
		return env.Undefined();
	});
}

static napi_value w_getRandomSeed(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		RandomGenerator::Seed s = mathInstance()->getRandomGenerator()->getSeed();
		return makeTuple(env, {
			Napi::Number::New(env, static_cast<double>(s.b32.low)),
			Napi::Number::New(env, static_cast<double>(s.b32.high)),
		});
	});
}

static napi_value w_setRandomState(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		mathInstance()->getRandomGenerator()->setState(args.checkString(0));
		return env.Undefined();
	});
}

static napi_value w_getRandomState(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::String::New(env, mathInstance()->getRandomGenerator()->getState());
	});
}

static napi_value w_noise(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int nargs = static_cast<int>(std::min<size_t>(std::max<size_t>(args.length(), 1), 4));
		float values[4] = {};
		for (int i = 0; i < nargs; i++)
			values[i] = static_cast<float>(args.checkNumber(static_cast<size_t>(i)));

		float val = 0.0f;
		switch (nargs)
		{
		case 1: val = love::math::noise1(values[0]); break;
		case 2: val = love::math::noise2(values[0], values[1]); break;
		case 3: val = love::math::noise3(values[0], values[1], values[2]); break;
		case 4: val = love::math::noise4(values[0], values[1], values[2], values[3]); break;
		}
		return Napi::Number::New(env, val);
	});
}

static napi_value w_triangulate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<love::Vector2> vertices = readVertices(args, 0);
		if (vertices.size() < 3)
			throw love::Exception("Need at least 3 vertices to triangulate");

		std::vector<Triangle> triangles = love::math::triangulate(vertices);
		Napi::Array result = Napi::Array::New(env, triangles.size());
		for (size_t i = 0; i < triangles.size(); i++)
		{
			const Triangle &tri = triangles[i];
			result.Set(static_cast<uint32_t>(i), makeTuple(env, {
				Napi::Number::New(env, tri.a.x),
				Napi::Number::New(env, tri.a.y),
				Napi::Number::New(env, tri.b.x),
				Napi::Number::New(env, tri.b.y),
				Napi::Number::New(env, tri.c.x),
				Napi::Number::New(env, tri.c.y),
			}));
		}
		return result;
	});
}

static napi_value w_isConvex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<love::Vector2> vertices = readVertices(args, 0);
		return Napi::Boolean::New(env, love::math::isConvex(vertices));
	});
}

static int getGammaArgs(Napi::Env env, const Args &args, float color[4])
{
	int numcomponents = 0;

	if (args[0].IsArray())
	{
		Napi::Array arr = args[0].As<Napi::Array>();
		uint32_t n = arr.Length();
		for (uint32_t i = 0; i < n && i < 4; i++)
		{
			color[i] = static_cast<float>(clamp01(numberFromValue(env, arr.Get(i), "color component")));
			numcomponents++;
		}
	}
	else
	{
		size_t n = args.length();
		for (size_t i = 0; i < n && i < 4; i++)
		{
			color[i] = static_cast<float>(clamp01(args.checkNumber(i)));
			numcomponents++;
		}
	}

	if (numcomponents == 0)
		args.checkNumber(0);

	return numcomponents;
}

static napi_value componentsToJS(Napi::Env env, const float color[4], int count)
{
	switch (count)
	{
	case 1:
		return Napi::Number::New(env, color[0]);
	case 2:
		return makeTuple(env, {
			Napi::Number::New(env, color[0]),
			Napi::Number::New(env, color[1]),
		});
	case 3:
		return makeTuple(env, {
			Napi::Number::New(env, color[0]),
			Napi::Number::New(env, color[1]),
			Napi::Number::New(env, color[2]),
		});
	case 4:
	default:
		return makeTuple(env, {
			Napi::Number::New(env, color[0]),
			Napi::Number::New(env, color[1]),
			Napi::Number::New(env, color[2]),
			Napi::Number::New(env, color[3]),
		});
	}
}

static napi_value w_gammaToLinear(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float color[4] = {};
		int count = getGammaArgs(env, args, color);
		for (int i = 0; i < count; i++)
			if (i < 3)
				color[i] = love::math::gammaToLinear(color[i]);
		return componentsToJS(env, color, count);
	});
}

static napi_value w_linearToGamma(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float color[4] = {};
		int count = getGammaArgs(env, args, color);
		for (int i = 0; i < count; i++)
			if (i < 3)
				color[i] = love::math::linearToGamma(color[i]);
		return componentsToJS(env, color, count);
	});
}

struct ColorByteArgs
{
	double r = 0.0, g = 0.0, b = 0.0;
	bool hasAlpha = false;
	double a = 1.0;
};

static ColorByteArgs readColorByteArgs(Napi::Env env, const Args &args)
{
	ColorByteArgs out;
	Napi::Value rv, gv, bv, av;
	if (args[0].IsArray())
	{
		Napi::Array arr = args[0].As<Napi::Array>();
		rv = arr.Get(uint32_t(0));
		gv = arr.Get(uint32_t(1));
		bv = arr.Get(uint32_t(2));
		if (arr.Length() > 3)
			av = arr.Get(uint32_t(3));
	}
	else
	{
		rv = args[0];
		gv = args[1];
		bv = args[2];
		av = args[3];
	}

	out.r = numberFromValue(env, rv, "red");
	out.g = numberFromValue(env, gv, "green");
	out.b = numberFromValue(env, bv, "blue");
	if (!av.IsUndefined() && !av.IsNull())
	{
		out.a = numberFromValue(env, av, "alpha");
		out.hasAlpha = true;
	}
	return out;
}

static napi_value colorComponentsToJS(Napi::Env env, double r, double g, double b, const ColorByteArgs &c, double a)
{
	if (c.hasAlpha)
	{
		return makeTuple(env, {
			Napi::Number::New(env, r),
			Napi::Number::New(env, g),
			Napi::Number::New(env, b),
			Napi::Number::New(env, a),
		});
	}
	return makeTuple(env, {
		Napi::Number::New(env, r),
		Napi::Number::New(env, g),
		Napi::Number::New(env, b),
	});
}

static napi_value w_colorToBytes(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ColorByteArgs c = readColorByteArgs(env, args);
		double r = std::floor(clamp01(c.r) * 255.0 + 0.5);
		double g = std::floor(clamp01(c.g) * 255.0 + 0.5);
		double b = std::floor(clamp01(c.b) * 255.0 + 0.5);
		double a = std::floor(clamp01(c.a) * 255.0 + 0.5);
		return colorComponentsToJS(env, r, g, b, c, a);
	});
}

static napi_value w_colorFromBytes(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ColorByteArgs c = readColorByteArgs(env, args);
		double r = clamp01(std::floor(c.r + 0.5) / 255.0);
		double g = clamp01(std::floor(c.g + 0.5) / 255.0);
		double b = clamp01(std::floor(c.b + 0.5) / 255.0);
		double a = clamp01(std::floor(c.a + 0.5) / 255.0);
		return colorComponentsToJS(env, r, g, b, c, a);
	});
}

Napi::Object openMath(Napi::Env env)
{
	Math *inst = mathInstance();
	if (inst == nullptr)
		inst = new Math();

	registerType(env, &RandomGenerator::type, &love::Object::type, {
		{ "random", w_RandomGenerator_random },
		{ "randomNormal", w_RandomGenerator_randomNormal },
		{ "setSeed", w_RandomGenerator_setSeed },
		{ "getSeed", w_RandomGenerator_getSeed },
		{ "setState", w_RandomGenerator_setState },
		{ "getState", w_RandomGenerator_getState },
	});

	registerType(env, &BezierCurve::type, &love::Object::type, {
		{ "getDegree", w_BezierCurve_getDegree },
		{ "getDerivative", w_BezierCurve_getDerivative },
		{ "getControlPoint", w_BezierCurve_getControlPoint },
		{ "setControlPoint", w_BezierCurve_setControlPoint },
		{ "insertControlPoint", w_BezierCurve_insertControlPoint },
		{ "removeControlPoint", w_BezierCurve_removeControlPoint },
		{ "getControlPointCount", w_BezierCurve_getControlPointCount },
		{ "translate", w_BezierCurve_translate },
		{ "rotate", w_BezierCurve_rotate },
		{ "scale", w_BezierCurve_scale },
		{ "evaluate", w_BezierCurve_evaluate },
		{ "getSegment", w_BezierCurve_getSegment },
		{ "render", w_BezierCurve_render },
		{ "renderSegment", w_BezierCurve_renderSegment },
	});

	registerType(env, &Transform::type, &love::Object::type, {
		{ "clone", w_Transform_clone },
		{ "inverse", w_Transform_inverse },
		{ "apply", w_Transform_apply },
		{ "isAffine2DTransform", w_Transform_isAffine2DTransform },
		{ "getMatrix", w_Transform_getMatrix },
		{ "setMatrix", w_Transform_setMatrix },
		{ "setTransformation", w_Transform_setTransformation },
		{ "reset", w_Transform_reset },
		{ "translate", w_Transform_translate },
		{ "rotate", w_Transform_rotate },
		{ "scale", w_Transform_scale },
		{ "shear", w_Transform_shear },
		{ "transformPoint", w_Transform_transformPoint },
		{ "inverseTransformPoint", w_Transform_inverseTransformPoint },
	});

	return registerModule(env, inst, "math", {
		{ "newRandomGenerator", w_newRandomGenerator },
		{ "newBezierCurve", w_newBezierCurve },
		{ "newTransform", w_newTransform },
		{ "random", w_random },
		{ "randomNormal", w_randomNormal },
		{ "setRandomSeed", w_setRandomSeed },
		{ "getRandomSeed", w_getRandomSeed },
		{ "setRandomState", w_setRandomState },
		{ "getRandomState", w_getRandomState },
		{ "noise", w_noise },
		{ "triangulate", w_triangulate },
		{ "isConvex", w_isConvex },
		{ "gammaToLinear", w_gammaToLinear },
		{ "linearToGamma", w_linearToGamma },
		{ "colorToBytes", w_colorToBytes },
		{ "colorFromBytes", w_colorFromBytes },
	});
}

} // namespace lovejs
