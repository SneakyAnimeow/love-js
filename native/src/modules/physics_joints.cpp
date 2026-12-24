/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "physics_internal.h"

namespace lovejs
{

using namespace love::physics::box2d;

namespace
{

template <typename T>
T *checkValidSelf(const Args &args)
{
	T *j = args.checkSelf<T>();
	if (!j->isValid())
		throw love::Exception("Attempt to use destroyed joint.");
	return j;
}

template <typename T>
T *checkValidArg(const Args &args, size_t idx)
{
	T *j = args.checkObj<T>(idx);
	if (!j->isValid())
		throw love::Exception("Attempt to use destroyed joint.");
	return j;
}

Napi::Value pushJointValue(Napi::Env env, Joint *j)
{
	if (j == nullptr)
		return env.Null();

	switch (j->getType())
	{
	case Joint::JOINT_DISTANCE:
		return pushObject(env, DistanceJoint::type, j);
	case Joint::JOINT_REVOLUTE:
		return pushObject(env, RevoluteJoint::type, j);
	case Joint::JOINT_PRISMATIC:
		return pushObject(env, PrismaticJoint::type, j);
	case Joint::JOINT_MOUSE:
		return pushObject(env, MouseJoint::type, j);
	case Joint::JOINT_PULLEY:
		return pushObject(env, PulleyJoint::type, j);
	case Joint::JOINT_GEAR:
		return pushObject(env, GearJoint::type, j);
	case Joint::JOINT_FRICTION:
		return pushObject(env, FrictionJoint::type, j);
	case Joint::JOINT_WELD:
		return pushObject(env, WeldJoint::type, j);
	case Joint::JOINT_WHEEL:
		return pushObject(env, WheelJoint::type, j);
	case Joint::JOINT_ROPE:
		return pushObject(env, RopeJoint::type, j);
	case Joint::JOINT_MOTOR:
		return pushObject(env, MotorJoint::type, j);
	default:
		return env.Null();
	}
}

} // namespace

// --- Joint methods ---

static napi_value w_Joint_getType(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joint *j = checkValidSelf<Joint>(args);
		const char *type = "";
		Joint::getConstant(j->getType(), type);
		return Napi::String::New(env, type != nullptr ? type : "");
	});
}

static napi_value w_Joint_getBodies(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joint *j = checkValidSelf<Joint>(args);
		Body *b1 = nullptr;
		Body *b2 = nullptr;
		b1 = j->getBodyA();
		b2 = j->getBodyB();
		return makeTuple(env, {
			pushObject(env, Body::type, b1),
			pushObject(env, Body::type, b2),
		});
	});
}

static napi_value w_Joint_getAnchors(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joint *j = checkValidSelf<Joint>(args);
		float ax = 0.0f, ay = 0.0f, bx = 0.0f, by = 0.0f;
		j->getAnchors(ax, ay, bx, by);
		return makeTuple(env, {
			Napi::Number::New(env, ax),
			Napi::Number::New(env, ay),
			Napi::Number::New(env, bx),
			Napi::Number::New(env, by),
		});
	});
}

static napi_value w_Joint_getReactionForce(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joint *j = checkValidSelf<Joint>(args);
		float dt = static_cast<float>(args.checkNumber(0));
		float fx = 0.0f, fy = 0.0f;
		j->getReactionForce(dt, fx, fy);
		return makeTuple(env, {
			Napi::Number::New(env, fx),
			Napi::Number::New(env, fy),
		});
	});
}

static napi_value w_Joint_getReactionTorque(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joint *j = checkValidSelf<Joint>(args);
		float dt = static_cast<float>(args.checkNumber(0));
		return Napi::Number::New(env, j->getReactionTorque(dt));
	});
}

static napi_value w_Joint_getCollideConnected(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joint *j = checkValidSelf<Joint>(args);
		return Napi::Boolean::New(env, j->getCollideConnected());
	});
}

static napi_value w_Joint_setUserData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joint *j = checkValidSelf<Joint>(args);
		if (args.isNoneOrNil(0))
			j->setUserData(nullptr);
		else
			j->setUserData(new JsReference(env, args[0]));
		return env.Undefined();
	});
}

