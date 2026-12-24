/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "physics_internal.h"

#include <bitset>
#include <string>
#include <vector>

namespace lovejs
{

using namespace love::physics::box2d;
using love::uint16;

namespace
{

template <typename EnumT>
static EnumT optEnum(
	Napi::Env env,
	Napi::Value val,
	bool (*getConst)(const char *, EnumT &),
	EnumT def,
	const char *enumName)
{
	if (val.IsUndefined() || val.IsNull())
		return def;
	return checkEnum<EnumT>(env, val, getConst, enumName);
}

static World *checkWorld(const Args &args)
{
	World *w = args.checkSelf<World>();
	if (!w->isValid())
		throw love::Exception("Attempt to use destroyed world.");
	return w;
}

static Body *checkBody(const Args &args)
{
	Body *b = args.checkSelf<Body>();
	if (b->body == nullptr)
		throw love::Exception("Attempt to use destroyed body.");
	return b;
}

static Body *checkBodyValue(Napi::Env env, Napi::Value val)
{
	Body *b = checkObject<Body>(env, val);
	if (b->body == nullptr)
		throw love::Exception("Attempt to use destroyed body.");
	return b;
}

static Fixture *checkFixture(const Args &args)
{
	Fixture *f = args.checkSelf<Fixture>();
	if (!f->isValid())
		throw love::Exception("Attempt to use destroyed fixture.");
	return f;
}

static Contact *checkContact(const Args &args)
{
	Contact *c = args.checkSelf<Contact>();
	if (!c->isValid())
		throw love::Exception("Attempt to use destroyed contact.");
	return c;
}

static Napi::Array pointsToJS(Napi::Env env, const std::vector<b2Vec2> &points)
{
	Napi::Array arr = Napi::Array::New(env, points.size() * 2);
	uint32_t idx = 0;
	for (const b2Vec2 &p : points)
	{
		arr.Set(idx++, Napi::Number::New(env, p.x));
		arr.Set(idx++, Napi::Number::New(env, p.y));
	}
	return arr;
}

static std::vector<b2Vec2> readPoints(Napi::Env env, const Args &args)
{
	std::vector<b2Vec2> points;

	if (args.length() == 1 && args[0].IsArray())
	{
		Napi::Array arr = args[0].As<Napi::Array>();
		uint32_t len = arr.Length();
		if (len > 0 && arr.Get(uint32_t(0)).IsArray())
		{
			points.reserve(len);
			for (uint32_t i = 0; i < len; i++)
			{
				Napi::Value item = arr.Get(i);
				if (!item.IsArray())
					throw Napi::TypeError::New(env, "Expected an array of point pairs");
				Napi::Array pair = item.As<Napi::Array>();
				Napi::Value vx = pair.Get(uint32_t(0));
				Napi::Value vy = pair.Get(uint32_t(1));
				if (!vx.IsNumber() || !vy.IsNumber())
					throw Napi::TypeError::New(env, "Expected numbers for point coordinates");
				points.emplace_back(
					static_cast<float>(vx.As<Napi::Number>().DoubleValue()),
					static_cast<float>(vy.As<Napi::Number>().DoubleValue()));
			}
		}
		else
		{
			if (len % 2 != 0)
				throw love::Exception("Number of point components must be a multiple of two.");
			points.reserve(len / 2);
			for (uint32_t i = 0; i < len; i += 2)
			{
				Napi::Value vx = arr.Get(i);
				Napi::Value vy = arr.Get(i + 1);
				if (!vx.IsNumber() || !vy.IsNumber())
					throw Napi::TypeError::New(env, "Expected numbers for point coordinates");
				points.emplace_back(
					static_cast<float>(vx.As<Napi::Number>().DoubleValue()),
					static_cast<float>(vy.As<Napi::Number>().DoubleValue()));
			}
		}
		return points;
	}

	size_t n = args.length();
	if (n % 2 != 0)
		throw love::Exception("Number of point components must be a multiple of two.");
	points.reserve(n / 2);
	for (size_t i = 0; i < n; i += 2)
	{
		points.emplace_back(
			static_cast<float>(args.checkNumber(i)),
			static_cast<float>(args.checkNumber(i + 1)));
	}
	return points;
}

static Napi::Array pushContacts(Napi::Env env, std::vector<Contact *> contacts)
{
	Napi::Array arr = Napi::Array::New(env, contacts.size());
	size_t i = 0;
	try
	{
		for (; i < contacts.size(); i++)
		{
			arr.Set(static_cast<uint32_t>(i), pushObject(env, contacts[i]));
			contacts[i]->release();
		}
	}
	catch (...)
	{
		for (size_t j = i; j < contacts.size(); j++)
		{
			if (contacts[j] != nullptr)
				contacts[j]->release();
		}
		throw;
	}
	return arr;
}

// --- World ---

static void requireCallbackArg(Napi::Env env, const Args &args, size_t idx)
{
	if (!args.isNoneOrNil(idx) && !args[idx].IsFunction())
		throw Napi::TypeError::New(env, "Bad argument #" + std::to_string(idx + 1) + ": function expected");
}

static JsReference *makeCallbackRef(Napi::Env env, const Args &args, size_t idx)
{
	if (args.isNoneOrNil(idx))
		return nullptr;
	return new JsReference(env, args[idx]);
}

static World::ContactCallbackFn makeContactCallback(JsReference *ref, bool withImpulses)
{
	if (ref == nullptr)
		return World::ContactCallbackFn();

	return [ref, withImpulses](
		Fixture *a,
		Fixture *b,
		Contact *c,
		const float *normalImpulses,
		const float *tangentImpulses,
		int impulseCount)
	{
		if (!ref->isValid())
			return;

		Napi::Env env = ref->getEnv();
		std::vector<napi_value> callArgs;
		callArgs.reserve(3 + (withImpulses ? static_cast<size_t>(impulseCount) * 2 : 0));
		callArgs.push_back(pushObject(env, a));
		callArgs.push_back(pushObject(env, b));
		callArgs.push_back(pushObject(env, c));

		if (withImpulses)
		{
			for (int i = 0; i < impulseCount; i++)
			{
				float normal = normalImpulses != nullptr ? normalImpulses[i] : 0.0f;
				float tangent = tangentImpulses != nullptr ? tangentImpulses[i] : 0.0f;
				callArgs.push_back(Napi::Number::New(env, normal));
				callArgs.push_back(Napi::Number::New(env, tangent));
			}
		}

		Napi::Value fnVal = ref->getValue();
		if (!fnVal.IsFunction())
			return;
		fnVal.As<Napi::Function>().Call(callArgs);
	};
}

static napi_value w_World_update(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		float dt = static_cast<float>(args.checkNumber(0));
		if (args.isNoneOrNil(1))
			t->update(dt);
		else
			t->update(dt, args.checkInt(1), args.checkInt(2));
		return env.Undefined();
	});
}

