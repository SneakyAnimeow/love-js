/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#ifdef _WIN32
	#ifndef NOMINMAX
		#define NOMINMAX
	#endif
#endif

#include <Jolt/Jolt.h>

#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Math/Float3.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Body/BodyLockMulti.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Constraints/Constraint.h>
#include <Jolt/Physics/Constraints/ConeConstraint.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/SliderConstraint.h>
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace lovejs
{
namespace
{

// ---------------------------------------------------------------------------
// Jolt global initialization (lazy, only on first world creation).
// ---------------------------------------------------------------------------

std::once_flag gJoltInitOnce;

void ensureJoltInitialized()
{
	std::call_once(gJoltInitOnce, []()
	{
		JPH::RegisterDefaultAllocator();
		JPH::Factory::sInstance = new JPH::Factory();
		JPH::RegisterTypes();
	});
}

// ---------------------------------------------------------------------------
// Layers and filters.
//
// Object layers:
//   0..15  -> static bodies on tag 0..15 (NON_MOVING broadphase layer)
//   16..31 -> dynamic / kinematic bodies on tag 0..15 (MOVING broadphase layer)
// ---------------------------------------------------------------------------

const JPH::BroadPhaseLayer kBroadPhaseNonMoving(static_cast<JPH::BroadPhaseLayer::Type>(0));
const JPH::BroadPhaseLayer kBroadPhaseMoving(static_cast<JPH::BroadPhaseLayer::Type>(1));

class BroadPhaseLayerInterfaceImpl final : public JPH::BroadPhaseLayerInterface
{
public:
	JPH::uint GetNumBroadPhaseLayers() const override
	{
		return 2;
	}

	JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const override
	{
		return inLayer < 16 ? kBroadPhaseNonMoving : kBroadPhaseMoving;
	}

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
	const char *GetBroadPhaseLayerName(JPH::BroadPhaseLayer inLayer) const override
	{
		if (inLayer == kBroadPhaseNonMoving)
			return "NON_MOVING";
		if (inLayer == kBroadPhaseMoving)
			return "MOVING";
		return "INVALID";
	}
#endif
};

class ObjectVsBroadPhaseLayerFilterImpl final : public JPH::ObjectVsBroadPhaseLayerFilter
{
public:
	bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2) const override
	{
		if (inLayer1 < 16)
			return inLayer2 == kBroadPhaseMoving;
		return true;
	}
};

class ObjectLayerPairFilterImpl final : public JPH::ObjectLayerPairFilter
{
public:
	explicit ObjectLayerPairFilterImpl(const uint16_t *inTagMask) : mTagMask(inTagMask) {}

	bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::ObjectLayer inLayer2) const override
	{
		if (inLayer1 < 16 && inLayer2 < 16)
			return false;

		const uint16_t bit = static_cast<uint16_t>(1u << (inLayer2 & 15));
		return (mTagMask[inLayer1 & 15] & bit) != 0;
	}

private:
	const uint16_t *mTagMask;
};

class TagObjectLayerFilter final : public JPH::ObjectLayerFilter
{
public:
	explicit TagObjectLayerFilter(uint16_t inTagMask) : mTagMask(inTagMask) {}

	bool ShouldCollide(JPH::ObjectLayer inLayer) const override
	{
		const uint16_t bit = static_cast<uint16_t>(1u << (inLayer & 15));
		return (mTagMask & bit) != 0;
	}

private:
	uint16_t mTagMask;
};

// ---------------------------------------------------------------------------
// Thread-safe contact listener.
// ---------------------------------------------------------------------------

struct ContactEvent
{
	uint8_t type = 0; // 0 = enter, 1 = stay, 2 = exit
	uint32_t bodyA = 0;
	uint32_t bodyB = 0;
	float nx = 0.0f;
	float ny = 0.0f;
	float nz = 0.0f;
	float px = 0.0f;
	float py = 0.0f;
	float pz = 0.0f;
	float depth = 0.0f;
};

class PhysicsContactListener final : public JPH::ContactListener
{
public:
	PhysicsContactListener() = default;
	~PhysicsContactListener() override = default;

	void registerBody(uint32_t inJoltBodyKey, uint32_t inUserBodyId)
	{
		std::lock_guard<std::mutex> lock(mMutex);
		mBodyMap[inJoltBodyKey] = inUserBodyId;
	}

	uint32_t userBodyId(uint32_t inJoltBodyKey) const
	{
		std::lock_guard<std::mutex> lock(mMutex);
		auto it = mBodyMap.find(inJoltBodyKey);
		return it != mBodyMap.end() ? it->second : 0u;
	}

	void drainEvents(std::vector<ContactEvent> &out)
	{
		std::lock_guard<std::mutex> lock(mMutex);
		out.swap(mEvents);
	}

	void clearAll()
	{
		std::lock_guard<std::mutex> lock(mMutex);
		mEvents.clear();
		mBodyMap.clear();
	}

	void OnContactAdded(const JPH::Body &inBody1, const JPH::Body &inBody2, const JPH::ContactManifold &inManifold, JPH::ContactSettings & /*ioSettings*/) override
	{
		recordEvent(0, inBody1, inBody2, inManifold, true);
	}

	void OnContactPersisted(const JPH::Body &inBody1, const JPH::Body &inBody2, const JPH::ContactManifold &inManifold, JPH::ContactSettings & /*ioSettings*/) override
	{
		recordEvent(1, inBody1, inBody2, inManifold, true);
	}

	void OnContactRemoved(const JPH::SubShapeIDPair &inSubShapePair) override
	{
		ContactEvent event;
		event.type = 2;

		std::lock_guard<std::mutex> lock(mMutex);
		event.bodyA = lookupLocked(inSubShapePair.GetBody1ID().GetIndexAndSequenceNumber());
		event.bodyB = lookupLocked(inSubShapePair.GetBody2ID().GetIndexAndSequenceNumber());
		mEvents.push_back(event);
	}

private:
	uint32_t lookupLocked(uint32_t inJoltBodyKey) const
	{
		auto it = mBodyMap.find(inJoltBodyKey);
		return it != mBodyMap.end() ? it->second : 0u;
	}

	void recordEvent(uint8_t inType, const JPH::Body &inBody1, const JPH::Body &inBody2, const JPH::ContactManifold &inManifold, bool inAllowUserDataFallback)
	{
		ContactEvent event;
		event.type = inType;

		const JPH::Vec3 normal = inManifold.mWorldSpaceNormal;
		event.nx = normal.GetX();
		event.ny = normal.GetY();
		event.nz = normal.GetZ();

		JPH::RVec3 contactPoint = inManifold.mBaseOffset;
		if (inManifold.mRelativeContactPointsOn1.size() > 0)
			contactPoint = inManifold.GetWorldSpaceContactPointOn1(0);
		event.px = static_cast<float>(contactPoint.GetX());
		event.py = static_cast<float>(contactPoint.GetY());
		event.pz = static_cast<float>(contactPoint.GetZ());
		event.depth = (std::max)(0.0f, inManifold.mPenetrationDepth);

		std::lock_guard<std::mutex> lock(mMutex);
		event.bodyA = lookupLocked(inBody1.GetID().GetIndexAndSequenceNumber());
		event.bodyB = lookupLocked(inBody2.GetID().GetIndexAndSequenceNumber());
		if (inAllowUserDataFallback)
		{
			if (event.bodyA == 0)
				event.bodyA = static_cast<uint32_t>(inBody1.GetUserData());
			if (event.bodyB == 0)
				event.bodyB = static_cast<uint32_t>(inBody2.GetUserData());
		}
		mEvents.push_back(event);
	}

	mutable std::mutex mMutex;
	std::vector<ContactEvent> mEvents;
	std::unordered_map<uint32_t, uint32_t> mBodyMap; // Jolt BodyID packed key -> our user body id
};

// ---------------------------------------------------------------------------
// Physics world.
// ---------------------------------------------------------------------------

class PhysicsWorld
{
public:
	PhysicsWorld(uint32_t inMaxBodies, uint32_t inMaxBodyPairs, uint32_t inMaxContactConstraints)
		: tagMask{}
		, objectLayerPairFilter(tagMask)
		, tempAllocator(new JPH::TempAllocatorImpl(10u * 1024u * 1024u))
		, jobSystem(new JPH::JobSystemThreadPool(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, (std::max)(1, static_cast<int>(std::thread::hardware_concurrency()) - 1)))
		, physicsSystem(new JPH::PhysicsSystem())
	{
		for (int i = 0; i < 16; ++i)
			tagMask[i] = 0xFFFF;

		physicsSystem->Init(
			inMaxBodies,
			0,
			inMaxBodyPairs,
			inMaxContactConstraints,
			broadPhaseLayerInterface,
			objectVsBroadPhaseLayerFilter,
			objectLayerPairFilter);
		physicsSystem->SetContactListener(&contactListener);
	}

	~PhysicsWorld()
	{
		destroy();
	}

	PhysicsWorld(const PhysicsWorld &) = delete;
	PhysicsWorld &operator=(const PhysicsWorld &) = delete;

	void destroy()
	{
		if (destroyed)
			return;
		destroyed = true;

		if (physicsSystem)
		{
			physicsSystem->SetContactListener(nullptr);

			for (auto &entry : joints)
			{
				if (entry.second)
					physicsSystem->RemoveConstraint(entry.second.GetPtr());
			}
			joints.clear();
			jointBodies.clear();

			JPH::BodyInterface &bodyInterface = physicsSystem->GetBodyInterface();
			for (auto &entry : bodies)
			{
				const JPH::BodyID bodyId = entry.second;
				if (bodyInterface.IsAdded(bodyId))
					bodyInterface.RemoveBody(bodyId);
				bodyInterface.DestroyBody(bodyId);
			}
			bodies.clear();
		}

		contactListener.clearAll();

		physicsSystem.reset();
		jobSystem.reset();
		tempAllocator.reset();
	}