static napi_value w_Joint_getUserData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joint *j = checkValidSelf<Joint>(args);
		return pushScriptRef(env, j->getUserData());
	});
}

static napi_value w_Joint_destroy(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joint *j = checkValidSelf<Joint>(args);
		j->destroyJoint();
		return env.Undefined();
	});
}

static napi_value w_Joint_isDestroyed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Joint *j = args.checkSelf<Joint>();
		return Napi::Boolean::New(env, !j->isValid());
	});
}

// --- DistanceJoint methods ---

static napi_value w_DistanceJoint_setLength(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		DistanceJoint *j = checkValidSelf<DistanceJoint>(args);
		j->setLength(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_DistanceJoint_getLength(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		DistanceJoint *j = checkValidSelf<DistanceJoint>(args);
		return Napi::Number::New(env, j->getLength());
	});
}

static napi_value w_DistanceJoint_setFrequency(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		DistanceJoint *j = checkValidSelf<DistanceJoint>(args);
		j->setFrequency(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_DistanceJoint_getFrequency(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		DistanceJoint *j = checkValidSelf<DistanceJoint>(args);
		return Napi::Number::New(env, j->getFrequency());
	});
}

static napi_value w_DistanceJoint_setDampingRatio(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		DistanceJoint *j = checkValidSelf<DistanceJoint>(args);
		j->setDampingRatio(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_DistanceJoint_getDampingRatio(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		DistanceJoint *j = checkValidSelf<DistanceJoint>(args);
		return Napi::Number::New(env, j->getDampingRatio());
	});
}

// --- FrictionJoint methods ---

static napi_value w_FrictionJoint_setMaxForce(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		FrictionJoint *j = checkValidSelf<FrictionJoint>(args);
		j->setMaxForce(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_FrictionJoint_getMaxForce(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		FrictionJoint *j = checkValidSelf<FrictionJoint>(args);
		return Napi::Number::New(env, j->getMaxForce());
	});
}

static napi_value w_FrictionJoint_setMaxTorque(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		FrictionJoint *j = checkValidSelf<FrictionJoint>(args);
		j->setMaxTorque(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_FrictionJoint_getMaxTorque(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		FrictionJoint *j = checkValidSelf<FrictionJoint>(args);
		return Napi::Number::New(env, j->getMaxTorque());
	});
}

// --- GearJoint methods ---

static napi_value w_GearJoint_setRatio(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		GearJoint *j = checkValidSelf<GearJoint>(args);
		j->setRatio(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_GearJoint_getRatio(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		GearJoint *j = checkValidSelf<GearJoint>(args);
		return Napi::Number::New(env, j->getRatio());
	});
}

static napi_value w_GearJoint_getJoints(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		GearJoint *j = checkValidSelf<GearJoint>(args);
		Joint *j1 = nullptr;
		Joint *j2 = nullptr;
		j1 = j->getJointA();
		j2 = j->getJointB();
		return makeTuple(env, {
			pushJointValue(env, j1),
			pushJointValue(env, j2),
		});
	});
}

// --- MotorJoint methods ---

static napi_value w_MotorJoint_setLinearOffset(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MotorJoint *j = checkValidSelf<MotorJoint>(args);
		float x = static_cast<float>(args.checkNumber(0));
		float y = static_cast<float>(args.checkNumber(1));
		j->setLinearOffset(x, y);
		return env.Undefined();
	});
}

static napi_value w_MotorJoint_getLinearOffset(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MotorJoint *j = checkValidSelf<MotorJoint>(args);
		float x = 0.0f, y = 0.0f;
		j->getLinearOffset(x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_MotorJoint_setAngularOffset(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MotorJoint *j = checkValidSelf<MotorJoint>(args);
		j->setAngularOffset(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_MotorJoint_getAngularOffset(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MotorJoint *j = checkValidSelf<MotorJoint>(args);
		return Napi::Number::New(env, j->getAngularOffset());
	});
}

static napi_value w_MotorJoint_setMaxForce(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MotorJoint *j = checkValidSelf<MotorJoint>(args);
		j->setMaxForce(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_MotorJoint_getMaxForce(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MotorJoint *j = checkValidSelf<MotorJoint>(args);
		return Napi::Number::New(env, j->getMaxForce());
	});
}

static napi_value w_MotorJoint_setMaxTorque(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MotorJoint *j = checkValidSelf<MotorJoint>(args);
		j->setMaxTorque(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_MotorJoint_getMaxTorque(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MotorJoint *j = checkValidSelf<MotorJoint>(args);
		return Napi::Number::New(env, j->getMaxTorque());
	});
}

static napi_value w_MotorJoint_setCorrectionFactor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MotorJoint *j = checkValidSelf<MotorJoint>(args);
		j->setCorrectionFactor(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_MotorJoint_getCorrectionFactor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MotorJoint *j = checkValidSelf<MotorJoint>(args);
		return Napi::Number::New(env, j->getCorrectionFactor());
	});
}

