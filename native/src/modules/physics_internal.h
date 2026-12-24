/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#pragma once

#include "js_runtime.h"
#include "js_marshal.h"
#include "js_reference.h"

#include "modules/physics/box2d/Physics.h"

namespace lovejs
{

inline love::physics::box2d::Physics *physicsInstance()
{
	return love::Module::getInstance<love::physics::box2d::Physics>(love::Module::M_PHYSICS);
}

inline Napi::Value pushScriptRef(Napi::Env env, love::ScriptRef *ref)
{
	if (!ref)
		return env.Null();
	auto *jsRef = dynamic_cast<JsReference *>(ref);
	if (!jsRef || !jsRef->isValid())
		return env.Null();
	return jsRef->getValue();
}

void registerPhysicsCoreTypes(Napi::Env env);
void registerPhysicsShapeTypes(Napi::Env env);
void registerPhysicsJointTypes(Napi::Env env);

} // namespace lovejs