static napi_value w_World_setCallbacks(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);

		for (size_t i = 0; i < 4; i++)
			requireCallbackArg(env, args, i);

		JsReference *beginRef = makeCallbackRef(env, args, 0);
		JsReference *endRef = makeCallbackRef(env, args, 1);
		JsReference *preRef = makeCallbackRef(env, args, 2);
		JsReference *postRef = makeCallbackRef(env, args, 3);

		t->setCallbacks(
			beginRef, makeContactCallback(beginRef, false),
			endRef, makeContactCallback(endRef, false),
			preRef, makeContactCallback(preRef, false),
			postRef, makeContactCallback(postRef, true));

		return env.Undefined();
	});
}

static napi_value w_World_getCallbacks(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);

		love::ScriptRef *beginRef = nullptr;
		love::ScriptRef *endRef = nullptr;
		love::ScriptRef *preRef = nullptr;
		love::ScriptRef *postRef = nullptr;
		t->getCallbackRefs(beginRef, endRef, preRef, postRef);

		return makeTuple(env, {
			pushScriptRef(env, beginRef),
			pushScriptRef(env, endRef),
			pushScriptRef(env, preRef),
			pushScriptRef(env, postRef),
		});
	});
}

static napi_value w_World_setContactFilter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);

		if (!args.isNoneOrNil(0) && !args[0].IsFunction())
			throw Napi::TypeError::New(env, "Bad argument #1: function expected");

		if (args.isNoneOrNil(0))
		{
			t->setContactFilter(nullptr, World::ContactFilterFn());
		}
		else
		{
			JsReference *ref = new JsReference(env, args[0]);
			t->setContactFilter(ref, [ref](Fixture *a, Fixture *b) -> bool {
				if (!ref->isValid())
					return true;
				Napi::Env callEnv = ref->getEnv();
				Napi::Value fnVal = ref->getValue();
				if (!fnVal.IsFunction())
					return true;
				std::vector<napi_value> callArgs;
				callArgs.push_back(pushObject(callEnv, a));
				callArgs.push_back(pushObject(callEnv, b));
				Napi::Value result = fnVal.As<Napi::Function>().Call(callArgs);
				return result.ToBoolean().Value();
			});
		}

		return env.Undefined();
	});
}

static napi_value w_World_getContactFilter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		return pushScriptRef(env, t->getContactFilterRef());
	});
}

static napi_value w_World_setGravity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		t->setGravity(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

static napi_value w_World_getGravity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		float x = 0.0f;
		float y = 0.0f;
		t->getGravity(x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_World_translateOrigin(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		t->translateOrigin(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

static napi_value w_World_setSleepingAllowed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		t->setSleepingAllowed(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_World_isSleepingAllowed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		return Napi::Boolean::New(env, t->isSleepingAllowed());
	});
}

static napi_value w_World_isLocked(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		return Napi::Boolean::New(env, t->isLocked());
	});
}

static napi_value w_World_getBodyCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		return Napi::Number::New(env, t->getBodyCount());
	});
}

static napi_value w_World_getJointCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		return Napi::Number::New(env, t->getJointCount());
	});
}

static napi_value w_World_getContactCount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		return Napi::Number::New(env, t->getContactCount());
	});
}

