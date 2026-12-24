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

std::vector<b2Vec2> readVertices(const Napi::Env &env, const Args &args, size_t startIdx)
{
	std::vector<b2Vec2> points;

	if (args[startIdx].IsArray())
	{
		Napi::Array arr = args[startIdx].As<Napi::Array>();
		uint32_t len = arr.Length();

		if (len > 0 && arr.Get(uint32_t(0)).IsArray())
		{
			points.reserve(len);
			for (uint32_t i = 0; i < len; i++)
			{
				Napi::Value item = arr.Get(i);
				if (!item.IsArray())
					throw Napi::TypeError::New(env, "Expected vertex array");
				Napi::Array pair = item.As<Napi::Array>();
				Napi::Value xv = pair.Get(uint32_t(0));
				Napi::Value yv = pair.Get(uint32_t(1));
				if (!xv.IsNumber() || !yv.IsNumber())
					throw Napi::TypeError::New(env, "Expected number for vertex component");
				points.emplace_back(
					xv.As<Napi::Number>().FloatValue(),
					yv.As<Napi::Number>().FloatValue());
			}
		}
		else
		{
			if (len % 2 != 0)
				throw love::Exception("Number of vertex components must be a multiple of two.");
			points.reserve(len / 2);
			for (uint32_t i = 0; i < len; i += 2)
			{
				Napi::Value xv = arr.Get(i);
				Napi::Value yv = arr.Get(i + 1);
				if (!xv.IsNumber() || !yv.IsNumber())
					throw Napi::TypeError::New(env, "Expected number for vertex component");
				points.emplace_back(
					xv.As<Napi::Number>().FloatValue(),
					yv.As<Napi::Number>().FloatValue());
			}
		}
	}
	else
	{
		size_t count = args.length() > startIdx ? args.length() - startIdx : 0;
		if (count % 2 != 0)
			throw love::Exception("Number of vertex components must be a multiple of two.");
		points.reserve(count / 2);
		for (size_t i = startIdx; i < args.length(); i += 2)
		{
			float x = static_cast<float>(args.checkNumber(i));
			float y = static_cast<float>(args.checkNumber(i + 1));
			points.emplace_back(x, y);
		}
	}

	return points;
}

Joint *checkJointArg(const Args &args, size_t idx)
{
	Joint *j = args.checkObj<Joint>(idx);
	if (!j->isValid())
		throw love::Exception("Attempt to use destroyed joint.");
	return j;
}

} // namespace

// --- love.physics module functions ---

static napi_value w_newWorld(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float gx = static_cast<float>(args.optNumber(0, 0.0));
		float gy = static_cast<float>(args.optNumber(1, 0.0));
		bool sleep = args.optBool(2, true);
		World *w = physicsInstance()->newWorld(gx, gy, sleep);
		return pushNewObject(env, w);
	});
}

static napi_value w_newBody(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *world = args.checkObj<World>(0);
		float x = static_cast<float>(args.optNumber(1, 0.0));
		float y = static_cast<float>(args.optNumber(2, 0.0));

		Body::Type btype = Body::BODY_STATIC;
		if (!args.isNoneOrNil(3))
			btype = checkEnum<Body::Type>(env, args[3], Body::getConstant, "Body type");

		Body *body = physicsInstance()->newBody(world, x, y, btype);
		return pushNewObject(env, body);
	});
}

static napi_value w_newFixture(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *body = args.checkObj<Body>(0);
		Shape *shape = args.checkObj<Shape>(1);
		float density = static_cast<float>(args.optNumber(2, 1.0));
		Fixture *fixture = physicsInstance()->newFixture(body, shape, density);
		return pushNewObject(env, fixture);
	});
}

static napi_value w_newCircleShape(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		size_t top = args.length();
		CircleShape *shape = nullptr;

		if (top == 1)
		{
			float radius = static_cast<float>(args.checkNumber(0));
			shape = physicsInstance()->newCircleShape(radius);
		}
		else if (top == 3)
		{
			float x = static_cast<float>(args.checkNumber(0));
			float y = static_cast<float>(args.checkNumber(1));
			float radius = static_cast<float>(args.checkNumber(2));
			shape = physicsInstance()->newCircleShape(x, y, radius);
		}
		else
		{
			throw love::Exception("Incorrect number of parameters");
		}

		return pushNewObject(env, shape);
	});
}