	bool isDestroyed() const
	{
		return destroyed;
	}

	uint32_t userBodyId(const JPH::BodyID &inBodyId) const
	{
		return contactListener.userBodyId(inBodyId.GetIndexAndSequenceNumber());
	}

	uint16_t tagMask[16];
	BroadPhaseLayerInterfaceImpl broadPhaseLayerInterface;
	ObjectVsBroadPhaseLayerFilterImpl objectVsBroadPhaseLayerFilter;
	ObjectLayerPairFilterImpl objectLayerPairFilter;
	PhysicsContactListener contactListener;

	std::unique_ptr<JPH::TempAllocatorImpl> tempAllocator;
	std::unique_ptr<JPH::JobSystemThreadPool> jobSystem;
	std::unique_ptr<JPH::PhysicsSystem> physicsSystem;

	bool destroyed = false;
	uint32_t nextBodyId = 1;
	uint32_t nextJointId = 1;

	std::unordered_map<uint32_t, JPH::BodyID> bodies;
	std::unordered_map<uint32_t, JPH::Ref<JPH::Constraint>> joints;
	std::unordered_map<uint32_t, std::pair<uint32_t, uint32_t>> jointBodies;
};

using WorldPtr = std::shared_ptr<PhysicsWorld>;

// ---------------------------------------------------------------------------
// Small helpers.
// ---------------------------------------------------------------------------

bool readOptionalNumberProp(Napi::Env env, const Napi::Object &obj, const char *name, double &out)
{
	Napi::Value value = obj.Get(name);
	if (value.IsUndefined() || value.IsNull())
		return false;
	if (!value.IsNumber())
		throw Napi::TypeError::New(env, std::string("3D physics: '") + name + "' must be a number");
	out = value.As<Napi::Number>().DoubleValue();
	if (!std::isfinite(out))
		throw Napi::RangeError::New(env, std::string("3D physics: '") + name + "' must be finite");
	return true;
}

float getFloatProp(Napi::Env env, const Napi::Object &obj, const char *name, float inDefault)
{
	double value = inDefault;
	if (!readOptionalNumberProp(env, obj, name, value))
		return inDefault;
	return static_cast<float>(value);
}

bool getBoolProp(Napi::Env env, const Napi::Object &obj, const char *name, bool inDefault)
{
	Napi::Value value = obj.Get(name);
	if (value.IsUndefined() || value.IsNull())
		return inDefault;
	if (!value.IsBoolean())
		throw Napi::TypeError::New(env, std::string("3D physics: '") + name + "' must be a boolean");
	return value.As<Napi::Boolean>().Value();
}

std::string getStringProp(Napi::Env env, const Napi::Object &obj, const char *name, const std::string &inDefault)
{
	Napi::Value value = obj.Get(name);
	if (value.IsUndefined() || value.IsNull())
		return inDefault;
	if (!value.IsString())
		throw Napi::TypeError::New(env, std::string("3D physics: '") + name + "' must be a string");
	return value.As<Napi::String>().Utf8Value();
}

bool readVec3Value(Napi::Env env, Napi::Value value, JPH::Vec3 &out)
{
	if (value.IsUndefined() || value.IsNull())
		return false;
	if (!value.IsObject())
		throw Napi::TypeError::New(env, "3D physics: expected [x, y, z] or { x, y, z }");
	Napi::Object obj = value.As<Napi::Object>();

	Napi::Value vx;
	Napi::Value vy;
	Napi::Value vz;
	if (obj.Has("x") || obj.Has("y") || obj.Has("z"))
	{
		vx = obj.Get("x");
		vy = obj.Get("y");
		vz = obj.Get("z");
	}
	else
	{
		vx = obj.Get(static_cast<uint32_t>(0));
		vy = obj.Get(static_cast<uint32_t>(1));
		vz = obj.Get(static_cast<uint32_t>(2));
	}

	if (!vx.IsNumber() || !vy.IsNumber() || !vz.IsNumber())
		throw Napi::TypeError::New(env, "3D physics: expected [x, y, z] or { x, y, z } of numbers");

	const double x = vx.As<Napi::Number>().DoubleValue();
	const double y = vy.As<Napi::Number>().DoubleValue();
	const double z = vz.As<Napi::Number>().DoubleValue();
	if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
		throw Napi::RangeError::New(env, "3D physics: vector components must be finite");

	out = JPH::Vec3(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
	return true;
}

bool readOptionalVec3Prop(Napi::Env env, const Napi::Object &obj, const char *name, JPH::Vec3 &out)
{
	return readVec3Value(env, obj.Get(name), out);
}

JPH::RVec3 toRVec3(const JPH::Vec3 &v)
{
	return JPH::RVec3(v.GetX(), v.GetY(), v.GetZ());
}

JPH::Vec3 readAxisProp(Napi::Env env, const Napi::Object &obj, const JPH::Vec3 &inDefault)
{
	JPH::Vec3 axis;
	if (!readOptionalVec3Prop(env, obj, "axis", axis))
		return inDefault;
	const float lenSq = axis.LengthSq();
	if (!(lenSq > 1e-12f))
		throw Napi::RangeError::New(env, "3D physics: joint axis must be non-zero");
	return axis.Normalized();
}

JPH::Vec3 perpendicularAxis(const JPH::Vec3 &axis)
{
	JPH::Vec3 normal = axis.Cross(std::fabs(axis.GetY()) < 0.9f ? JPH::Vec3::sAxisY() : JPH::Vec3::sAxisX());
	if (normal.LengthSq() < 1e-12f)
		normal = axis.Cross(JPH::Vec3::sAxisZ());
	return normal.Normalized();
}

JPH::Quat makeNormalizedQuat(float x, float y, float z, float w)
{
	JPH::Quat q(x, y, z, w);
	const float lenSq = q.LengthSq();
	if (!(lenSq > 1e-12f) || !std::isfinite(lenSq))
		return JPH::Quat::sIdentity();
	return q.Normalized();
}

void readFloat32ArrayProp(Napi::Env env, const Napi::Object &obj, const char *name, const float *&outData, size_t &outCount)
{
	Napi::Value value = obj.Get(name);
	if (value.IsUndefined() || value.IsNull())
		throw Napi::TypeError::New(env, std::string("3D physics: '") + name + "' is required");
	if (!value.IsTypedArray() || value.As<Napi::TypedArray>().TypedArrayType() != napi_float32_array)
		throw Napi::TypeError::New(env, std::string("3D physics: '") + name + "' must be a Float32Array");
	Napi::Float32Array array = value.As<Napi::Float32Array>();
	outData = array.Data();
	outCount = array.ElementLength();
}

void readUint32ArrayProp(Napi::Env env, const Napi::Object &obj, const char *name, const uint32_t *&outData, size_t &outCount)
{
	Napi::Value value = obj.Get(name);
	if (value.IsUndefined() || value.IsNull())
		throw Napi::TypeError::New(env, std::string("3D physics: '") + name + "' is required");
	if (!value.IsTypedArray() || value.As<Napi::TypedArray>().TypedArrayType() != napi_uint32_array)
		throw Napi::TypeError::New(env, std::string("3D physics: '") + name + "' must be a Uint32Array");
	Napi::Uint32Array array = value.As<Napi::Uint32Array>();
	outData = array.Data();
	outCount = array.ElementLength();
}

Napi::Array makeNumberTuple3(Napi::Env env, double x, double y, double z)
{
	Napi::Array arr = Napi::Array::New(env, 3);
	arr.Set(static_cast<uint32_t>(0), Napi::Number::New(env, x));
	arr.Set(static_cast<uint32_t>(1), Napi::Number::New(env, y));
	arr.Set(static_cast<uint32_t>(2), Napi::Number::New(env, z));
	return arr;
}

Napi::Array makeNumberTuple4(Napi::Env env, double x, double y, double z, double w)
{
	Napi::Array arr = Napi::Array::New(env, 4);
	arr.Set(static_cast<uint32_t>(0), Napi::Number::New(env, x));
	arr.Set(static_cast<uint32_t>(1), Napi::Number::New(env, y));
	arr.Set(static_cast<uint32_t>(2), Napi::Number::New(env, z));
	arr.Set(static_cast<uint32_t>(3), Napi::Number::New(env, w));
	return arr;
}

float checkFloatArg(Napi::Env env, const Args &args, size_t idx)
{
	const double value = args.checkNumber(idx);
	if (!std::isfinite(value))
		throw Napi::RangeError::New(env, "Expected a finite number");
	return static_cast<float>(value);
}

float optFloatArg(Napi::Env env, const Args &args, size_t idx, float inDefault)
{
	return args.isNoneOrNil(idx) ? inDefault : checkFloatArg(env, args, idx);
}

uint32_t argToBodyId(Napi::Env env, const Args &args, size_t idx)
{
	const double value = args.checkNumber(idx);
	if (!std::isfinite(value) || value < 1.0 || value > 4294967295.0)
		throw Napi::Error::New(env, "Invalid 3D physics body id");
	return static_cast<uint32_t>(value);
}

int checkTagArg(Napi::Env env, const Args &args, size_t idx)
{
	const double value = args.checkNumber(idx);
	if (!std::isfinite(value))
		throw Napi::RangeError::New(env, "Tag must be an integer between 0 and 15");
	const int tag = static_cast<int>(value);
	if (tag < 0 || tag > 15)
		throw Napi::RangeError::New(env, "Tag must be an integer between 0 and 15");
	return tag;
}

uint16_t parseTagMaskArg(Napi::Env env, const Args &args, size_t idx)
{
	if (args.isNoneOrNil(idx))
		return 0xFFFF;
	const double value = args.checkNumber(idx);
	if (!std::isfinite(value))
		throw Napi::RangeError::New(env, "Tag mask must be a finite number");
	if (value <= 0.0)
		return 0;
	if (value >= 65535.0)
		return 0xFFFF;
	return static_cast<uint16_t>(static_cast<uint32_t>(value));
}

uint32_t readBodyIdProp(Napi::Env env, const Napi::Object &obj, const char *name, const char *altName, const char *secondAltName)
{
	Napi::Value value = obj.Get(name);
	if (value.IsUndefined() || value.IsNull())
		value = obj.Get(altName);
	if (value.IsUndefined() || value.IsNull())
		value = obj.Get(secondAltName);
	if (value.IsUndefined() || value.IsNull())
		throw Napi::TypeError::New(env, std::string("addJoint: '") + name + "' is required");
	if (!value.IsNumber())
		throw Napi::TypeError::New(env, std::string("addJoint: '") + name + "' must be a number");
	const double d = value.As<Napi::Number>().DoubleValue();
	if (!std::isfinite(d) || d < 1.0 || d > 4294967295.0)
		throw Napi::RangeError::New(env, std::string("addJoint: invalid '") + name + "'");
	return static_cast<uint32_t>(d);
}

JPH::EMotionType parseMotionType(Napi::Env env, const std::string &s)
{
	if (s == "dynamic")
		return JPH::EMotionType::Dynamic;
	if (s == "kinematic")
		return JPH::EMotionType::Kinematic;
	if (s == "static")
		return JPH::EMotionType::Static;
	throw Napi::Error::New(env, "Invalid motion type: " + s);
}

const char *motionTypeToString(JPH::EMotionType type)
{
	switch (type)
	{
	case JPH::EMotionType::Dynamic:
		return "dynamic";
	case JPH::EMotionType::Kinematic:
		return "kinematic";
	case JPH::EMotionType::Static:
	default:
		return "static";
	}
}

// ---------------------------------------------------------------------------
// World handle (Napi::External<std::shared_ptr<PhysicsWorld>>).
// ---------------------------------------------------------------------------

const char *kWorldHandleKey = "__loveD3PhysicsWorld";

void finalizeWorldPtr(Napi::Env /*env*/, WorldPtr *inPtr)
{
	delete inPtr;
}

WorldPtr *getWorldHolder(Napi::Env env, const Args &args)
{
	Napi::Value self = args.thisValue();
	if (!self.IsObject())
		throw Napi::Error::New(env, "Invalid 3D physics world receiver");

	Napi::Value handle = self.As<Napi::Object>().Get(kWorldHandleKey);
	if (!handle.IsExternal())
		throw Napi::Error::New(env, "Invalid 3D physics world receiver");

	WorldPtr *holder = handle.As<Napi::External<WorldPtr>>().Data();
	if (holder == nullptr || !(*holder))
		throw Napi::Error::New(env, "3D physics world has been destroyed");
	return holder;
}

PhysicsWorld &requireWorld(Napi::Env env, const Args &args)
{
	PhysicsWorld &world = *(*getWorldHolder(env, args));
	if (world.isDestroyed())
		throw Napi::Error::New(env, "3D physics world has been destroyed");
	return world;
}

JPH::BodyID requireBodyId(Napi::Env env, const PhysicsWorld &world, uint32_t inUserBodyId)
{
	auto it = world.bodies.find(inUserBodyId);
	if (it == world.bodies.end())
		throw Napi::Error::New(env, "Invalid 3D physics body id");
	return it->second;
}

void setMethod(Napi::Env env, Napi::Object obj, const char *name, napi_callback cb)
{
	napi_value fn = nullptr;
	napi_status status = napi_create_function(env, name, NAPI_AUTO_LENGTH, cb, nullptr, &fn);
	if (status != napi_ok)
		throw Napi::Error::New(env, std::string("Failed to create function: ") + name);
	status = napi_set_named_property(env, obj, name, fn);
	if (status != napi_ok)
		throw Napi::Error::New(env, std::string("Failed to define function: ") + name);
}

// ---------------------------------------------------------------------------
// Body helper methods.
// ---------------------------------------------------------------------------

JPH::BodyID requireBodyArg(Napi::Env env, PhysicsWorld &world, const Args &args, size_t idx)
{
	return requireBodyId(env, world, argToBodyId(env, args, idx));
}

// ---------------------------------------------------------------------------
// JS wrappers: lifetime, gravity, tags.
// ---------------------------------------------------------------------------

napi_value w_destroy(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		WorldPtr *holder = getWorldHolder(env, args);
		(*holder)->destroy();
		return env.Undefined();
	});
}

