/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "physics_internal.h"

#include <vector>

namespace lovejs
{

using namespace love::physics::box2d;

namespace
{

static Shape *checkShape(const Args &args)
{
	return args.checkSelf<Shape>();
}

static napi_value w_Shape_getType(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const char *type = nullptr;
		if (!Shape::getConstant(checkShape(args)->getType(), type))
			throw love::Exception("Unknown shape type.");
		return Napi::String::New(env, type);
	});
}

static napi_value w_Shape_getRadius(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkShape(args)->getRadius());
	});
}

static napi_value w_Shape_getChildCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkShape(args)->getChildCount());
	});
}

static napi_value w_Shape_testPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Shape *t = checkShape(args);
		float x = static_cast<float>(args.checkNumber(0));
		float y = static_cast<float>(args.checkNumber(1));
		float r = static_cast<float>(args.checkNumber(2));
		float px = static_cast<float>(args.checkNumber(3));
		float py = static_cast<float>(args.checkNumber(4));
		return Napi::Boolean::New(env, t->testPoint(x, y, r, px, py));
	});
}

static napi_value w_Shape_rayCast(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Shape *t = checkShape(args);
		float p1x = static_cast<float>(args.checkNumber(0));
		float p1y = static_cast<float>(args.checkNumber(1));
		float p2x = static_cast<float>(args.checkNumber(2));
		float p2y = static_cast<float>(args.checkNumber(3));
		float maxFraction = static_cast<float>(args.checkNumber(4));
		float x = static_cast<float>(args.checkNumber(5));
		float y = static_cast<float>(args.checkNumber(6));
		float r = static_cast<float>(args.checkNumber(7));
		int childIndex = args.optInt(8, 1) - 1;
		float nx = 0.0f, ny = 0.0f, fraction = 0.0f;
		if (!t->rayCast(p1x, p1y, p2x, p2y, maxFraction, x, y, r, childIndex, nx, ny, fraction))
			return env.Null();
		return makeTuple(env, {
			Napi::Number::New(env, nx),
			Napi::Number::New(env, ny),
			Napi::Number::New(env, fraction),
		});
	});
}

static napi_value w_Shape_computeAABB(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Shape *t = checkShape(args);
		float x = static_cast<float>(args.checkNumber(0));
		float y = static_cast<float>(args.checkNumber(1));
		float r = static_cast<float>(args.checkNumber(2));
		int childIndex = args.optInt(3, 1) - 1;
		float lx = 0.0f, ly = 0.0f, ux = 0.0f, uy = 0.0f;
		t->computeAABB(x, y, r, childIndex, lx, ly, ux, uy);
		return makeTuple(env, {
			Napi::Number::New(env, lx),
			Napi::Number::New(env, ly),
			Napi::Number::New(env, ux),
			Napi::Number::New(env, uy),
		});
	});
}

static napi_value w_Shape_computeMass(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Shape *t = checkShape(args);
		float density = static_cast<float>(args.checkNumber(0));
		float cx = 0.0f, cy = 0.0f, mass = 0.0f, inertia = 0.0f;
		t->computeMass(density, cx, cy, mass, inertia);
		return makeTuple(env, {
			Napi::Number::New(env, cx),
			Napi::Number::New(env, cy),
			Napi::Number::New(env, mass),
			Napi::Number::New(env, inertia),
		});
	});
}

// --- CircleShape ---

static napi_value w_CircleShape_getRadius(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<CircleShape>()->getRadius());
	});
}

static napi_value w_CircleShape_setRadius(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		CircleShape *t = args.checkSelf<CircleShape>();
		t->setRadius(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_CircleShape_getPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		CircleShape *t = args.checkSelf<CircleShape>();
		float x = 0.0f;
		float y = 0.0f;
		t->getPoint(x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_CircleShape_setPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		CircleShape *t = args.checkSelf<CircleShape>();
		t->setPoint(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

// --- PolygonShape ---

static napi_value w_PolygonShape_getPoints(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PolygonShape *t = args.checkSelf<PolygonShape>();
		std::vector<b2Vec2> points = t->getPoints();
		Napi::Array arr = Napi::Array::New(env, points.size() * 2);
		uint32_t idx = 0;
		for (const b2Vec2 &p : points)
		{
			arr.Set(idx++, Napi::Number::New(env, p.x));
			arr.Set(idx++, Napi::Number::New(env, p.y));
		}
		return arr;
	});
}

static napi_value w_PolygonShape_validate(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<PolygonShape>()->validate());
	});
}

// --- EdgeShape ---