static napi_value w_World_getBodies(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		std::vector<Body *> bodies = t->getBodies();
		Napi::Array arr = Napi::Array::New(env, bodies.size());
		for (size_t i = 0; i < bodies.size(); i++)
			arr.Set(static_cast<uint32_t>(i), pushObject(env, bodies[i]));
		return arr;
	});
}

static napi_value w_World_getJoints(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		std::vector<Joint *> joints = t->getJoints();
		Napi::Array arr = Napi::Array::New(env, joints.size());
		for (size_t i = 0; i < joints.size(); i++)
			arr.Set(static_cast<uint32_t>(i), pushObject(env, joints[i]));
		return arr;
	});
}

static napi_value w_World_getContacts(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		return pushContacts(env, t->getContacts());
	});
}

static napi_value w_World_queryBoundingBox(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		float tx = static_cast<float>(args.checkNumber(0));
		float ty = static_cast<float>(args.checkNumber(1));
		float bx = static_cast<float>(args.checkNumber(2));
		float by = static_cast<float>(args.checkNumber(3));
		if (!args[4].IsFunction())
			throw Napi::TypeError::New(env, "Bad argument #5: function expected");

		JsReference ref(env, args[4]);
		t->queryBoundingBox(tx, ty, bx, by, [&ref](Fixture *f) -> bool {
			if (!ref.isValid())
				return false;
			Napi::Env callEnv = ref.getEnv();
			Napi::Value fnVal = ref.getValue();
			if (!fnVal.IsFunction())
				return false;
			std::vector<napi_value> callArgs;
			callArgs.push_back(pushObject(callEnv, f));
			Napi::Value result = fnVal.As<Napi::Function>().Call(callArgs);
			return result.ToBoolean().Value();
		});
		return env.Undefined();
	});
}

static napi_value w_World_rayCast(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		float x1 = static_cast<float>(args.checkNumber(0));
		float y1 = static_cast<float>(args.checkNumber(1));
		float x2 = static_cast<float>(args.checkNumber(2));
		float y2 = static_cast<float>(args.checkNumber(3));
		if (!args[4].IsFunction())
			throw Napi::TypeError::New(env, "Bad argument #5: function expected");

		JsReference ref(env, args[4]);
		t->rayCast(x1, y1, x2, y2,
			[&ref](Fixture *f, float x, float y, float nx, float ny, float fraction) -> float {
				if (!ref.isValid())
					return 0.0f;
				Napi::Env callEnv = ref.getEnv();
				Napi::Value fnVal = ref.getValue();
				if (!fnVal.IsFunction())
					return 0.0f;
				std::vector<napi_value> callArgs;
				callArgs.push_back(pushObject(callEnv, f));
				callArgs.push_back(Napi::Number::New(callEnv, x));
				callArgs.push_back(Napi::Number::New(callEnv, y));
				callArgs.push_back(Napi::Number::New(callEnv, nx));
				callArgs.push_back(Napi::Number::New(callEnv, ny));
				callArgs.push_back(Napi::Number::New(callEnv, fraction));
				Napi::Value result = fnVal.As<Napi::Function>().Call(callArgs);
				if (!result.IsNumber())
					throw love::Exception("Raycast callback didn't return a number!");
				return result.As<Napi::Number>().FloatValue();
			});
		return env.Undefined();
	});
}

static napi_value w_World_destroy(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = checkWorld(args);
		t->destroy();
		return env.Undefined();
	});
}

static napi_value w_World_isDestroyed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		World *t = args.checkSelf<World>();
		return Napi::Boolean::New(env, !t->isValid());
	});
}

// --- Body ---

static napi_value w_Body_getX(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkBody(args)->getX());
	});
}

static napi_value w_Body_getY(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkBody(args)->getY());
	});
}

static napi_value w_Body_getAngle(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkBody(args)->getAngle());
	});
}

static napi_value w_Body_getPosition(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float x = 0.0f;
		float y = 0.0f;
		t->getPosition(x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_Body_getTransform(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float x = 0.0f;
		float y = 0.0f;
		t->getPosition(x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
			Napi::Number::New(env, t->getAngle()),
		});
	});
}

static napi_value w_Body_getLinearVelocity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float x = 0.0f;
		float y = 0.0f;
		t->getLinearVelocity(x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_Body_getWorldCenter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float x = 0.0f;
		float y = 0.0f;
		t->getWorldCenter(x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_Body_getLocalCenter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float x = 0.0f;
		float y = 0.0f;
		t->getLocalCenter(x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_Body_getAngularVelocity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkBody(args)->getAngularVelocity());
	});
}

static napi_value w_Body_getMass(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkBody(args)->getMass());
	});
}

static napi_value w_Body_getInertia(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkBody(args)->getInertia());
	});
}

static napi_value w_Body_getMassData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float cx = 0.0f, cy = 0.0f, mass = 0.0f, inertia = 0.0f;
		t->getMassData(cx, cy, mass, inertia);
		return makeTuple(env, {
			Napi::Number::New(env, cx),
			Napi::Number::New(env, cy),
			Napi::Number::New(env, mass),
			Napi::Number::New(env, inertia),
		});
	});
}