static napi_value w_newRectangleShape(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		size_t top = args.length();
		PolygonShape *shape = nullptr;

		if (top == 2)
		{
			float w = static_cast<float>(args.checkNumber(0));
			float h = static_cast<float>(args.checkNumber(1));
			shape = physicsInstance()->newRectangleShape(w, h);
		}
		else if (top == 4 || top == 5)
		{
			float x = static_cast<float>(args.checkNumber(0));
			float y = static_cast<float>(args.checkNumber(1));
			float w = static_cast<float>(args.checkNumber(2));
			float h = static_cast<float>(args.checkNumber(3));
			float angle = static_cast<float>(args.optNumber(4, 0.0));
			shape = physicsInstance()->newRectangleShape(x, y, w, h, angle);
		}
		else
		{
			throw love::Exception("Incorrect number of parameters");
		}

		return pushNewObject(env, shape);
	});
}

static napi_value w_newEdgeShape(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float x1 = static_cast<float>(args.checkNumber(0));
		float y1 = static_cast<float>(args.checkNumber(1));
		float x2 = static_cast<float>(args.checkNumber(2));
		float y2 = static_cast<float>(args.checkNumber(3));
		EdgeShape *shape = physicsInstance()->newEdgeShape(x1, y1, x2, y2);
		return pushNewObject(env, shape);
	});
}

static napi_value w_newPolygonShape(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::vector<b2Vec2> points = readVertices(env, args, 0);
		PolygonShape *shape = physicsInstance()->newPolygonShape(points);
		return pushNewObject(env, shape);
	});
}

static napi_value w_newChainShape(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		bool loop = args.checkBool(0);
		std::vector<b2Vec2> points = readVertices(env, args, 1);
		ChainShape *shape = physicsInstance()->newChainShape(loop, points);
		return pushNewObject(env, shape);
	});
}

static napi_value w_newDistanceJoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *body1 = args.checkObj<Body>(0);
		Body *body2 = args.checkObj<Body>(1);
		float x1 = static_cast<float>(args.checkNumber(2));
		float y1 = static_cast<float>(args.checkNumber(3));
		float x2 = static_cast<float>(args.checkNumber(4));
		float y2 = static_cast<float>(args.checkNumber(5));
		bool collideConnected = args.optBool(6, false);
		DistanceJoint *j = physicsInstance()->newDistanceJoint(body1, body2, x1, y1, x2, y2, collideConnected);
		return pushNewObject(env, j);
	});
}

static napi_value w_newMouseJoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *body = args.checkObj<Body>(0);
		float x = static_cast<float>(args.checkNumber(1));
		float y = static_cast<float>(args.checkNumber(2));
		MouseJoint *j = physicsInstance()->newMouseJoint(body, x, y);
		return pushNewObject(env, j);
	});
}

static napi_value w_newRevoluteJoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *body1 = args.checkObj<Body>(0);
		Body *body2 = args.checkObj<Body>(1);
		float xA = static_cast<float>(args.checkNumber(2));
		float yA = static_cast<float>(args.checkNumber(3));
		float xB, yB;
		bool collideConnected;
		size_t top = args.length();

		if (top >= 6)
		{
			xB = static_cast<float>(args.checkNumber(4));
			yB = static_cast<float>(args.checkNumber(5));
			collideConnected = args.optBool(6, false);
		}
		else
		{
			xB = xA;
			yB = yA;
			collideConnected = args.optBool(4, false);
		}

		RevoluteJoint *j = nullptr;
		if (top >= 8)
		{
			float referenceAngle = static_cast<float>(args.checkNumber(7));
			j = physicsInstance()->newRevoluteJoint(body1, body2, xA, yA, xB, yB, collideConnected, referenceAngle);
		}
		else
		{
			j = physicsInstance()->newRevoluteJoint(body1, body2, xA, yA, xB, yB, collideConnected);
		}
		return pushNewObject(env, j);
	});
}