napi_value w_isDestroyed(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		WorldPtr *holder = getWorldHolder(env, args);
		return Napi::Boolean::New(env, (*holder)->isDestroyed());
	});
}

napi_value w_step(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);

		double dt = args.checkNumber(0);
		if (!std::isfinite(dt) || dt <= 0.0)
			return env.Undefined();

		// Clamp dt so that each collision step stays at most ~1/60s.
		const double maxDt = 8.0 / 60.0;
		if (dt > maxDt)
			dt = maxDt;

		int steps = 0;
		if (args.length() > 1 && !args.isNoneOrNil(1))
		{
			const double collisionSteps = args.checkNumber(1);
			if (std::isfinite(collisionSteps))
				steps = static_cast<int>(collisionSteps);
		}
		if (steps <= 0)
			steps = (std::max)(1, static_cast<int>(std::ceil(dt * 60.0)));
		if (steps > 8)
			steps = 8;

		world.physicsSystem->Update(
			static_cast<float>(dt),
			steps,
			world.tempAllocator.get(),
			world.jobSystem.get());

		return env.Undefined();
	});
}

napi_value w_setGravity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const float x = checkFloatArg(env, args, 0);
		const float y = checkFloatArg(env, args, 1);
		const float z = checkFloatArg(env, args, 2);
		world.physicsSystem->SetGravity(JPH::Vec3(x, y, z));
		return env.Undefined();
	});
}

napi_value w_getGravity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::Vec3 g = world.physicsSystem->GetGravity();
		return makeNumberTuple3(env, g.GetX(), g.GetY(), g.GetZ());
	});
}

napi_value w_setTagCollision(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const int tagA = checkTagArg(env, args, 0);
		const int tagB = checkTagArg(env, args, 1);
		const bool enabled = args.checkBool(2);

		const uint16_t bitA = static_cast<uint16_t>(1u << tagA);
		const uint16_t bitB = static_cast<uint16_t>(1u << tagB);
		if (enabled)
		{
			world.tagMask[tagA] = static_cast<uint16_t>(world.tagMask[tagA] | bitB);
			world.tagMask[tagB] = static_cast<uint16_t>(world.tagMask[tagB] | bitA);
		}
		else
		{
			world.tagMask[tagA] = static_cast<uint16_t>(world.tagMask[tagA] & static_cast<uint16_t>(~bitB));
			world.tagMask[tagB] = static_cast<uint16_t>(world.tagMask[tagB] & static_cast<uint16_t>(~bitA));
		}
		return env.Undefined();
	});
}

napi_value w_getTagCollision(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const int tagA = checkTagArg(env, args, 0);
		const int tagB = checkTagArg(env, args, 1);
		const uint16_t bitB = static_cast<uint16_t>(1u << tagB);
		return Napi::Boolean::New(env, (world.tagMask[tagA] & bitB) != 0);
	});
}

// ---------------------------------------------------------------------------
// JS wrappers: body creation / removal.
// ---------------------------------------------------------------------------

