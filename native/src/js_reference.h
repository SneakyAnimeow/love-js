/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#pragma once

#include <napi.h>
#include "common/ScriptRef.h"

namespace lovejs
{

struct EnvState;

class JsReference : public love::ScriptRef
{
public:
	JsReference(Napi::Env env, Napi::Value value);
	~JsReference() override;

	Napi::Value getValue() const;
	Napi::Env getEnv() const { return Napi::Env(env); }
	bool isValid() const { return env != nullptr && ref != nullptr; }

	// Called by EnvState::~EnvState() if the environment shuts down first.
	void invalidateFromEnvTeardown();

private:
	napi_env env = nullptr;
	napi_ref ref = nullptr;
	EnvState *state = nullptr;
	bool boxed = false;
};

} // namespace lovejs