static napi_value w_newPrismaticJoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *body1 = args.checkObj<Body>(0);
		Body *body2 = args.checkObj<Body>(1);
		float xA = static_cast<float>(args.checkNumber(2));
		float yA = static_cast<float>(args.checkNumber(3));
		float xB, yB, ax, ay;
		bool collideConnected;
		size_t top = args.length();

		if (top >= 8)
		{
			xB = static_cast<float>(args.checkNumber(4));
			yB = static_cast<float>(args.checkNumber(5));
			ax = static_cast<float>(args.checkNumber(6));
			ay = static_cast<float>(args.checkNumber(7));
			collideConnected = args.optBool(8, false);
		}
		else
		{
			xB = xA;
			yB = yA;
			ax = static_cast<float>(args.checkNumber(4));
			ay = static_cast<float>(args.checkNumber(5));
			collideConnected = args.optBool(6, false);
		}

		PrismaticJoint *j = nullptr;
		if (top >= 10)
		{
			float referenceAngle = static_cast<float>(args.checkNumber(9));
			j = physicsInstance()->newPrismaticJoint(body1, body2, xA, yA, xB, yB, ax, ay, collideConnected, referenceAngle);
		}
		else
		{
			j = physicsInstance()->newPrismaticJoint(body1, body2, xA, yA, xB, yB, ax, ay, collideConnected);
		}
		return pushNewObject(env, j);
	});
}

static napi_value w_newPulleyJoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *body1 = args.checkObj<Body>(0);
		Body *body2 = args.checkObj<Body>(1);
		float gx1 = static_cast<float>(args.checkNumber(2));
		float gy1 = static_cast<float>(args.checkNumber(3));
		float gx2 = static_cast<float>(args.checkNumber(4));
		float gy2 = static_cast<float>(args.checkNumber(5));
		float x1 = static_cast<float>(args.checkNumber(6));
		float y1 = static_cast<float>(args.checkNumber(7));
		float x2 = static_cast<float>(args.checkNumber(8));
		float y2 = static_cast<float>(args.checkNumber(9));
		float ratio = static_cast<float>(args.optNumber(10, 1.0));
		bool collideConnected = args.optBool(11, true);
		PulleyJoint *j = physicsInstance()->newPulleyJoint(
			body1, body2,
			b2Vec2(gx1, gy1), b2Vec2(gx2, gy2),
			b2Vec2(x1, y1), b2Vec2(x2, y2),
			ratio, collideConnected);
		return pushNewObject(env, j);
	});
}

static napi_value w_newGearJoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joint *joint1 = checkJointArg(args, 0);
		Joint *joint2 = checkJointArg(args, 1);
		float ratio = static_cast<float>(args.optNumber(2, 1.0));
		bool collideConnected = args.optBool(3, false);
		GearJoint *j = physicsInstance()->newGearJoint(joint1, joint2, ratio, collideConnected);
		return pushNewObject(env, j);
	});
}

static napi_value w_newFrictionJoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *body1 = args.checkObj<Body>(0);
		Body *body2 = args.checkObj<Body>(1);
		float xA = static_cast<float>(args.checkNumber(2));
		float yA = static_cast<float>(args.checkNumber(3));
		float xB, yB;
		bool collideConnected;
		size_t top = args.length();

		if (top >= 6)
		{
			xB = static_cast<float>(args.checkNumber(4));
			yB = static_cast<float>(args.checkNumber(5));
			collideConnected = args.optBool(6, false);
		}
		else
		{
			xB = xA;
			yB = yA;
			collideConnected = args.optBool(4, false);
		}

		FrictionJoint *j = physicsInstance()->newFrictionJoint(body1, body2, xA, yA, xB, yB, collideConnected);
		return pushNewObject(env, j);
	});
}

static napi_value w_newWeldJoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *body1 = args.checkObj<Body>(0);
		Body *body2 = args.checkObj<Body>(1);
		float xA = static_cast<float>(args.checkNumber(2));
		float yA = static_cast<float>(args.checkNumber(3));
		float xB, yB;
		bool collideConnected;
		size_t top = args.length();

		if (top >= 6)
		{
			xB = static_cast<float>(args.checkNumber(4));
			yB = static_cast<float>(args.checkNumber(5));
			collideConnected = args.optBool(6, false);
		}
		else
		{
			xB = xA;
			yB = yA;
			collideConnected = args.optBool(4, false);
		}

		WeldJoint *j = nullptr;
		if (top >= 8)
		{
			float referenceAngle = static_cast<float>(args.checkNumber(7));
			j = physicsInstance()->newWeldJoint(body1, body2, xA, yA, xB, yB, collideConnected, referenceAngle);
		}
		else
		{
			j = physicsInstance()->newWeldJoint(body1, body2, xA, yA, xB, yB, collideConnected);
		}
		return pushNewObject(env, j);
	});
}