uint32_t addBodyFromSpec(Napi::Env env, PhysicsWorld &world, const Napi::Object &spec)
{
	const std::string shapeType = getStringProp(env, spec, "shape", "");
	if (shapeType.empty())
		throw Napi::TypeError::New(env, "addBody: 'shape' is required");

	const std::string motionTypeString = getStringProp(env, spec, "motionType", "dynamic");
	JPH::EMotionType motionType = parseMotionType(env, motionTypeString);
	const bool isMeshShape = shapeType == "mesh";
	if (isMeshShape && motionType != JPH::EMotionType::Static)
		motionType = JPH::EMotionType::Static;

	JPH::ShapeSettings::ShapeResult shapeResult;

	if (shapeType == "box")
	{
		const float hx = getFloatProp(env, spec, "hx", 0.5f);
		const float hy = getFloatProp(env, spec, "hy", 0.5f);
		const float hz = getFloatProp(env, spec, "hz", 0.5f);
		if (!(hx > 0.0f) || !(hy > 0.0f) || !(hz > 0.0f))
			throw Napi::RangeError::New(env, "addBody: box half-extents must be positive");
		const float minHalf = (std::min)(hx, (std::min)(hy, hz));
		const float convexRadius = (std::min)(JPH::cDefaultConvexRadius, 0.5f * minHalf);
		JPH::BoxShapeSettings shapeSettings(JPH::Vec3(hx, hy, hz), convexRadius);
		shapeResult = shapeSettings.Create();
	}
	else if (shapeType == "sphere")
	{
		const float radius = getFloatProp(env, spec, "radius", 0.5f);
		if (!(radius > 0.0f))
			throw Napi::RangeError::New(env, "addBody: sphere radius must be positive");
		JPH::SphereShapeSettings shapeSettings(radius);
		shapeResult = shapeSettings.Create();
	}
	else if (shapeType == "capsule")
	{
		const float radius = getFloatProp(env, spec, "radius", 0.5f);
		const float halfHeight = getFloatProp(env, spec, "halfHeight", 0.5f);
		if (!(radius > 0.0f) || !(halfHeight >= 0.0f))
			throw Napi::RangeError::New(env, "addBody: capsule radius must be positive and halfHeight non-negative");
		JPH::CapsuleShapeSettings shapeSettings(halfHeight, radius);
		shapeResult = shapeSettings.Create();
	}
	else if (shapeType == "cylinder")
	{
		const float radius = getFloatProp(env, spec, "radius", 0.5f);
		const float halfHeight = getFloatProp(env, spec, "halfHeight", 0.5f);
		if (!(radius > 0.0f) || !(halfHeight > 0.0f))
			throw Napi::RangeError::New(env, "addBody: cylinder radius and halfHeight must be positive");
		const float minDim = (std::min)(radius, halfHeight);
		const float convexRadius = (std::min)(JPH::cDefaultConvexRadius, 0.5f * minDim);
		JPH::CylinderShapeSettings shapeSettings(halfHeight, radius, convexRadius);
		shapeResult = shapeSettings.Create();
	}
	else if (shapeType == "convex")
	{
		const float *points = nullptr;
		size_t floatCount = 0;
		readFloat32ArrayProp(env, spec, "points", points, floatCount);
		if (floatCount == 0 || (floatCount % 3) != 0)
			throw Napi::RangeError::New(env, "addBody: convex 'points' must contain x,y,z triples");
		const size_t pointCount = floatCount / 3;
		if (pointCount < 4)
			throw Napi::RangeError::New(env, "addBody: convex hull requires at least 4 points");

		std::vector<JPH::Vec3> hullPoints;
		hullPoints.reserve(pointCount);
		for (size_t i = 0; i + 2 < floatCount; i += 3)
			hullPoints.emplace_back(points[i], points[i + 1], points[i + 2]);

		JPH::ConvexHullShapeSettings shapeSettings(hullPoints.data(), static_cast<int>(hullPoints.size()));
		shapeResult = shapeSettings.Create();
	}
	else if (shapeType == "mesh")
	{
		const float *vertices = nullptr;
		size_t vertexFloatCount = 0;
		readFloat32ArrayProp(env, spec, "vertices", vertices, vertexFloatCount);
		if (vertexFloatCount == 0 || (vertexFloatCount % 3) != 0)
			throw Napi::RangeError::New(env, "addBody: mesh 'vertices' must contain x,y,z triples");
		const size_t vertexCount = vertexFloatCount / 3;

		JPH::VertexList vertexList;
		vertexList.reserve(vertexCount);
		for (size_t i = 0; i + 2 < vertexFloatCount; i += 3)
			vertexList.push_back(JPH::Float3(vertices[i], vertices[i + 1], vertices[i + 2]));

		const uint32_t *indices = nullptr;
		size_t indexCount = 0;
		readUint32ArrayProp(env, spec, "indices", indices, indexCount);
		if (indexCount == 0 || (indexCount % 3) != 0)
			throw Napi::RangeError::New(env, "addBody: mesh 'indices' must contain triangle indices");
		if (indexCount / 3 > 0x7FFFFFFF)
			throw Napi::RangeError::New(env, "addBody: mesh has too many triangles");

		JPH::IndexedTriangleList triangleList;
		triangleList.reserve(indexCount / 3);
		for (size_t i = 0; i + 2 < indexCount; i += 3)
		{
			const uint32_t a = indices[i];
			const uint32_t b = indices[i + 1];
			const uint32_t c = indices[i + 2];
			if (a >= vertexCount || b >= vertexCount || c >= vertexCount)
				throw Napi::RangeError::New(env, "addBody: mesh index out of range");
			triangleList.push_back(JPH::IndexedTriangle(a, b, c, 0));
		}

		JPH::MeshShapeSettings shapeSettings(std::move(vertexList), std::move(triangleList));
		shapeResult = shapeSettings.Create();
	}
	else
	{
		throw Napi::Error::New(env, "addBody: unsupported shape type '" + shapeType + "'");
	}

	if (shapeResult.HasError())
		throw Napi::Error::New(env, std::string("addBody: failed to create shape: ") + shapeResult.GetError().c_str());
	if (!shapeResult.IsValid())
		throw Napi::Error::New(env, "addBody: failed to create shape");

	JPH::Ref<JPH::Shape> shape = shapeResult.Get();

	const float x = getFloatProp(env, spec, "x", 0.0f);
	const float y = getFloatProp(env, spec, "y", 0.0f);
	const float z = getFloatProp(env, spec, "z", 0.0f);
	const float qx = getFloatProp(env, spec, "qx", 0.0f);
	const float qy = getFloatProp(env, spec, "qy", 0.0f);
	const float qz = getFloatProp(env, spec, "qz", 0.0f);
	const float qw = getFloatProp(env, spec, "qw", 1.0f);
	const JPH::Quat rotation = makeNormalizedQuat(qx, qy, qz, qw);

	int tag = static_cast<int>(getFloatProp(env, spec, "tag", 0.0f));
	tag = (std::max)(0, (std::min)(15, tag));
	const JPH::ObjectLayer layer = static_cast<JPH::ObjectLayer>((motionType == JPH::EMotionType::Static ? 0 : 16) + tag);

	JPH::BodyCreationSettings bodySettings(
		shape.GetPtr(),
		JPH::RVec3(x, y, z),
		rotation,
		motionType,
		layer);

	bodySettings.mIsSensor = getBoolProp(env, spec, "isSensor", false);
	bodySettings.mFriction = getFloatProp(env, spec, "friction", 0.5f);
	bodySettings.mRestitution = getFloatProp(env, spec, "restitution", 0.0f);
	bodySettings.mLinearDamping = (std::max)(0.0f, getFloatProp(env, spec, "linearDamping", 0.05f));
	bodySettings.mAngularDamping = (std::max)(0.0f, getFloatProp(env, spec, "angularDamping", 0.05f));
	bodySettings.mGravityFactor = getFloatProp(env, spec, "gravityFactor", 1.0f);
	bodySettings.mAllowSleeping = getBoolProp(env, spec, "allowSleeping", true);
	bodySettings.mAllowDynamicOrKinematic = !isMeshShape;

	double mass = 0.0;
	if (readOptionalNumberProp(env, spec, "mass", mass) && motionType == JPH::EMotionType::Dynamic && mass > 0.0)
	{
		bodySettings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
		bodySettings.mMassPropertiesOverride.mMass = static_cast<float>(mass);
	}

	const uint32_t userBodyId = world.nextBodyId;
	bodySettings.mUserData = userBodyId;

	JPH::BodyInterface &bodyInterface = world.physicsSystem->GetBodyInterface();
	const JPH::BodyID bodyId = bodyInterface.CreateAndAddBody(
		bodySettings,
		motionType == JPH::EMotionType::Static ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);

	if (bodyId.IsInvalid())
		throw Napi::Error::New(env, "addBody: failed to create body (too many bodies?)");

	world.nextBodyId = userBodyId + 1;
	world.bodies[userBodyId] = bodyId;
	world.contactListener.registerBody(bodyId.GetIndexAndSequenceNumber(), userBodyId);
	return userBodyId;
}

napi_value w_addBody(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		if (args.length() < 1 || !args[0].IsObject())
			throw Napi::TypeError::New(env, "addBody: spec object expected");
		const uint32_t bodyId = addBodyFromSpec(env, world, args[0].As<Napi::Object>());
		return Napi::Number::New(env, static_cast<double>(bodyId));
	});
}

napi_value w_removeBody(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const uint32_t userBodyId = argToBodyId(env, args, 0);

		auto it = world.bodies.find(userBodyId);
		if (it == world.bodies.end())
			return env.Undefined();

		const JPH::BodyID bodyId = it->second;

		// Remove joints attached to this body first so no constraint dangles.
		for (auto jointIt = world.joints.begin(); jointIt != world.joints.end();)
		{
			auto bodyIt = world.jointBodies.find(jointIt->first);
			if (bodyIt != world.jointBodies.end() &&
				(bodyIt->second.first == userBodyId || bodyIt->second.second == userBodyId))
			{
				if (jointIt->second)
					world.physicsSystem->RemoveConstraint(jointIt->second.GetPtr());
				world.jointBodies.erase(bodyIt);
				jointIt = world.joints.erase(jointIt);
			}
			else
			{
				++jointIt;
			}
		}

		JPH::BodyInterface &bodyInterface = world.physicsSystem->GetBodyInterface();
		if (bodyInterface.IsAdded(bodyId))
			bodyInterface.RemoveBody(bodyId);
		bodyInterface.DestroyBody(bodyId);
		world.bodies.erase(it);
		return env.Undefined();
	});
}

// ---------------------------------------------------------------------------
// JS wrappers: body transforms and velocities.
// ---------------------------------------------------------------------------

napi_value w_setBodyPosition(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float x = checkFloatArg(env, args, 1);
		const float y = checkFloatArg(env, args, 2);
		const float z = checkFloatArg(env, args, 3);
		const bool activate = args.isNoneOrNil(4) ? true : args.checkBool(4);
		world.physicsSystem->GetBodyInterface().SetPosition(
			bodyId,
			JPH::RVec3(x, y, z),
			activate ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
		return env.Undefined();
	});
}

napi_value w_getBodyPosition(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const JPH::RVec3 p = world.physicsSystem->GetBodyInterface().GetPosition(bodyId);
		return makeNumberTuple3(env, p.GetX(), p.GetY(), p.GetZ());
	});
}

napi_value w_setBodyOrientation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float qx = checkFloatArg(env, args, 1);
		const float qy = checkFloatArg(env, args, 2);
		const float qz = checkFloatArg(env, args, 3);
		const float qw = checkFloatArg(env, args, 4);
		const bool activate = args.isNoneOrNil(5) ? true : args.checkBool(5);
		const JPH::Quat rotation = makeNormalizedQuat(qx, qy, qz, qw);
		world.physicsSystem->GetBodyInterface().SetRotation(
			bodyId,
			rotation,
			activate ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
		return env.Undefined();
	});
}