// --- MouseJoint methods ---

static napi_value w_MouseJoint_setTarget(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MouseJoint *j = checkValidSelf<MouseJoint>(args);
		float x = static_cast<float>(args.checkNumber(0));
		float y = static_cast<float>(args.checkNumber(1));
		j->setTarget(x, y);
		return env.Undefined();
	});
}

static napi_value w_MouseJoint_getTarget(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MouseJoint *j = checkValidSelf<MouseJoint>(args);
		float x = 0.0f, y = 0.0f;
		j->getTarget(x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_MouseJoint_setMaxForce(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MouseJoint *j = checkValidSelf<MouseJoint>(args);
		j->setMaxForce(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_MouseJoint_getMaxForce(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MouseJoint *j = checkValidSelf<MouseJoint>(args);
		return Napi::Number::New(env, j->getMaxForce());
	});
}

static napi_value w_MouseJoint_setFrequency(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MouseJoint *j = checkValidSelf<MouseJoint>(args);
		j->setFrequency(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_MouseJoint_getFrequency(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MouseJoint *j = checkValidSelf<MouseJoint>(args);
		return Napi::Number::New(env, j->getFrequency());
	});
}

static napi_value w_MouseJoint_setDampingRatio(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MouseJoint *j = checkValidSelf<MouseJoint>(args);
		j->setDampingRatio(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_MouseJoint_getDampingRatio(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		MouseJoint *j = checkValidSelf<MouseJoint>(args);
		return Napi::Number::New(env, j->getDampingRatio());
	});
}

// --- PrismaticJoint methods ---

static napi_value w_PrismaticJoint_getJointTranslation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		return Napi::Number::New(env, j->getJointTranslation());
	});
}

static napi_value w_PrismaticJoint_getJointSpeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		return Napi::Number::New(env, j->getJointSpeed());
	});
}

static napi_value w_PrismaticJoint_setMotorEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		j->setMotorEnabled(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_PrismaticJoint_isMotorEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		return Napi::Boolean::New(env, j->isMotorEnabled());
	});
}

static napi_value w_PrismaticJoint_setMaxMotorForce(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		j->setMaxMotorForce(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_PrismaticJoint_setMotorSpeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		j->setMotorSpeed(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_PrismaticJoint_getMotorSpeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		return Napi::Number::New(env, j->getMotorSpeed());
	});
}

static napi_value w_PrismaticJoint_getMotorForce(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		float inv_dt = static_cast<float>(args.checkNumber(0));
		return Napi::Number::New(env, j->getMotorForce(inv_dt));
	});
}

static napi_value w_PrismaticJoint_getMaxMotorForce(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		return Napi::Number::New(env, j->getMaxMotorForce());
	});
}

static napi_value w_PrismaticJoint_setLimitsEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		j->setLimitsEnabled(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_PrismaticJoint_areLimitsEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		return Napi::Boolean::New(env, j->areLimitsEnabled());
	});
}

static napi_value w_PrismaticJoint_setUpperLimit(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		j->setUpperLimit(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_PrismaticJoint_setLowerLimit(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		j->setLowerLimit(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_PrismaticJoint_setLimits(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		float lower = static_cast<float>(args.checkNumber(0));
		float upper = static_cast<float>(args.checkNumber(1));
		j->setLimits(lower, upper);
		return env.Undefined();
	});
}

static napi_value w_PrismaticJoint_getLowerLimit(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		return Napi::Number::New(env, j->getLowerLimit());
	});
}

