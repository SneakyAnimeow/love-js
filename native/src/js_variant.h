/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#pragma once

#include <napi.h>
#include "common/Variant.h"

namespace lovejs
{

love::Variant variantFromJS(Napi::Env env, Napi::Value val);
Napi::Value variantToJS(Napi::Env env, const love::Variant &var);

} // namespace lovejs