napi_value w_getBodyOrientation(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const JPH::Quat q = world.physicsSystem->GetBodyInterface().GetRotation(bodyId);
		return makeNumberTuple4(env, q.GetX(), q.GetY(), q.GetZ(), q.GetW());
	});
}

napi_value w_setBodyLinearVelocity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float vx = checkFloatArg(env, args, 1);
		const float vy = checkFloatArg(env, args, 2);
		const float vz = checkFloatArg(env, args, 3);
		world.physicsSystem->GetBodyInterface().SetLinearVelocity(bodyId, JPH::Vec3(vx, vy, vz));
		return env.Undefined();
	});
}

napi_value w_getBodyLinearVelocity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const JPH::Vec3 v = world.physicsSystem->GetBodyInterface().GetLinearVelocity(bodyId);
		return makeNumberTuple3(env, v.GetX(), v.GetY(), v.GetZ());
	});
}

napi_value w_setBodyAngularVelocity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float wx = checkFloatArg(env, args, 1);
		const float wy = checkFloatArg(env, args, 2);
		const float wz = checkFloatArg(env, args, 3);
		world.physicsSystem->GetBodyInterface().SetAngularVelocity(bodyId, JPH::Vec3(wx, wy, wz));
		return env.Undefined();
	});
}

napi_value w_getBodyAngularVelocity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const JPH::Vec3 w = world.physicsSystem->GetBodyInterface().GetAngularVelocity(bodyId);
		return makeNumberTuple3(env, w.GetX(), w.GetY(), w.GetZ());
	});
}

// ---------------------------------------------------------------------------
// JS wrappers: forces and impulses.
// ---------------------------------------------------------------------------

napi_value w_applyForce(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float fx = checkFloatArg(env, args, 1);
		const float fy = checkFloatArg(env, args, 2);
		const float fz = checkFloatArg(env, args, 3);
		JPH::BodyInterface &bodyInterface = world.physicsSystem->GetBodyInterface();
		if (args.length() > 4 && !args.isNoneOrNil(4))
		{
			const float px = optFloatArg(env, args, 4, 0.0f);
			const float py = optFloatArg(env, args, 5, 0.0f);
			const float pz = optFloatArg(env, args, 6, 0.0f);
			bodyInterface.AddForce(bodyId, JPH::Vec3(fx, fy, fz), JPH::RVec3(px, py, pz));
		}
		else
		{
			bodyInterface.AddForce(bodyId, JPH::Vec3(fx, fy, fz));
		}
		return env.Undefined();
	});
}

napi_value w_applyImpulse(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float ix = checkFloatArg(env, args, 1);
		const float iy = checkFloatArg(env, args, 2);
		const float iz = checkFloatArg(env, args, 3);
		JPH::BodyInterface &bodyInterface = world.physicsSystem->GetBodyInterface();
		if (args.length() > 4 && !args.isNoneOrNil(4))
		{
			const float px = optFloatArg(env, args, 4, 0.0f);
			const float py = optFloatArg(env, args, 5, 0.0f);
			const float pz = optFloatArg(env, args, 6, 0.0f);
			bodyInterface.AddImpulse(bodyId, JPH::Vec3(ix, iy, iz), JPH::RVec3(px, py, pz));
		}
		else
		{
			bodyInterface.AddImpulse(bodyId, JPH::Vec3(ix, iy, iz));
		}
		return env.Undefined();
	});
}

napi_value w_applyTorque(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float tx = checkFloatArg(env, args, 1);
		const float ty = checkFloatArg(env, args, 2);
		const float tz = checkFloatArg(env, args, 3);
		world.physicsSystem->GetBodyInterface().AddTorque(bodyId, JPH::Vec3(tx, ty, tz));
		return env.Undefined();
	});
}

napi_value w_applyAngularImpulse(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float ix = checkFloatArg(env, args, 1);
		const float iy = checkFloatArg(env, args, 2);
		const float iz = checkFloatArg(env, args, 3);
		world.physicsSystem->GetBodyInterface().AddAngularImpulse(bodyId, JPH::Vec3(ix, iy, iz));
		return env.Undefined();
	});
}

// ---------------------------------------------------------------------------
// JS wrappers: body properties.
// ---------------------------------------------------------------------------

napi_value w_setBodyMotionType(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const JPH::EMotionType motionType = parseMotionType(env, args.checkString(1));

		JPH::BodyInterface &bodyInterface = world.physicsSystem->GetBodyInterface();
		const int tag = static_cast<int>(bodyInterface.GetObjectLayer(bodyId) & 15);

		{
			JPH::BodyLockRead lock(world.physicsSystem->GetBodyLockInterface(), bodyId);
			if (!lock.Succeeded())
				throw Napi::Error::New(env, "Invalid 3D physics body id");
			if (motionType != JPH::EMotionType::Static && !lock.GetBody().CanBeKinematicOrDynamic())
				throw Napi::Error::New(env, "Cannot change motion type: this body's shape must remain static");
		}

		bodyInterface.SetMotionType(
			bodyId,
			motionType,
			motionType == JPH::EMotionType::Static ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
		bodyInterface.SetObjectLayer(
			bodyId,
			static_cast<JPH::ObjectLayer>((motionType == JPH::EMotionType::Static ? 0 : 16) + tag));
		return env.Undefined();
	});
}

napi_value w_getBodyMotionType(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const JPH::EMotionType type = world.physicsSystem->GetBodyInterface().GetMotionType(bodyId);
		return Napi::String::New(env, motionTypeToString(type));
	});
}

napi_value w_setBodySensor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const bool isSensor = args.checkBool(1);
		{
			JPH::BodyLockWrite lock(world.physicsSystem->GetBodyLockInterface(), bodyId);
			if (!lock.Succeeded())
				throw Napi::Error::New(env, "Invalid 3D physics body id");
			lock.GetBody().SetIsSensor(isSensor);
		}
		world.physicsSystem->GetBodyInterface().InvalidateContactCache(bodyId);
		return env.Undefined();
	});
}

napi_value w_isBodySensor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		JPH::BodyLockRead lock(world.physicsSystem->GetBodyLockInterface(), bodyId);
		if (!lock.Succeeded())
			throw Napi::Error::New(env, "Invalid 3D physics body id");
		return Napi::Boolean::New(env, lock.GetBody().IsSensor());
	});
}

napi_value w_setBodyFriction(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float friction = checkFloatArg(env, args, 1);
		world.physicsSystem->GetBodyInterface().SetFriction(bodyId, friction);
		return env.Undefined();
	});
}

napi_value w_getBodyFriction(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float friction = world.physicsSystem->GetBodyInterface().GetFriction(bodyId);
		return Napi::Number::New(env, friction);
	});
}

napi_value w_setBodyRestitution(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float restitution = checkFloatArg(env, args, 1);
		world.physicsSystem->GetBodyInterface().SetRestitution(bodyId, restitution);
		return env.Undefined();
	});
}

napi_value w_getBodyRestitution(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float restitution = world.physicsSystem->GetBodyInterface().GetRestitution(bodyId);
		return Napi::Number::New(env, restitution);
	});
}

napi_value w_setBodyMass(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float newMass = checkFloatArg(env, args, 1);

		bool changed = false;
		if (newMass > 0.0f)
		{
			JPH::BodyLockWrite lock(world.physicsSystem->GetBodyLockInterface(), bodyId);
			if (!lock.Succeeded())
				throw Napi::Error::New(env, "Invalid 3D physics body id");
			JPH::Body &body = lock.GetBody();
			if (body.IsDynamic())
			{
				JPH::MotionProperties *motionProperties = body.GetMotionProperties();
				JPH::MassProperties massProperties = body.GetShape()->GetMassProperties();
				massProperties.ScaleToMass(newMass);
				motionProperties->SetMassProperties(motionProperties->GetAllowedDOFs(), massProperties);
				changed = true;
			}
		}

		if (changed)
			world.physicsSystem->GetBodyInterface().ActivateBody(bodyId);
		return env.Undefined();
	});
}

napi_value w_getBodyMass(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);

		float mass = 0.0f;
		{
			JPH::BodyLockRead lock(world.physicsSystem->GetBodyLockInterface(), bodyId);
			if (!lock.Succeeded())
				throw Napi::Error::New(env, "Invalid 3D physics body id");
			const JPH::MotionProperties *motionProperties = lock.GetBody().GetMotionPropertiesUnchecked();
			if (motionProperties != nullptr)
			{
				const float invMass = motionProperties->GetInverseMassUnchecked();
				if (invMass > 0.0f)
					mass = 1.0f / invMass;
			}
		}
		return Napi::Number::New(env, mass);
	});
}

napi_value w_setBodyGravityFactor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float factor = checkFloatArg(env, args, 1);
		world.physicsSystem->GetBodyInterface().SetGravityFactor(bodyId, factor);
		return env.Undefined();
	});
}

napi_value w_getBodyGravityFactor(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float factor = world.physicsSystem->GetBodyInterface().GetGravityFactor(bodyId);
		return Napi::Number::New(env, factor);
	});
}

napi_value w_setBodyLinearDamping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float damping = (std::max)(0.0f, checkFloatArg(env, args, 1));
		JPH::BodyLockWrite lock(world.physicsSystem->GetBodyLockInterface(), bodyId);
		if (!lock.Succeeded())
			throw Napi::Error::New(env, "Invalid 3D physics body id");
		JPH::MotionProperties *motionProperties = lock.GetBody().GetMotionPropertiesUnchecked();
		if (motionProperties != nullptr)
			motionProperties->SetLinearDamping(damping);
		return env.Undefined();
	});
}

napi_value w_getBodyLinearDamping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		float damping = 0.0f;
		{
			JPH::BodyLockRead lock(world.physicsSystem->GetBodyLockInterface(), bodyId);
			if (!lock.Succeeded())
				throw Napi::Error::New(env, "Invalid 3D physics body id");
			const JPH::MotionProperties *motionProperties = lock.GetBody().GetMotionPropertiesUnchecked();
			if (motionProperties != nullptr)
				damping = motionProperties->GetLinearDamping();
		}
		return Napi::Number::New(env, damping);
	});
}