static napi_value w_Body_getAngularDamping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkBody(args)->getAngularDamping());
	});
}

static napi_value w_Body_getLinearDamping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkBody(args)->getLinearDamping());
	});
}

static napi_value w_Body_getGravityScale(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkBody(args)->getGravityScale());
	});
}

static napi_value w_Body_getType(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const char *type = nullptr;
		if (!Body::getConstant(checkBody(args)->getType(), type))
			throw love::Exception("Unknown body type.");
		return Napi::String::New(env, type);
	});
}

static napi_value w_Body_applyLinearImpulse(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float jx = static_cast<float>(args.checkNumber(0));
		float jy = static_cast<float>(args.checkNumber(1));

		if (args.length() <= 2 || (args.length() == 3 && args[2].IsBoolean()))
		{
			bool awake = args.optBool(2, true);
			t->applyLinearImpulse(jx, jy, awake);
		}
		else if (args.length() >= 4)
		{
			float rx = static_cast<float>(args.checkNumber(2));
			float ry = static_cast<float>(args.checkNumber(3));
			bool awake = args.optBool(4, true);
			t->applyLinearImpulse(jx, jy, rx, ry, awake);
		}
		else
		{
			throw love::Exception("Wrong number of parameters.");
		}
		return env.Undefined();
	});
}

static napi_value w_Body_applyAngularImpulse(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float impulse = static_cast<float>(args.checkNumber(0));
		bool awake = args.optBool(1, true);
		t->applyAngularImpulse(impulse, awake);
		return env.Undefined();
	});
}

static napi_value w_Body_applyTorque(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float tq = static_cast<float>(args.checkNumber(0));
		bool awake = args.optBool(1, true);
		t->applyTorque(tq, awake);
		return env.Undefined();
	});
}

static napi_value w_Body_applyForce(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float fx = static_cast<float>(args.checkNumber(0));
		float fy = static_cast<float>(args.checkNumber(1));

		if (args.length() <= 2 || (args.length() == 3 && args[2].IsBoolean()))
		{
			bool awake = args.optBool(2, true);
			t->applyForce(fx, fy, awake);
		}
		else if (args.length() >= 4)
		{
			float rx = static_cast<float>(args.checkNumber(2));
			float ry = static_cast<float>(args.checkNumber(3));
			bool awake = args.optBool(4, true);
			t->applyForce(fx, fy, rx, ry, awake);
		}
		else
		{
			throw love::Exception("Wrong number of parameters.");
		}
		return env.Undefined();
	});
}

static napi_value w_Body_setX(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		t->setX(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Body_setY(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		t->setY(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Body_setTransform(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float x = static_cast<float>(args.checkNumber(0));
		float y = static_cast<float>(args.checkNumber(1));
		float angle = static_cast<float>(args.checkNumber(2));
		t->setPosition(x, y);
		t->setAngle(angle);
		return env.Undefined();
	});
}

static napi_value w_Body_setLinearVelocity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		t->setLinearVelocity(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

static napi_value w_Body_setAngle(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		t->setAngle(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Body_setAngularVelocity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		t->setAngularVelocity(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Body_setPosition(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		t->setPosition(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)));
		return env.Undefined();
	});
}

static napi_value w_Body_resetMassData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkBody(args)->resetMassData();
		return env.Undefined();
	});
}

static napi_value w_Body_setMassData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		t->setMassData(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)),
			static_cast<float>(args.checkNumber(2)),
			static_cast<float>(args.checkNumber(3)));
		return env.Undefined();
	});
}

static napi_value w_Body_setMass(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkBody(args)->setMass(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Body_setInertia(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkBody(args)->setInertia(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Body_setAngularDamping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkBody(args)->setAngularDamping(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Body_setLinearDamping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkBody(args)->setLinearDamping(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Body_setGravityScale(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkBody(args)->setGravityScale(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Body_setType(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		Body::Type type = optEnum<Body::Type>(
			env, args[0], Body::getConstant, Body::BODY_INVALID, "body type");
		if (type == Body::BODY_INVALID)
			throw love::Exception("Invalid body type.");
		t->setType(type);
		return env.Undefined();
	});
}

static napi_value w_Body_getWorldPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float x = 0.0f;
		float y = 0.0f;
		t->getWorldPoint(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)),
			x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_Body_getWorldVector(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float x = 0.0f;
		float y = 0.0f;
		t->getWorldVector(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)),
			x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_Body_getWorldPoints(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		std::vector<b2Vec2> points = t->getWorldPoints(readPoints(env, args));
		return pointsToJS(env, points);
	});
}

static napi_value w_Body_getLocalPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float x = 0.0f;
		float y = 0.0f;
		t->getLocalPoint(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)),
			x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_Body_getLocalVector(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float x = 0.0f;
		float y = 0.0f;
		t->getLocalVector(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)),
			x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_Body_getLocalPoints(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		std::vector<b2Vec2> points = t->getLocalPoints(readPoints(env, args));
		return pointsToJS(env, points);
	});
}