static napi_value w_newWheelJoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *body1 = args.checkObj<Body>(0);
		Body *body2 = args.checkObj<Body>(1);
		float xA = static_cast<float>(args.checkNumber(2));
		float yA = static_cast<float>(args.checkNumber(3));
		float xB, yB, ax, ay;
		bool collideConnected;
		size_t top = args.length();

		if (top >= 8)
		{
			xB = static_cast<float>(args.checkNumber(4));
			yB = static_cast<float>(args.checkNumber(5));
			ax = static_cast<float>(args.checkNumber(6));
			ay = static_cast<float>(args.checkNumber(7));
			collideConnected = args.optBool(8, false);
		}
		else
		{
			xB = xA;
			yB = yA;
			ax = static_cast<float>(args.checkNumber(4));
			ay = static_cast<float>(args.checkNumber(5));
			collideConnected = args.optBool(6, false);
		}

		WheelJoint *j = physicsInstance()->newWheelJoint(body1, body2, xA, yA, xB, yB, ax, ay, collideConnected);
		return pushNewObject(env, j);
	});
}

static napi_value w_newRopeJoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *body1 = args.checkObj<Body>(0);
		Body *body2 = args.checkObj<Body>(1);
		float x1 = static_cast<float>(args.checkNumber(2));
		float y1 = static_cast<float>(args.checkNumber(3));
		float x2 = static_cast<float>(args.checkNumber(4));
		float y2 = static_cast<float>(args.checkNumber(5));
		float maxLength = static_cast<float>(args.checkNumber(6));
		bool collideConnected = args.optBool(7, false);
		RopeJoint *j = physicsInstance()->newRopeJoint(body1, body2, x1, y1, x2, y2, maxLength, collideConnected);
		return pushNewObject(env, j);
	});
}

static napi_value w_newMotorJoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *body1 = args.checkObj<Body>(0);
		Body *body2 = args.checkObj<Body>(1);
		MotorJoint *j = nullptr;

		if (!args.isNoneOrNil(2))
		{
			float correctionFactor = static_cast<float>(args.checkNumber(2));
			bool collideConnected = args.optBool(3, false);
			j = physicsInstance()->newMotorJoint(body1, body2, correctionFactor, collideConnected);
		}
		else
		{
			j = physicsInstance()->newMotorJoint(body1, body2);
		}

		return pushNewObject(env, j);
	});
}

static napi_value w_getDistance(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *fixtureA = args.checkObj<Fixture>(0);
		Fixture *fixtureB = args.checkObj<Fixture>(1);
		float distance = 0.0f, x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
		physicsInstance()->getDistance(fixtureA, fixtureB, distance, x1, y1, x2, y2);
		return makeTuple(env, {
			Napi::Number::New(env, distance),
			Napi::Number::New(env, x1),
			Napi::Number::New(env, y1),
			Napi::Number::New(env, x2),
			Napi::Number::New(env, y2),
		});
	});
}

static napi_value w_setMeter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		float scale = static_cast<float>(args.checkNumber(0));
		Physics::setMeter(scale);
		return env.Undefined();
	});
}

static napi_value w_getMeter(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Number::New(env, static_cast<int>(Physics::getMeter()));
	});
}

Napi::Object openPhysics(Napi::Env env)
{
	Physics *inst = physicsInstance();
	if (inst == nullptr)
		inst = new Physics();

	registerPhysicsCoreTypes(env);
	registerPhysicsShapeTypes(env);
	registerPhysicsJointTypes(env);

	return registerModule(env, inst, "physics", {
		{ "newWorld", w_newWorld },
		{ "newBody", w_newBody },
		{ "newFixture", w_newFixture },
		{ "newCircleShape", w_newCircleShape },
		{ "newRectangleShape", w_newRectangleShape },
		{ "newEdgeShape", w_newEdgeShape },
		{ "newPolygonShape", w_newPolygonShape },
		{ "newChainShape", w_newChainShape },
		{ "newDistanceJoint", w_newDistanceJoint },
		{ "newMouseJoint", w_newMouseJoint },
		{ "newRevoluteJoint", w_newRevoluteJoint },
		{ "newPrismaticJoint", w_newPrismaticJoint },
		{ "newPulleyJoint", w_newPulleyJoint },
		{ "newGearJoint", w_newGearJoint },
		{ "newFrictionJoint", w_newFrictionJoint },
		{ "newWeldJoint", w_newWeldJoint },
		{ "newWheelJoint", w_newWheelJoint },
		{ "newRopeJoint", w_newRopeJoint },
		{ "newMotorJoint", w_newMotorJoint },
		{ "getDistance", w_getDistance },
		{ "setMeter", w_setMeter },
		{ "getMeter", w_getMeter },
	});
}

} // namespace lovejs