napi_value w_setBodyAngularDamping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const float damping = (std::max)(0.0f, checkFloatArg(env, args, 1));
		JPH::BodyLockWrite lock(world.physicsSystem->GetBodyLockInterface(), bodyId);
		if (!lock.Succeeded())
			throw Napi::Error::New(env, "Invalid 3D physics body id");
		JPH::MotionProperties *motionProperties = lock.GetBody().GetMotionPropertiesUnchecked();
		if (motionProperties != nullptr)
			motionProperties->SetAngularDamping(damping);
		return env.Undefined();
	});
}

napi_value w_getBodyAngularDamping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		float damping = 0.0f;
		{
			JPH::BodyLockRead lock(world.physicsSystem->GetBodyLockInterface(), bodyId);
			if (!lock.Succeeded())
				throw Napi::Error::New(env, "Invalid 3D physics body id");
			const JPH::MotionProperties *motionProperties = lock.GetBody().GetMotionPropertiesUnchecked();
			if (motionProperties != nullptr)
				damping = motionProperties->GetAngularDamping();
		}
		return Napi::Number::New(env, damping);
	});
}

napi_value w_setBodyAwake(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const bool awake = args.checkBool(1);
		JPH::BodyInterface &bodyInterface = world.physicsSystem->GetBodyInterface();
		if (awake)
			bodyInterface.ActivateBody(bodyId);
		else
			bodyInterface.DeactivateBody(bodyId);
		return env.Undefined();
	});
}

napi_value w_isBodyAwake(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		return Napi::Boolean::New(env, world.physicsSystem->GetBodyInterface().IsActive(bodyId));
	});
}

napi_value w_setBodyTag(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const double tagValue = args.checkNumber(1);
		if (!std::isfinite(tagValue))
			throw Napi::RangeError::New(env, "Tag must be an integer between 0 and 15");
		int tag = static_cast<int>(tagValue);
		tag = (std::max)(0, (std::min)(15, tag));

		JPH::BodyInterface &bodyInterface = world.physicsSystem->GetBodyInterface();
		const JPH::EMotionType motionType = bodyInterface.GetMotionType(bodyId);
		const JPH::ObjectLayer layer = static_cast<JPH::ObjectLayer>((motionType == JPH::EMotionType::Static ? 0 : 16) + tag);
		bodyInterface.SetObjectLayer(bodyId, layer);
		return env.Undefined();
	});
}

napi_value w_getBodyTag(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const JPH::BodyID bodyId = requireBodyArg(env, world, args, 0);
		const int layer = static_cast<int>(world.physicsSystem->GetBodyInterface().GetObjectLayer(bodyId));
		return Napi::Number::New(env, layer & 15);
	});
}

// ---------------------------------------------------------------------------
// JS wrappers: queries (raycast / overlap).
// ---------------------------------------------------------------------------

struct RayHitInfo
{
	uint32_t bodyId = 0;
	float fraction = 0.0f;
	JPH::RVec3 position;
	JPH::Vec3 normal;
};

bool resolveRayHit(const PhysicsWorld &world, const JPH::RRayCast &ray, const JPH::RayCastResult &hit, RayHitInfo &out)
{
	const JPH::RVec3 hitPosition = ray.GetPointOnRay(hit.mFraction);
	JPH::Vec3 normal = JPH::Vec3::sZero();
	{
		JPH::BodyLockRead lock(world.physicsSystem->GetBodyLockInterface(), hit.mBodyID);
		if (!lock.Succeeded())
			return false;
		normal = lock.GetBody().GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, hitPosition);
	}

	out.bodyId = world.userBodyId(hit.mBodyID);
	out.fraction = hit.mFraction;
	out.position = hitPosition;
	out.normal = normal;
	return true;
}

Napi::Object rayHitToJs(Napi::Env env, const RayHitInfo &hit)
{
	Napi::Object obj = Napi::Object::New(env);
	obj.Set("bodyId", Napi::Number::New(env, static_cast<double>(hit.bodyId)));
	obj.Set("fraction", Napi::Number::New(env, static_cast<double>(hit.fraction)));
	obj.Set("x", Napi::Number::New(env, static_cast<double>(hit.position.GetX())));
	obj.Set("y", Napi::Number::New(env, static_cast<double>(hit.position.GetY())));
	obj.Set("z", Napi::Number::New(env, static_cast<double>(hit.position.GetZ())));
	obj.Set("nx", Napi::Number::New(env, static_cast<double>(hit.normal.GetX())));
	obj.Set("ny", Napi::Number::New(env, static_cast<double>(hit.normal.GetY())));
	obj.Set("nz", Napi::Number::New(env, static_cast<double>(hit.normal.GetZ())));
	return obj;
}

bool buildRay(const Args &args, JPH::RRayCast &outRay)
{
	const double ox = args.checkNumber(0);
	const double oy = args.checkNumber(1);
	const double oz = args.checkNumber(2);
	const double dx = args.checkNumber(3);
	const double dy = args.checkNumber(4);
	const double dz = args.checkNumber(5);
	const double maxDist = args.optNumber(6, 1000.0);
	if (!std::isfinite(dx) || !std::isfinite(dy) || !std::isfinite(dz) ||
		!std::isfinite(maxDist) || maxDist <= 0.0)
		return false;

	const double lenSq = dx * dx + dy * dy + dz * dz;
	if (!(lenSq > 1e-24))
		return false;
	const double invLen = 1.0 / std::sqrt(lenSq);
	const double scale = maxDist * invLen;
	const JPH::Vec3 direction(
		static_cast<float>(dx * scale),
		static_cast<float>(dy * scale),
		static_cast<float>(dz * scale));
	outRay = JPH::RRayCast(
		JPH::RVec3(static_cast<float>(ox), static_cast<float>(oy), static_cast<float>(oz)),
		direction);
	return true;
}

napi_value w_raycast(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);

		JPH::RRayCast ray;
		if (!buildRay(args, ray))
			return env.Null();
		const uint16_t tagMask = parseTagMaskArg(env, args, 7);

		JPH::BroadPhaseLayerFilter broadPhaseFilter;
		TagObjectLayerFilter objectFilter(tagMask);
		JPH::RayCastResult hit;
		if (!world.physicsSystem->GetNarrowPhaseQuery().CastRay(ray, hit, broadPhaseFilter, objectFilter))
			return env.Null();

		RayHitInfo hitInfo;
		if (!resolveRayHit(world, ray, hit, hitInfo))
			return env.Null();
		return rayHitToJs(env, hitInfo);
	});
}

napi_value w_raycastAll(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);

		JPH::RRayCast ray;
		if (!buildRay(args, ray))
			return Napi::Array::New(env, 0);
		const uint16_t tagMask = parseTagMaskArg(env, args, 7);

		JPH::BroadPhaseLayerFilter broadPhaseFilter;
		TagObjectLayerFilter objectFilter(tagMask);
		JPH::AllHitCollisionCollector<JPH::CastRayCollector> collector;
		world.physicsSystem->GetNarrowPhaseQuery().CastRay(
			ray,
			JPH::RayCastSettings(),
			collector,
			broadPhaseFilter,
			objectFilter);
		collector.Sort();

		Napi::Array results = Napi::Array::New(env);
		uint32_t index = 0;
		for (const JPH::RayCastResult &hit : collector.mHits)
		{
			RayHitInfo hitInfo;
			if (!resolveRayHit(world, ray, hit, hitInfo))
				continue;
			results.Set(index++, rayHitToJs(env, hitInfo));
		}
		return results;
	});
}

Napi::Array collideHitsToBodyIds(Napi::Env env, const PhysicsWorld &world, const JPH::Array<JPH::CollideShapeResult> &hits)
{
	Napi::Array results = Napi::Array::New(env);
	std::unordered_set<uint32_t> seen;
	uint32_t index = 0;
	for (const JPH::CollideShapeResult &hit : hits)
	{
		const uint32_t bodyId = world.userBodyId(hit.mBodyID2);
		if (bodyId == 0)
			continue;
		if (!seen.insert(bodyId).second)
			continue;
		results.Set(index++, Napi::Number::New(env, static_cast<double>(bodyId)));
	}
	return results;
}

napi_value w_overlapSphere(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const float x = checkFloatArg(env, args, 0);
		const float y = checkFloatArg(env, args, 1);
		const float z = checkFloatArg(env, args, 2);
		const float radius = checkFloatArg(env, args, 3);
		if (!(radius > 0.0f))
			throw Napi::RangeError::New(env, "overlapSphere: radius must be positive");
		const uint16_t tagMask = parseTagMaskArg(env, args, 4);

		JPH::SphereShape shape(radius);
		JPH::CollideShapeSettings settings;
		JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> collector;
		JPH::BroadPhaseLayerFilter broadPhaseFilter;
		TagObjectLayerFilter objectFilter(tagMask);
		const JPH::RMat44 transform = JPH::RMat44::sTranslation(JPH::RVec3(x, y, z));
		world.physicsSystem->GetNarrowPhaseQuery().CollideShape(
			&shape,
			JPH::Vec3::sReplicate(1.0f),
			transform,
			settings,
			JPH::RVec3::sZero(),
			collector,
			broadPhaseFilter,
			objectFilter);

		return collideHitsToBodyIds(env, world, collector.mHits);
	});
}