static napi_value w_EdgeShape_setNextVertex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		EdgeShape *t = args.checkSelf<EdgeShape>();
		if (args.isNoneOrNil(0))
			t->setNextVertex();
		else
			t->setNextVertex(
				static_cast<float>(args.checkNumber(0)),
				static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

static napi_value w_EdgeShape_setPreviousVertex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		EdgeShape *t = args.checkSelf<EdgeShape>();
		if (args.isNoneOrNil(0))
			t->setPreviousVertex();
		else
			t->setPreviousVertex(
				static_cast<float>(args.checkNumber(0)),
				static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

static napi_value w_EdgeShape_getNextVertex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		EdgeShape *t = args.checkSelf<EdgeShape>();
		float x = 0.0f;
		float y = 0.0f;
		if (!t->getNextVertex(x, y))
			return env.Null();
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_EdgeShape_getPreviousVertex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		EdgeShape *t = args.checkSelf<EdgeShape>();
		float x = 0.0f;
		float y = 0.0f;
		if (!t->getPreviousVertex(x, y))
			return env.Null();
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_EdgeShape_getPoints(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		EdgeShape *t = args.checkSelf<EdgeShape>();
		float x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
		t->getPoints(x1, y1, x2, y2);
		return makeTuple(env, {
			Napi::Number::New(env, x1),
			Napi::Number::New(env, y1),
			Napi::Number::New(env, x2),
			Napi::Number::New(env, y2),
		});
	});
}

// --- ChainShape ---

static napi_value w_ChainShape_setNextVertex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ChainShape *t = args.checkSelf<ChainShape>();
		if (args.isNoneOrNil(0))
			t->setNextVertex();
		else
			t->setNextVertex(
				static_cast<float>(args.checkNumber(0)),
				static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

static napi_value w_ChainShape_setPreviousVertex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ChainShape *t = args.checkSelf<ChainShape>();
		if (args.isNoneOrNil(0))
			t->setPreviousVertex();
		else
			t->setPreviousVertex(
				static_cast<float>(args.checkNumber(0)),
				static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

static napi_value w_ChainShape_getNextVertex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ChainShape *t = args.checkSelf<ChainShape>();
		float x = 0.0f;
		float y = 0.0f;
		if (!t->getNextVertex(x, y))
			return env.Null();
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_ChainShape_getPreviousVertex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ChainShape *t = args.checkSelf<ChainShape>();
		float x = 0.0f;
		float y = 0.0f;
		if (!t->getPreviousVertex(x, y))
			return env.Null();
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_ChainShape_getChildEdge(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ChainShape *t = args.checkSelf<ChainShape>();
		int index = args.checkInt(0) - 1;
		EdgeShape *edge = t->getChildEdge(index);
		return pushNewObject(env, edge);
	});
}

static napi_value w_ChainShape_getVertexCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<ChainShape>()->getVertexCount());
	});
}

static napi_value w_ChainShape_getPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ChainShape *t = args.checkSelf<ChainShape>();
		int index = args.checkInt(0) - 1;
		b2Vec2 v = t->getPoint(index);
		return makeTuple(env, {
			Napi::Number::New(env, v.x),
			Napi::Number::New(env, v.y),
		});
	});
}

static napi_value w_ChainShape_getPoints(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ChainShape *t = args.checkSelf<ChainShape>();
		const b2Vec2 *verts = t->getPoints();
		int count = t->getVertexCount();
		Napi::Array arr = Napi::Array::New(env, static_cast<size_t>(count) * 2);
		uint32_t idx = 0;
		for (int i = 0; i < count; i++)
		{
			b2Vec2 v = Physics::scaleUp(verts[i]);
			arr.Set(idx++, Napi::Number::New(env, v.x));
			arr.Set(idx++, Napi::Number::New(env, v.y));
		}
		return arr;
	});
}

} // namespace

void registerPhysicsShapeTypes(Napi::Env env)
{
	registerType(env, &Shape::type, &love::Object::type, {
		{ "getType", w_Shape_getType },
		{ "getRadius", w_Shape_getRadius },
		{ "getChildCount", w_Shape_getChildCount },
		{ "testPoint", w_Shape_testPoint },
		{ "rayCast", w_Shape_rayCast },
		{ "computeAABB", w_Shape_computeAABB },
		{ "computeMass", w_Shape_computeMass },
	});

	registerType(env, &CircleShape::type, &Shape::type, {
		{ "getRadius", w_CircleShape_getRadius },
		{ "setRadius", w_CircleShape_setRadius },
		{ "getPoint", w_CircleShape_getPoint },
		{ "setPoint", w_CircleShape_setPoint },
	});

	registerType(env, &PolygonShape::type, &Shape::type, {
		{ "getPoints", w_PolygonShape_getPoints },
		{ "validate", w_PolygonShape_validate },
	});

	registerType(env, &EdgeShape::type, &Shape::type, {
		{ "setNextVertex", w_EdgeShape_setNextVertex },
		{ "setPreviousVertex", w_EdgeShape_setPreviousVertex },
		{ "getNextVertex", w_EdgeShape_getNextVertex },
		{ "getPreviousVertex", w_EdgeShape_getPreviousVertex },
		{ "getPoints", w_EdgeShape_getPoints },
	});

	registerType(env, &ChainShape::type, &Shape::type, {
		{ "setNextVertex", w_ChainShape_setNextVertex },
		{ "setPreviousVertex", w_ChainShape_setPreviousVertex },
		{ "getNextVertex", w_ChainShape_getNextVertex },
		{ "getPreviousVertex", w_ChainShape_getPreviousVertex },
		{ "getChildEdge", w_ChainShape_getChildEdge },
		{ "getVertexCount", w_ChainShape_getVertexCount },
		{ "getPoint", w_ChainShape_getPoint },
		{ "getPoints", w_ChainShape_getPoints },
	});
}

} // namespace lovejs