static napi_value w_PrismaticJoint_getUpperLimit(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		return Napi::Number::New(env, j->getUpperLimit());
	});
}

static napi_value w_PrismaticJoint_getLimits(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		float lower = 0.0f, upper = 0.0f;
		j->getLimits(lower, upper);
		return makeTuple(env, {
			Napi::Number::New(env, lower),
			Napi::Number::New(env, upper),
		});
	});
}

static napi_value w_PrismaticJoint_getAxis(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		float x = 0.0f, y = 0.0f;
		j->getAxis(x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

static napi_value w_PrismaticJoint_getReferenceAngle(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PrismaticJoint *j = checkValidSelf<PrismaticJoint>(args);
		return Napi::Number::New(env, j->getReferenceAngle());
	});
}

// --- PulleyJoint methods ---

static napi_value w_PulleyJoint_getGroundAnchors(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PulleyJoint *j = checkValidSelf<PulleyJoint>(args);
		float ax = 0.0f, ay = 0.0f, bx = 0.0f, by = 0.0f;
		j->getGroundAnchors(ax, ay, bx, by);
		return makeTuple(env, {
			Napi::Number::New(env, ax),
			Napi::Number::New(env, ay),
			Napi::Number::New(env, bx),
			Napi::Number::New(env, by),
		});
	});
}

static napi_value w_PulleyJoint_getLengthA(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PulleyJoint *j = checkValidSelf<PulleyJoint>(args);
		return Napi::Number::New(env, j->getLengthA());
	});
}

static napi_value w_PulleyJoint_getLengthB(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PulleyJoint *j = checkValidSelf<PulleyJoint>(args);
		return Napi::Number::New(env, j->getLengthB());
	});
}

static napi_value w_PulleyJoint_getRatio(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		PulleyJoint *j = checkValidSelf<PulleyJoint>(args);
		return Napi::Number::New(env, j->getRatio());
	});
}

// --- RevoluteJoint methods ---

static napi_value w_RevoluteJoint_getJointAngle(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		return Napi::Number::New(env, j->getJointAngle());
	});
}

static napi_value w_RevoluteJoint_getJointSpeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		return Napi::Number::New(env, j->getJointSpeed());
	});
}

static napi_value w_RevoluteJoint_setMotorEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		j->setMotorEnabled(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_RevoluteJoint_isMotorEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		return Napi::Boolean::New(env, j->isMotorEnabled());
	});
}

static napi_value w_RevoluteJoint_setMaxMotorTorque(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		j->setMaxMotorTorque(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_RevoluteJoint_setMotorSpeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		j->setMotorSpeed(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_RevoluteJoint_getMotorSpeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		return Napi::Number::New(env, j->getMotorSpeed());
	});
}

static napi_value w_RevoluteJoint_getMotorTorque(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		float inv_dt = static_cast<float>(args.checkNumber(0));
		return Napi::Number::New(env, j->getMotorTorque(inv_dt));
	});
}

static napi_value w_RevoluteJoint_getMaxMotorTorque(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		return Napi::Number::New(env, j->getMaxMotorTorque());
	});
}

static napi_value w_RevoluteJoint_setLimitsEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		j->setLimitsEnabled(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_RevoluteJoint_areLimitsEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		return Napi::Boolean::New(env, j->areLimitsEnabled());
	});
}

static napi_value w_RevoluteJoint_setUpperLimit(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		j->setUpperLimit(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_RevoluteJoint_setLowerLimit(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		j->setLowerLimit(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_RevoluteJoint_setLimits(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		float lower = static_cast<float>(args.checkNumber(0));
		float upper = static_cast<float>(args.checkNumber(1));
		j->setLimits(lower, upper);
		return env.Undefined();
	});
}

static napi_value w_RevoluteJoint_getLowerLimit(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		return Napi::Number::New(env, j->getLowerLimit());
	});
}

static napi_value w_RevoluteJoint_getUpperLimit(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		return Napi::Number::New(env, j->getUpperLimit());
	});
}

static napi_value w_RevoluteJoint_getLimits(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		float lower = 0.0f, upper = 0.0f;
		j->getLimits(lower, upper);
		return makeTuple(env, {
			Napi::Number::New(env, lower),
			Napi::Number::New(env, upper),
		});
	});
}