static napi_value w_Body_getLinearVelocityFromWorldPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float x = 0.0f;
		float y = 0.0f;
		t->getLinearVelocityFromWorldPoint(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)),
			x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_Body_getLinearVelocityFromLocalPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		float x = 0.0f;
		float y = 0.0f;
		t->getLinearVelocityFromLocalPoint(
			static_cast<float>(args.checkNumber(0)),
			static_cast<float>(args.checkNumber(1)),
			x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_Body_isBullet(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, checkBody(args)->isBullet());
	});
}

static napi_value w_Body_setBullet(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkBody(args)->setBullet(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_Body_isActive(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, checkBody(args)->isActive());
	});
}

static napi_value w_Body_isAwake(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, checkBody(args)->isAwake());
	});
}

static napi_value w_Body_setSleepingAllowed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkBody(args)->setSleepingAllowed(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_Body_isSleepingAllowed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, checkBody(args)->isSleepingAllowed());
	});
}

static napi_value w_Body_setActive(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkBody(args)->setActive(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_Body_setAwake(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkBody(args)->setAwake(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_Body_setFixedRotation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkBody(args)->setFixedRotation(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_Body_isFixedRotation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, checkBody(args)->isFixedRotation());
	});
}

static napi_value w_Body_isTouching(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		Body *other = checkBodyValue(env, args[0]);
		return Napi::Boolean::New(env, t->isTouching(other));
	});
}

static napi_value w_Body_getWorld(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return pushObject(env, checkBody(args)->getWorld());
	});
}

static napi_value w_Body_getFixtures(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		std::vector<Fixture *> fixtures = t->getFixtures();
		Napi::Array arr = Napi::Array::New(env, fixtures.size());
		for (size_t i = 0; i < fixtures.size(); i++)
			arr.Set(static_cast<uint32_t>(i), pushObject(env, fixtures[i]));
		return arr;
	});
}

static napi_value w_Body_getJoints(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		std::vector<Joint *> joints = t->getJoints();
		Napi::Array arr = Napi::Array::New(env, joints.size());
		for (size_t i = 0; i < joints.size(); i++)
			arr.Set(static_cast<uint32_t>(i), pushObject(env, joints[i]));
		return arr;
	});
}

static napi_value w_Body_getContacts(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		return pushContacts(env, t->getContacts());
	});
}

static napi_value w_Body_destroy(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkBody(args)->destroy();
		return env.Undefined();
	});
}

static napi_value w_Body_isDestroyed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = args.checkSelf<Body>();
		return Napi::Boolean::New(env, t->body == nullptr);
	});
}

static napi_value w_Body_setUserData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Body *t = checkBody(args);
		if (args.isNoneOrNil(0))
			t->setUserData(nullptr);
		else
			t->setUserData(new JsReference(env, args[0]));
		return env.Undefined();
	});
}

static napi_value w_Body_getUserData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return pushScriptRef(env, checkBody(args)->getUserData());
	});
}

// --- Fixture ---

static uint16 readBits(Napi::Env env, const Args &args, size_t startIdx)
{
	std::bitset<16> b;
	auto setBit = [&](int value) {
		if (value < 1 || value > 16)
			throw love::Exception("Values must be in range 1-16.");
		b.set(static_cast<size_t>(value - 1), true);
	};

	if (startIdx < args.length() && args[startIdx].IsArray())
	{
		Napi::Array arr = args[startIdx].As<Napi::Array>();
		uint32_t len = arr.Length();
		for (uint32_t i = 0; i < len; i++)
		{
			Napi::Value v = arr.Get(i);
			if (!v.IsNumber())
				throw Napi::TypeError::New(env, "Expected a number");
			setBit(static_cast<int>(v.As<Napi::Number>().Int32Value()));
		}
	}
	else
	{
		for (size_t i = startIdx; i < args.length(); i++)
			setBit(args.checkInt(i));
	}

	return static_cast<uint16>(b.to_ulong());
}

static Napi::Array bitsToJS(Napi::Env env, uint16 bits)
{
	std::bitset<16> b(static_cast<unsigned long>(bits));
	Napi::Array arr = Napi::Array::New(env);
	uint32_t idx = 0;
	for (size_t i = 0; i < 16; i++)
	{
		if (b.test(i))
			arr.Set(idx++, Napi::Number::New(env, static_cast<double>(i + 1)));
	}
	return arr;
}

static napi_value w_Fixture_getType(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const char *type = nullptr;
		if (!Shape::getConstant(checkFixture(args)->getType(), type))
			throw love::Exception("Unknown fixture type.");
		return Napi::String::New(env, type);
	});
}

static napi_value w_Fixture_setFriction(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = checkFixture(args);
		t->setFriction(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Fixture_setRestitution(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = checkFixture(args);
		t->setRestitution(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Fixture_setDensity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = checkFixture(args);
		t->setDensity(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Fixture_setSensor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = checkFixture(args);
		t->setSensor(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_Fixture_getFriction(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkFixture(args)->getFriction());
	});
}

static napi_value w_Fixture_getRestitution(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkFixture(args)->getRestitution());
	});
}