napi_value w_overlapBox(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const float x = checkFloatArg(env, args, 0);
		const float y = checkFloatArg(env, args, 1);
		const float z = checkFloatArg(env, args, 2);
		const float hx = checkFloatArg(env, args, 3);
		const float hy = checkFloatArg(env, args, 4);
		const float hz = checkFloatArg(env, args, 5);
		if (!(hx > 0.0f) || !(hy > 0.0f) || !(hz > 0.0f))
			throw Napi::RangeError::New(env, "overlapBox: half-extents must be positive");
		const float qx = optFloatArg(env, args, 6, 0.0f);
		const float qy = optFloatArg(env, args, 7, 0.0f);
		const float qz = optFloatArg(env, args, 8, 0.0f);
		const float qw = optFloatArg(env, args, 9, 1.0f);
		const uint16_t tagMask = parseTagMaskArg(env, args, 10);

		const float minHalf = (std::min)(hx, (std::min)(hy, hz));
		const float convexRadius = (std::min)(JPH::cDefaultConvexRadius, 0.5f * minHalf);
		JPH::BoxShape shape(JPH::Vec3(hx, hy, hz), convexRadius);
		JPH::Quat rotation = makeNormalizedQuat(qx, qy, qz, qw);

		JPH::CollideShapeSettings settings;
		JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> collector;
		JPH::BroadPhaseLayerFilter broadPhaseFilter;
		TagObjectLayerFilter objectFilter(tagMask);
		const JPH::RMat44 transform = JPH::RMat44::sRotationTranslation(rotation, JPH::RVec3(x, y, z));
		world.physicsSystem->GetNarrowPhaseQuery().CollideShape(
			&shape,
			JPH::Vec3::sReplicate(1.0f),
			transform,
			settings,
			JPH::RVec3::sZero(),
			collector,
			broadPhaseFilter,
			objectFilter);

		return collideHitsToBodyIds(env, world, collector.mHits);
	});
}

// ---------------------------------------------------------------------------
// JS wrappers: joints.
// ---------------------------------------------------------------------------

uint32_t addJointFromSpec(Napi::Env env, PhysicsWorld &world, const Napi::Object &spec)
{
	const std::string type = getStringProp(env, spec, "type", "");
	if (type.empty())
		throw Napi::TypeError::New(env, "addJoint: 'type' is required");

	const uint32_t userBodyA = readBodyIdProp(env, spec, "bodyA", "body1", "idA");
	const uint32_t userBodyB = readBodyIdProp(env, spec, "bodyB", "body2", "idB");
	const JPH::BodyID bodyIdA = requireBodyId(env, world, userBodyA);
	const JPH::BodyID bodyIdB = requireBodyId(env, world, userBodyB);
	if (bodyIdA == bodyIdB)
		throw Napi::Error::New(env, "addJoint: bodies must be different");

	JPH::Ref<JPH::TwoBodyConstraintSettings> settings;

	if (type == "weld")
	{
		JPH::FixedConstraintSettings *weldSettings = new JPH::FixedConstraintSettings();
		weldSettings->mSpace = JPH::EConstraintSpace::WorldSpace;
		JPH::Vec3 anchorA;
		if (readOptionalVec3Prop(env, spec, "anchorA", anchorA))
		{
			weldSettings->mAutoDetectPoint = false;
			weldSettings->mPoint1 = toRVec3(anchorA);
			JPH::Vec3 anchorB;
			if (readOptionalVec3Prop(env, spec, "anchorB", anchorB))
				weldSettings->mPoint2 = toRVec3(anchorB);
			else
				weldSettings->mPoint2 = weldSettings->mPoint1;
		}
		else
		{
			weldSettings->mAutoDetectPoint = true;
		}
		settings = weldSettings;
	}
	else
	{
		JPH::Vec3 anchorAValue;
		JPH::Vec3 anchorBValue;
		const bool hasAnchorA = readOptionalVec3Prop(env, spec, "anchorA", anchorAValue);
		const bool hasAnchorB = readOptionalVec3Prop(env, spec, "anchorB", anchorBValue);

		JPH::BodyInterface &bodyInterface = world.physicsSystem->GetBodyInterface();
		const JPH::RVec3 bodyAPosition = bodyInterface.GetPosition(bodyIdA);
		const JPH::RVec3 bodyBPosition = bodyInterface.GetPosition(bodyIdB);
		const JPH::RVec3 point1 = hasAnchorA ? toRVec3(anchorAValue) : bodyAPosition;
		const bool isBall = type == "ball" || type == "point";
		const JPH::RVec3 point2 = hasAnchorB
			? toRVec3(anchorBValue)
			: (isBall || hasAnchorA ? point1 : bodyBPosition);

		if (isBall)
		{
			JPH::PointConstraintSettings *ballSettings = new JPH::PointConstraintSettings();
			ballSettings->mSpace = JPH::EConstraintSpace::WorldSpace;
			ballSettings->mPoint1 = point1;
			ballSettings->mPoint2 = point2;
			settings = ballSettings;
		}
		else if (type == "hinge")
		{
			JPH::HingeConstraintSettings *hingeSettings = new JPH::HingeConstraintSettings();
			hingeSettings->mSpace = JPH::EConstraintSpace::WorldSpace;
			hingeSettings->mPoint1 = point1;
			hingeSettings->mPoint2 = point2;
			const JPH::Vec3 axis = readAxisProp(env, spec, JPH::Vec3::sAxisY());
			hingeSettings->mHingeAxis1 = axis;
			hingeSettings->mHingeAxis2 = axis;
			const JPH::Vec3 normal = perpendicularAxis(axis);
			hingeSettings->mNormalAxis1 = normal;
			hingeSettings->mNormalAxis2 = normal;

			double minValue = 0.0;
			double maxValue = 0.0;
			if (readOptionalNumberProp(env, spec, "minLimit", minValue))
				hingeSettings->mLimitsMin = static_cast<float>((std::max)(-static_cast<double>(JPH::JPH_PI), (std::min)(0.0, minValue)));
			if (readOptionalNumberProp(env, spec, "maxLimit", maxValue))
				hingeSettings->mLimitsMax = static_cast<float>((std::min)(static_cast<double>(JPH::JPH_PI), (std::max)(0.0, maxValue)));
			settings = hingeSettings;
		}
		else if (type == "slider")
		{
			JPH::SliderConstraintSettings *sliderSettings = new JPH::SliderConstraintSettings();
			sliderSettings->mSpace = JPH::EConstraintSpace::WorldSpace;
			sliderSettings->mPoint1 = point1;
			sliderSettings->mPoint2 = point2;
			const JPH::Vec3 axis = readAxisProp(env, spec, JPH::Vec3::sAxisX());
			sliderSettings->mSliderAxis1 = axis;
			sliderSettings->mSliderAxis2 = axis;
			const JPH::Vec3 normal = perpendicularAxis(axis);
			sliderSettings->mNormalAxis1 = normal;
			sliderSettings->mNormalAxis2 = normal;

			double minValue = 0.0;
			double maxValue = 0.0;
			const bool hasMin = readOptionalNumberProp(env, spec, "minLimit", minValue);
			const bool hasMax = readOptionalNumberProp(env, spec, "maxLimit", maxValue);
			if (hasMin)
				sliderSettings->mLimitsMin = static_cast<float>((std::min)(0.0, minValue));
			if (hasMax)
				sliderSettings->mLimitsMax = static_cast<float>((std::max)(0.0, maxValue));
			settings = sliderSettings;
		}
		else if (type == "distance")
		{
			JPH::DistanceConstraintSettings *distanceSettings = new JPH::DistanceConstraintSettings();
			distanceSettings->mSpace = JPH::EConstraintSpace::WorldSpace;
			distanceSettings->mPoint1 = point1;
			distanceSettings->mPoint2 = point2;
			double minValue = 0.0;
			double maxValue = 0.0;
			const bool hasMin = readOptionalNumberProp(env, spec, "minDistance", minValue);
			const bool hasMax = readOptionalNumberProp(env, spec, "maxDistance", maxValue);
			if (hasMin && hasMax && minValue > maxValue)
				std::swap(minValue, maxValue);
			if (hasMin)
				distanceSettings->mMinDistance = static_cast<float>(minValue);
			if (hasMax)
				distanceSettings->mMaxDistance = static_cast<float>(maxValue);
			settings = distanceSettings;
		}
		else if (type == "cone")
		{
			JPH::ConeConstraintSettings *coneSettings = new JPH::ConeConstraintSettings();
			coneSettings->mSpace = JPH::EConstraintSpace::WorldSpace;
			coneSettings->mPoint1 = point1;
			coneSettings->mPoint2 = point2;
			const JPH::Vec3 axis = readAxisProp(env, spec, JPH::Vec3::sAxisX());
			coneSettings->mTwistAxis1 = axis;
			coneSettings->mTwistAxis2 = axis;
			double halfAngle = 0.0;
			if (readOptionalNumberProp(env, spec, "halfConeAngle", halfAngle))
				coneSettings->mHalfConeAngle = static_cast<float>((std::max)(0.0, (std::min)(static_cast<double>(JPH::JPH_PI), halfAngle)));
			settings = coneSettings;
		}
		else
		{
			throw Napi::Error::New(env, "addJoint: unsupported joint type '" + type + "'");
		}
	}

	JPH::Ref<JPH::Constraint> constraint;
	{
		JPH::BodyID bodyIds[2] = { bodyIdA, bodyIdB };
		JPH::BodyLockMultiWrite lock(world.physicsSystem->GetBodyLockInterface(), bodyIds, 2);
		JPH::Body *bodyA = lock.GetBody(0);
		JPH::Body *bodyB = lock.GetBody(1);
		if (bodyA == nullptr || bodyB == nullptr)
			throw Napi::Error::New(env, "addJoint: failed to lock bodies");
		constraint = settings->Create(*bodyA, *bodyB);
	}

	if (!constraint)
		throw Napi::Error::New(env, "addJoint: failed to create constraint");

	world.physicsSystem->AddConstraint(constraint.GetPtr());
	const uint32_t jointId = world.nextJointId++;
	world.joints[jointId] = constraint;
	world.jointBodies[jointId] = std::make_pair(userBodyA, userBodyB);
	return jointId;
}