static napi_value w_RevoluteJoint_getReferenceAngle(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RevoluteJoint *j = checkValidSelf<RevoluteJoint>(args);
		return Napi::Number::New(env, j->getReferenceAngle());
	});
}

// --- RopeJoint methods ---

static napi_value w_RopeJoint_getMaxLength(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RopeJoint *j = checkValidSelf<RopeJoint>(args);
		return Napi::Number::New(env, j->getMaxLength());
	});
}

static napi_value w_RopeJoint_setMaxLength(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		RopeJoint *j = checkValidSelf<RopeJoint>(args);
		j->setMaxLength(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

// --- WeldJoint methods ---

static napi_value w_WeldJoint_setFrequency(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WeldJoint *j = checkValidSelf<WeldJoint>(args);
		j->setFrequency(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_WeldJoint_getFrequency(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WeldJoint *j = checkValidSelf<WeldJoint>(args);
		return Napi::Number::New(env, j->getFrequency());
	});
}

static napi_value w_WeldJoint_setDampingRatio(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WeldJoint *j = checkValidSelf<WeldJoint>(args);
		j->setDampingRatio(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_WeldJoint_getDampingRatio(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WeldJoint *j = checkValidSelf<WeldJoint>(args);
		return Napi::Number::New(env, j->getDampingRatio());
	});
}

static napi_value w_WeldJoint_getReferenceAngle(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WeldJoint *j = checkValidSelf<WeldJoint>(args);
		return Napi::Number::New(env, j->getReferenceAngle());
	});
}

// --- WheelJoint methods ---

static napi_value w_WheelJoint_getJointTranslation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		return Napi::Number::New(env, j->getJointTranslation());
	});
}

static napi_value w_WheelJoint_getJointSpeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		return Napi::Number::New(env, j->getJointSpeed());
	});
}

static napi_value w_WheelJoint_setMotorEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		j->setMotorEnabled(args.checkBool(0));
		return env.Undefined();
	});
}

static napi_value w_WheelJoint_isMotorEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		return Napi::Boolean::New(env, j->isMotorEnabled());
	});
}

static napi_value w_WheelJoint_setMotorSpeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		j->setMotorSpeed(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_WheelJoint_getMotorSpeed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		return Napi::Number::New(env, j->getMotorSpeed());
	});
}

static napi_value w_WheelJoint_setMaxMotorTorque(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		j->setMaxMotorTorque(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_WheelJoint_getMaxMotorTorque(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		return Napi::Number::New(env, j->getMaxMotorTorque());
	});
}

static napi_value w_WheelJoint_getMotorTorque(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		float inv_dt = static_cast<float>(args.checkNumber(0));
		return Napi::Number::New(env, j->getMotorTorque(inv_dt));
	});
}

static napi_value w_WheelJoint_setSpringFrequency(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		j->setSpringFrequency(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_WheelJoint_getSpringFrequency(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		return Napi::Number::New(env, j->getSpringFrequency());
	});
}

static napi_value w_WheelJoint_setSpringDampingRatio(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		j->setSpringDampingRatio(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_WheelJoint_getSpringDampingRatio(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		return Napi::Number::New(env, j->getSpringDampingRatio());
	});
}

static napi_value w_WheelJoint_getAxis(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		WheelJoint *j = checkValidSelf<WheelJoint>(args);
		float x = 0.0f, y = 0.0f;
		j->getAxis(x, y);
		return makeTuple(env, {
			Napi::Number::New(env, x),
			Napi::Number::New(env, y),
		});
	});
}