static napi_value w_Fixture_getDensity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkFixture(args)->getDensity());
	});
}

static napi_value w_Fixture_isSensor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, checkFixture(args)->isSensor());
	});
}

static napi_value w_Fixture_getBody(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return pushObject(env, checkFixture(args)->getBody());
	});
}

static napi_value w_Fixture_getShape(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Shape *shape = checkFixture(args)->getShape();
		if (shape == nullptr)
			return env.Null();

		switch (shape->getType())
		{
		case Shape::SHAPE_EDGE:
			return pushObject(env, dynamic_cast<EdgeShape *>(shape));
		case Shape::SHAPE_CHAIN:
			return pushObject(env, dynamic_cast<ChainShape *>(shape));
		case Shape::SHAPE_CIRCLE:
			return pushObject(env, dynamic_cast<CircleShape *>(shape));
		case Shape::SHAPE_POLYGON:
			return pushObject(env, dynamic_cast<PolygonShape *>(shape));
		default:
			return pushObject(env, shape);
		}
	});
}

static napi_value w_Fixture_testPoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = checkFixture(args);
		float x = static_cast<float>(args.checkNumber(0));
		float y = static_cast<float>(args.checkNumber(1));
		return Napi::Boolean::New(env, t->testPoint(x, y));
	});
}

static napi_value w_Fixture_setFilterData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = checkFixture(args);
		int v[3] = { args.checkInt(0), args.checkInt(1), args.checkInt(2) };
		t->setFilterData(v);
		return env.Undefined();
	});
}

static napi_value w_Fixture_getFilterData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = checkFixture(args);
		int v[3] = { 0, 0, 0 };
		t->getFilterData(v);
		return makeTuple(env, {
			Napi::Number::New(env, v[0]),
			Napi::Number::New(env, v[1]),
			Napi::Number::New(env, v[2]),
		});
	});
}

static napi_value w_Fixture_setCategory(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = checkFixture(args);
		t->setCategoryBits(readBits(env, args, 0));
		return env.Undefined();
	});
}

static napi_value w_Fixture_getCategory(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return bitsToJS(env, checkFixture(args)->getCategoryBits());
	});
}

static napi_value w_Fixture_setMask(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = checkFixture(args);
		t->setMaskBits(readBits(env, args, 0));
		return env.Undefined();
	});
}

static napi_value w_Fixture_getMask(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return bitsToJS(env, checkFixture(args)->getMaskBits());
	});
}

static napi_value w_Fixture_setUserData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = checkFixture(args);
		if (args.isNoneOrNil(0))
			t->setUserData(nullptr);
		else
			t->setUserData(new JsReference(env, args[0]));
		return env.Undefined();
	});
}

static napi_value w_Fixture_getUserData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return pushScriptRef(env, checkFixture(args)->getUserData());
	});
}

static napi_value w_Fixture_rayCast(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = checkFixture(args);
		float p1x = static_cast<float>(args.checkNumber(0));
		float p1y = static_cast<float>(args.checkNumber(1));
		float p2x = static_cast<float>(args.checkNumber(2));
		float p2y = static_cast<float>(args.checkNumber(3));
		float maxFraction = static_cast<float>(args.checkNumber(4));
		int childIndex = args.optInt(5, 1) - 1;
		float nx = 0.0f, ny = 0.0f, fraction = 0.0f;
		if (!t->rayCast(p1x, p1y, p2x, p2y, maxFraction, childIndex, nx, ny, fraction))
			return env.Null();
		return makeTuple(env, {
			Napi::Number::New(env, nx),
			Napi::Number::New(env, ny),
			Napi::Number::New(env, fraction),
		});
	});
}

static napi_value w_Fixture_getMassData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = checkFixture(args);
		float cx = 0.0f, cy = 0.0f, mass = 0.0f, inertia = 0.0f;
		t->getMassData(cx, cy, mass, inertia);
		return makeTuple(env, {
			Napi::Number::New(env, cx),
			Napi::Number::New(env, cy),
			Napi::Number::New(env, mass),
			Napi::Number::New(env, inertia),
		});
	});
}

static napi_value w_Fixture_getGroupIndex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkFixture(args)->getGroupIndex());
	});
}

static napi_value w_Fixture_setGroupIndex(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkFixture(args)->setGroupIndex(args.checkInt(0));
		return env.Undefined();
	});
}

static napi_value w_Fixture_getBoundingBox(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = checkFixture(args);
		int childIndex = args.optInt(0, 1) - 1;
		float lx = 0.0f, ly = 0.0f, ux = 0.0f, uy = 0.0f;
		t->getBoundingBox(childIndex, lx, ly, ux, uy);
		return makeTuple(env, {
			Napi::Number::New(env, lx),
			Napi::Number::New(env, ly),
			Napi::Number::New(env, ux),
			Napi::Number::New(env, uy),
		});
	});
}