napi_value w_addJoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		if (args.length() < 1 || !args[0].IsObject())
			throw Napi::TypeError::New(env, "addJoint: spec object expected");
		const uint32_t jointId = addJointFromSpec(env, world, args[0].As<Napi::Object>());
		return Napi::Number::New(env, static_cast<double>(jointId));
	});
}

napi_value w_removeJoint(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);
		const double jointValue = args.checkNumber(0);
		if (!std::isfinite(jointValue) || jointValue < 1.0 || jointValue > 4294967295.0)
			return env.Undefined();
		const uint32_t jointId = static_cast<uint32_t>(jointValue);

		auto it = world.joints.find(jointId);
		if (it == world.joints.end())
			return env.Undefined();
		if (it->second)
			world.physicsSystem->RemoveConstraint(it->second.GetPtr());
		world.joints.erase(it);
		world.jointBodies.erase(jointId);
		return env.Undefined();
	});
}

// ---------------------------------------------------------------------------
// JS wrappers: events.
// ---------------------------------------------------------------------------

napi_value w_drainEvents(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);
		PhysicsWorld &world = requireWorld(env, args);

		std::vector<ContactEvent> events;
		world.contactListener.drainEvents(events);

		Napi::Array result = Napi::Array::New(env, events.size());
		for (size_t i = 0; i < events.size(); ++i)
		{
			const ContactEvent &event = events[i];
			const char *typeName = event.type == 0 ? "enter" : (event.type == 1 ? "stay" : "exit");
			Napi::Object obj = Napi::Object::New(env);
			obj.Set("type", Napi::String::New(env, typeName));
			obj.Set("bodyA", Napi::Number::New(env, static_cast<double>(event.bodyA)));
			obj.Set("bodyB", Napi::Number::New(env, static_cast<double>(event.bodyB)));
			obj.Set("nx", Napi::Number::New(env, static_cast<double>(event.nx)));
			obj.Set("ny", Napi::Number::New(env, static_cast<double>(event.ny)));
			obj.Set("nz", Napi::Number::New(env, static_cast<double>(event.nz)));
			obj.Set("px", Napi::Number::New(env, static_cast<double>(event.px)));
			obj.Set("py", Napi::Number::New(env, static_cast<double>(event.py)));
			obj.Set("pz", Napi::Number::New(env, static_cast<double>(event.pz)));
			obj.Set("depth", Napi::Number::New(env, static_cast<double>(event.depth)));
			result.Set(static_cast<uint32_t>(i), obj);
		}
		return result;
	});
}

// ---------------------------------------------------------------------------
// Module entry: createWorld.
// ---------------------------------------------------------------------------

uint32_t parseCapacityOption(Napi::Env env, const Napi::Object &opts, const char *name, uint32_t inDefault, uint32_t inMin, uint32_t inMax)
{
	double value = inDefault;
	if (!readOptionalNumberProp(env, opts, name, value))
		return inDefault;
	if (value < static_cast<double>(inMin))
		return inMin;
	if (value > static_cast<double>(inMax))
		return inMax;
	return static_cast<uint32_t>(value);
}

napi_value w_createWorld(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value
	{
		Args args(rawEnv, info);

		uint32_t maxBodies = 4096;
		uint32_t maxBodyPairs = 8192;
		uint32_t maxContactConstraints = 4096;
		JPH::Vec3 gravity(0.0f, -9.81f, 0.0f);
		bool hasGravity = false;
		bool allowSleep = true;
		bool hasAllowSleep = false;

		if (args.length() > 0 && !args.isNoneOrNil(0))
		{
			if (!args[0].IsObject())
				throw Napi::TypeError::New(env, "createWorld: options must be an object");
			Napi::Object opts = args[0].As<Napi::Object>();
			maxBodies = parseCapacityOption(env, opts, "maxBodies", maxBodies, 1u, 8388608u);
			maxBodyPairs = parseCapacityOption(env, opts, "maxBodyPairs", maxBodyPairs, 1u, 4194304u);
			maxContactConstraints = parseCapacityOption(env, opts, "maxContactConstraints", maxContactConstraints, 1u, 4194304u);

			Napi::Value gravityValue = opts.Get("gravity");
			if (!gravityValue.IsUndefined() && !gravityValue.IsNull())
			{
				readVec3Value(env, gravityValue, gravity);
				hasGravity = true;
			}

			Napi::Value allowSleepValue = opts.Get("allowSleep");
			if (!allowSleepValue.IsUndefined() && !allowSleepValue.IsNull())
			{
				if (!allowSleepValue.IsBoolean())
					throw Napi::TypeError::New(env, "createWorld: 'allowSleep' must be a boolean");
				allowSleep = allowSleepValue.As<Napi::Boolean>().Value();
				hasAllowSleep = true;
			}
		}

		ensureJoltInitialized();

		WorldPtr world = std::make_shared<PhysicsWorld>(maxBodies, maxBodyPairs, maxContactConstraints);
		if (hasGravity)
			world->physicsSystem->SetGravity(gravity);
		if (hasAllowSleep)
		{
			JPH::PhysicsSettings settings = world->physicsSystem->GetPhysicsSettings();
			settings.mAllowSleeping = allowSleep;
			world->physicsSystem->SetPhysicsSettings(settings);
		}

		Napi::Object obj = Napi::Object::New(env);
		Napi::External<WorldPtr> handle = Napi::External<WorldPtr>::New(env, new WorldPtr(world), finalizeWorldPtr);
		{
			napi_property_descriptor desc = {};
			desc.utf8name = kWorldHandleKey;
			desc.value = handle;
			desc.attributes = napi_default;
			if (napi_define_properties(env, obj, 1, &desc) != napi_ok)
				throw Napi::Error::New(env, "Failed to initialize 3D physics world handle");
		}

		setMethod(env, obj, "step", w_step);
		setMethod(env, obj, "destroy", w_destroy);
		setMethod(env, obj, "isDestroyed", w_isDestroyed);
		setMethod(env, obj, "setGravity", w_setGravity);
		setMethod(env, obj, "getGravity", w_getGravity);
		setMethod(env, obj, "setTagCollision", w_setTagCollision);
		setMethod(env, obj, "getTagCollision", w_getTagCollision);
		setMethod(env, obj, "addBody", w_addBody);
		setMethod(env, obj, "removeBody", w_removeBody);
		setMethod(env, obj, "setBodyPosition", w_setBodyPosition);
		setMethod(env, obj, "getBodyPosition", w_getBodyPosition);
		setMethod(env, obj, "setBodyOrientation", w_setBodyOrientation);
		setMethod(env, obj, "getBodyOrientation", w_getBodyOrientation);
		setMethod(env, obj, "setBodyLinearVelocity", w_setBodyLinearVelocity);
		setMethod(env, obj, "getBodyLinearVelocity", w_getBodyLinearVelocity);
		setMethod(env, obj, "setBodyAngularVelocity", w_setBodyAngularVelocity);
		setMethod(env, obj, "getBodyAngularVelocity", w_getBodyAngularVelocity);
		setMethod(env, obj, "applyForce", w_applyForce);
		setMethod(env, obj, "applyImpulse", w_applyImpulse);
		setMethod(env, obj, "applyTorque", w_applyTorque);
		setMethod(env, obj, "applyAngularImpulse", w_applyAngularImpulse);
		setMethod(env, obj, "setBodyMotionType", w_setBodyMotionType);
		setMethod(env, obj, "getBodyMotionType", w_getBodyMotionType);
		setMethod(env, obj, "setBodySensor", w_setBodySensor);
		setMethod(env, obj, "isBodySensor", w_isBodySensor);
		setMethod(env, obj, "setBodyFriction", w_setBodyFriction);
		setMethod(env, obj, "getBodyFriction", w_getBodyFriction);
		setMethod(env, obj, "setBodyRestitution", w_setBodyRestitution);
		setMethod(env, obj, "getBodyRestitution", w_getBodyRestitution);
		setMethod(env, obj, "setBodyMass", w_setBodyMass);
		setMethod(env, obj, "getBodyMass", w_getBodyMass);
		setMethod(env, obj, "setBodyGravityFactor", w_setBodyGravityFactor);
		setMethod(env, obj, "getBodyGravityFactor", w_getBodyGravityFactor);
		setMethod(env, obj, "setBodyLinearDamping", w_setBodyLinearDamping);
		setMethod(env, obj, "getBodyLinearDamping", w_getBodyLinearDamping);
		setMethod(env, obj, "setBodyAngularDamping", w_setBodyAngularDamping);
		setMethod(env, obj, "getBodyAngularDamping", w_getBodyAngularDamping);
		setMethod(env, obj, "setBodyAwake", w_setBodyAwake);
		setMethod(env, obj, "isBodyAwake", w_isBodyAwake);
		setMethod(env, obj, "setBodyTag", w_setBodyTag);
		setMethod(env, obj, "getBodyTag", w_getBodyTag);
		setMethod(env, obj, "raycast", w_raycast);
		setMethod(env, obj, "raycastAll", w_raycastAll);
		setMethod(env, obj, "overlapSphere", w_overlapSphere);
		setMethod(env, obj, "overlapBox", w_overlapBox);
		setMethod(env, obj, "addJoint", w_addJoint);
		setMethod(env, obj, "removeJoint", w_removeJoint);
		setMethod(env, obj, "drainEvents", w_drainEvents);

		return obj;
	});
}

} // namespace

Napi::Object openD3Physics(Napi::Env env)
{
	return registerModule(env, nullptr, "_d3physics", {
		{ "createWorld", w_createWorld },
	});
}

} // namespace lovejs