void registerPhysicsJointTypes(Napi::Env env)
{
	registerType(env, &Joint::type, &love::Object::type, {
		{ "getType", w_Joint_getType },
		{ "getBodies", w_Joint_getBodies },
		{ "getAnchors", w_Joint_getAnchors },
		{ "getReactionForce", w_Joint_getReactionForce },
		{ "getReactionTorque", w_Joint_getReactionTorque },
		{ "getCollideConnected", w_Joint_getCollideConnected },
		{ "setUserData", w_Joint_setUserData },
		{ "getUserData", w_Joint_getUserData },
		{ "destroy", w_Joint_destroy },
		{ "isDestroyed", w_Joint_isDestroyed },
	});

	registerType(env, &DistanceJoint::type, &Joint::type, {
		{ "setLength", w_DistanceJoint_setLength },
		{ "getLength", w_DistanceJoint_getLength },
		{ "setFrequency", w_DistanceJoint_setFrequency },
		{ "getFrequency", w_DistanceJoint_getFrequency },
		{ "setDampingRatio", w_DistanceJoint_setDampingRatio },
		{ "getDampingRatio", w_DistanceJoint_getDampingRatio },
	});

	registerType(env, &FrictionJoint::type, &Joint::type, {
		{ "setMaxForce", w_FrictionJoint_setMaxForce },
		{ "getMaxForce", w_FrictionJoint_getMaxForce },
		{ "setMaxTorque", w_FrictionJoint_setMaxTorque },
		{ "getMaxTorque", w_FrictionJoint_getMaxTorque },
	});

	registerType(env, &GearJoint::type, &Joint::type, {
		{ "setRatio", w_GearJoint_setRatio },
		{ "getRatio", w_GearJoint_getRatio },
		{ "getJoints", w_GearJoint_getJoints },
	});

	registerType(env, &MotorJoint::type, &Joint::type, {
		{ "setLinearOffset", w_MotorJoint_setLinearOffset },
		{ "getLinearOffset", w_MotorJoint_getLinearOffset },
		{ "setAngularOffset", w_MotorJoint_setAngularOffset },
		{ "getAngularOffset", w_MotorJoint_getAngularOffset },
		{ "setMaxForce", w_MotorJoint_setMaxForce },
		{ "getMaxForce", w_MotorJoint_getMaxForce },
		{ "setMaxTorque", w_MotorJoint_setMaxTorque },
		{ "getMaxTorque", w_MotorJoint_getMaxTorque },
		{ "setCorrectionFactor", w_MotorJoint_setCorrectionFactor },
		{ "getCorrectionFactor", w_MotorJoint_getCorrectionFactor },
	});

	registerType(env, &MouseJoint::type, &Joint::type, {
		{ "setTarget", w_MouseJoint_setTarget },
		{ "getTarget", w_MouseJoint_getTarget },
		{ "setMaxForce", w_MouseJoint_setMaxForce },
		{ "getMaxForce", w_MouseJoint_getMaxForce },
		{ "setFrequency", w_MouseJoint_setFrequency },
		{ "getFrequency", w_MouseJoint_getFrequency },
		{ "setDampingRatio", w_MouseJoint_setDampingRatio },
		{ "getDampingRatio", w_MouseJoint_getDampingRatio },
	});

	registerType(env, &PrismaticJoint::type, &Joint::type, {
		{ "getJointTranslation", w_PrismaticJoint_getJointTranslation },
		{ "getJointSpeed", w_PrismaticJoint_getJointSpeed },
		{ "setMotorEnabled", w_PrismaticJoint_setMotorEnabled },
		{ "isMotorEnabled", w_PrismaticJoint_isMotorEnabled },
		{ "setMaxMotorForce", w_PrismaticJoint_setMaxMotorForce },
		{ "setMotorSpeed", w_PrismaticJoint_setMotorSpeed },
		{ "getMotorSpeed", w_PrismaticJoint_getMotorSpeed },
		{ "getMotorForce", w_PrismaticJoint_getMotorForce },
		{ "getMaxMotorForce", w_PrismaticJoint_getMaxMotorForce },
		{ "setLimitsEnabled", w_PrismaticJoint_setLimitsEnabled },
		{ "areLimitsEnabled", w_PrismaticJoint_areLimitsEnabled },
		{ "setUpperLimit", w_PrismaticJoint_setUpperLimit },
		{ "setLowerLimit", w_PrismaticJoint_setLowerLimit },
		{ "setLimits", w_PrismaticJoint_setLimits },
		{ "getLowerLimit", w_PrismaticJoint_getLowerLimit },
		{ "getUpperLimit", w_PrismaticJoint_getUpperLimit },
		{ "getLimits", w_PrismaticJoint_getLimits },
		{ "getAxis", w_PrismaticJoint_getAxis },
		{ "getReferenceAngle", w_PrismaticJoint_getReferenceAngle },
		{ "hasLimitsEnabled", w_PrismaticJoint_areLimitsEnabled },
	});

	registerType(env, &PulleyJoint::type, &Joint::type, {
		{ "getGroundAnchors", w_PulleyJoint_getGroundAnchors },
		{ "getLengthA", w_PulleyJoint_getLengthA },
		{ "getLengthB", w_PulleyJoint_getLengthB },
		{ "getRatio", w_PulleyJoint_getRatio },
	});

	registerType(env, &RevoluteJoint::type, &Joint::type, {
		{ "getJointAngle", w_RevoluteJoint_getJointAngle },
		{ "getJointSpeed", w_RevoluteJoint_getJointSpeed },
		{ "setMotorEnabled", w_RevoluteJoint_setMotorEnabled },
		{ "isMotorEnabled", w_RevoluteJoint_isMotorEnabled },
		{ "setMaxMotorTorque", w_RevoluteJoint_setMaxMotorTorque },
		{ "setMotorSpeed", w_RevoluteJoint_setMotorSpeed },
		{ "getMotorSpeed", w_RevoluteJoint_getMotorSpeed },
		{ "getMotorTorque", w_RevoluteJoint_getMotorTorque },
		{ "getMaxMotorTorque", w_RevoluteJoint_getMaxMotorTorque },
		{ "setLimitsEnabled", w_RevoluteJoint_setLimitsEnabled },
		{ "areLimitsEnabled", w_RevoluteJoint_areLimitsEnabled },
		{ "setUpperLimit", w_RevoluteJoint_setUpperLimit },
		{ "setLowerLimit", w_RevoluteJoint_setLowerLimit },
		{ "setLimits", w_RevoluteJoint_setLimits },
		{ "getLowerLimit", w_RevoluteJoint_getLowerLimit },
		{ "getUpperLimit", w_RevoluteJoint_getUpperLimit },
		{ "getLimits", w_RevoluteJoint_getLimits },
		{ "getReferenceAngle", w_RevoluteJoint_getReferenceAngle },
		{ "hasLimitsEnabled", w_RevoluteJoint_areLimitsEnabled },
	});

	registerType(env, &RopeJoint::type, &Joint::type, {
		{ "getMaxLength", w_RopeJoint_getMaxLength },
		{ "setMaxLength", w_RopeJoint_setMaxLength },
	});

	registerType(env, &WeldJoint::type, &Joint::type, {
		{ "setFrequency", w_WeldJoint_setFrequency },
		{ "getFrequency", w_WeldJoint_getFrequency },
		{ "setDampingRatio", w_WeldJoint_setDampingRatio },
		{ "getDampingRatio", w_WeldJoint_getDampingRatio },
		{ "getReferenceAngle", w_WeldJoint_getReferenceAngle },
	});

	registerType(env, &WheelJoint::type, &Joint::type, {
		{ "getJointTranslation", w_WheelJoint_getJointTranslation },
		{ "getJointSpeed", w_WheelJoint_getJointSpeed },
		{ "setMotorEnabled", w_WheelJoint_setMotorEnabled },
		{ "isMotorEnabled", w_WheelJoint_isMotorEnabled },
		{ "setMotorSpeed", w_WheelJoint_setMotorSpeed },
		{ "getMotorSpeed", w_WheelJoint_getMotorSpeed },
		{ "setMaxMotorTorque", w_WheelJoint_setMaxMotorTorque },
		{ "getMaxMotorTorque", w_WheelJoint_getMaxMotorTorque },
		{ "getMotorTorque", w_WheelJoint_getMotorTorque },
		{ "setSpringFrequency", w_WheelJoint_setSpringFrequency },
		{ "getSpringFrequency", w_WheelJoint_getSpringFrequency },
		{ "setSpringDampingRatio", w_WheelJoint_setSpringDampingRatio },
		{ "getSpringDampingRatio", w_WheelJoint_getSpringDampingRatio },
		{ "getAxis", w_WheelJoint_getAxis },
	});
}

} // namespace lovejs