static napi_value w_Fixture_destroy(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkFixture(args)->destroy();
		return env.Undefined();
	});
}

static napi_value w_Fixture_isDestroyed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Fixture *t = args.checkSelf<Fixture>();
		return Napi::Boolean::New(env, !t->isValid());
	});
}

// --- Contact ---

static napi_value w_Contact_getPositions(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return pointsToJS(env, checkContact(args)->getPositions());
	});
}

static napi_value w_Contact_getNormal(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Contact *t = checkContact(args);
		float nx = 0.0f;
		float ny = 0.0f;
		t->getNormal(nx, ny);
		return makeTuple(env, {
			Napi::Number::New(env, nx),
			Napi::Number::New(env, ny),
		});
	});
}

static napi_value w_Contact_getFriction(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkContact(args)->getFriction());
	});
}

static napi_value w_Contact_getRestitution(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkContact(args)->getRestitution());
	});
}

static napi_value w_Contact_isEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, checkContact(args)->isEnabled());
	});
}

static napi_value w_Contact_isTouching(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, checkContact(args)->isTouching());
	});
}

static napi_value w_Contact_setFriction(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Contact *t = checkContact(args);
		t->setFriction(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Contact_setRestitution(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Contact *t = checkContact(args);
		t->setRestitution(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Contact_setEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Contact *t = checkContact(args);
		t->setEnabled(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_Contact_resetFriction(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkContact(args)->resetFriction();
		return env.Undefined();
	});
}

static napi_value w_Contact_resetRestitution(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		checkContact(args)->resetRestitution();
		return env.Undefined();
	});
}

static napi_value w_Contact_setTangentSpeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Contact *t = checkContact(args);
		t->setTangentSpeed(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Contact_getTangentSpeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, checkContact(args)->getTangentSpeed());
	});
}

static napi_value w_Contact_getChildren(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Contact *t = checkContact(args);
		int a = 0;
		int b = 0;
		t->getChildren(a, b);
		return makeTuple(env, {
			Napi::Number::New(env, a + 1),
			Napi::Number::New(env, b + 1),
		});
	});
}

static napi_value w_Contact_getFixtures(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Contact *t = checkContact(args);
		Fixture *a = nullptr;
		Fixture *b = nullptr;
		t->getFixtures(a, b);
		return makeTuple(env, {
			pushObject(env, a),
			pushObject(env, b),
		});
	});
}

static napi_value w_Contact_isDestroyed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Contact *t = args.checkSelf<Contact>();
		return Napi::Boolean::New(env, !t->isValid());
	});
}

} // namespace

void registerPhysicsCoreTypes(Napi::Env env)
{
	registerType(env, &World::type, &love::Object::type, {
		{ "update", w_World_update },
		{ "setCallbacks", w_World_setCallbacks },
		{ "getCallbacks", w_World_getCallbacks },
		{ "setContactFilter", w_World_setContactFilter },
		{ "getContactFilter", w_World_getContactFilter },
		{ "setGravity", w_World_setGravity },
		{ "getGravity", w_World_getGravity },
		{ "translateOrigin", w_World_translateOrigin },
		{ "setSleepingAllowed", w_World_setSleepingAllowed },
		{ "isSleepingAllowed", w_World_isSleepingAllowed },
		{ "isLocked", w_World_isLocked },
		{ "getBodyCount", w_World_getBodyCount },
		{ "getJointCount", w_World_getJointCount },
		{ "getContactCount", w_World_getContactCount },
		{ "getBodies", w_World_getBodies },
		{ "getJoints", w_World_getJoints },
		{ "getContacts", w_World_getContacts },
		{ "queryBoundingBox", w_World_queryBoundingBox },
		{ "rayCast", w_World_rayCast },
		{ "destroy", w_World_destroy },
		{ "isDestroyed", w_World_isDestroyed },
	});

	registerType(env, &Body::type, &love::Object::type, {
		{ "getX", w_Body_getX },
		{ "getY", w_Body_getY },
		{ "getAngle", w_Body_getAngle },
		{ "getPosition", w_Body_getPosition },
		{ "getTransform", w_Body_getTransform },
		{ "setTransform", w_Body_setTransform },
		{ "getLinearVelocity", w_Body_getLinearVelocity },
		{ "getWorldCenter", w_Body_getWorldCenter },
		{ "getLocalCenter", w_Body_getLocalCenter },
		{ "getAngularVelocity", w_Body_getAngularVelocity },
		{ "getMass", w_Body_getMass },
		{ "getInertia", w_Body_getInertia },
		{ "getMassData", w_Body_getMassData },
		{ "getAngularDamping", w_Body_getAngularDamping },
		{ "getLinearDamping", w_Body_getLinearDamping },
		{ "getGravityScale", w_Body_getGravityScale },
		{ "getType", w_Body_getType },
		{ "applyLinearImpulse", w_Body_applyLinearImpulse },
		{ "applyAngularImpulse", w_Body_applyAngularImpulse },
		{ "applyTorque", w_Body_applyTorque },
		{ "applyForce", w_Body_applyForce },
		{ "setX", w_Body_setX },
		{ "setY", w_Body_setY },
		{ "setLinearVelocity", w_Body_setLinearVelocity },
		{ "setAngle", w_Body_setAngle },
		{ "setAngularVelocity", w_Body_setAngularVelocity },
		{ "setPosition", w_Body_setPosition },
		{ "resetMassData", w_Body_resetMassData },
		{ "setMassData", w_Body_setMassData },
		{ "setMass", w_Body_setMass },
		{ "setInertia", w_Body_setInertia },
		{ "setAngularDamping", w_Body_setAngularDamping },
		{ "setLinearDamping", w_Body_setLinearDamping },
		{ "setGravityScale", w_Body_setGravityScale },
		{ "setType", w_Body_setType },
		{ "getWorldPoint", w_Body_getWorldPoint },
		{ "getWorldVector", w_Body_getWorldVector },
		{ "getWorldPoints", w_Body_getWorldPoints },
		{ "getLocalPoint", w_Body_getLocalPoint },
		{ "getLocalVector", w_Body_getLocalVector },
		{ "getLocalPoints", w_Body_getLocalPoints },
		{ "getLinearVelocityFromWorldPoint", w_Body_getLinearVelocityFromWorldPoint },
		{ "getLinearVelocityFromLocalPoint", w_Body_getLinearVelocityFromLocalPoint },
		{ "isBullet", w_Body_isBullet },
		{ "setBullet", w_Body_setBullet },
		{ "isActive", w_Body_isActive },
		{ "isAwake", w_Body_isAwake },
		{ "setSleepingAllowed", w_Body_setSleepingAllowed },
		{ "isSleepingAllowed", w_Body_isSleepingAllowed },
		{ "setActive", w_Body_setActive },
		{ "setAwake", w_Body_setAwake },
		{ "setFixedRotation", w_Body_setFixedRotation },
		{ "isFixedRotation", w_Body_isFixedRotation },
		{ "isTouching", w_Body_isTouching },
		{ "getWorld", w_Body_getWorld },
		{ "getFixtures", w_Body_getFixtures },
		{ "getJoints", w_Body_getJoints },
		{ "getContacts", w_Body_getContacts },
		{ "setUserData", w_Body_setUserData },
		{ "getUserData", w_Body_getUserData },
		{ "destroy", w_Body_destroy },
		{ "isDestroyed", w_Body_isDestroyed },
	});

	registerType(env, &Fixture::type, &love::Object::type, {
		{ "getType", w_Fixture_getType },
		{ "setFriction", w_Fixture_setFriction },
		{ "setRestitution", w_Fixture_setRestitution },
		{ "setDensity", w_Fixture_setDensity },
		{ "setSensor", w_Fixture_setSensor },
		{ "getFriction", w_Fixture_getFriction },
		{ "getRestitution", w_Fixture_getRestitution },
		{ "getDensity", w_Fixture_getDensity },
		{ "getBody", w_Fixture_getBody },
		{ "getShape", w_Fixture_getShape },
		{ "isSensor", w_Fixture_isSensor },
		{ "testPoint", w_Fixture_testPoint },
		{ "rayCast", w_Fixture_rayCast },
		{ "setFilterData", w_Fixture_setFilterData },
		{ "getFilterData", w_Fixture_getFilterData },
		{ "setCategory", w_Fixture_setCategory },
		{ "getCategory", w_Fixture_getCategory },
		{ "setMask", w_Fixture_setMask },
		{ "getMask", w_Fixture_getMask },
		{ "setUserData", w_Fixture_setUserData },
		{ "getUserData", w_Fixture_getUserData },
		{ "getBoundingBox", w_Fixture_getBoundingBox },
		{ "getMassData", w_Fixture_getMassData },
		{ "getGroupIndex", w_Fixture_getGroupIndex },
		{ "setGroupIndex", w_Fixture_setGroupIndex },
		{ "destroy", w_Fixture_destroy },
		{ "isDestroyed", w_Fixture_isDestroyed },
	});

	registerType(env, &Contact::type, &love::Object::type, {
		{ "getPositions", w_Contact_getPositions },
		{ "getNormal", w_Contact_getNormal },
		{ "getFriction", w_Contact_getFriction },
		{ "getRestitution", w_Contact_getRestitution },
		{ "isEnabled", w_Contact_isEnabled },
		{ "isTouching", w_Contact_isTouching },
		{ "setFriction", w_Contact_setFriction },
		{ "setRestitution", w_Contact_setRestitution },
		{ "setEnabled", w_Contact_setEnabled },
		{ "resetFriction", w_Contact_resetFriction },
		{ "resetRestitution", w_Contact_resetRestitution },
		{ "setTangentSpeed", w_Contact_setTangentSpeed },
		{ "getTangentSpeed", w_Contact_getTangentSpeed },
		{ "getChildren", w_Contact_getChildren },
		{ "getFixtures", w_Contact_getFixtures },
		{ "isDestroyed", w_Contact_isDestroyed },
	});
}

} // namespace lovejs
