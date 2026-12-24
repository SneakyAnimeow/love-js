/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#pragma once

#include <napi.h>
#include "js_marshal.h"

namespace lovejs
{

// Implements love.data.pack(container, format, v1, v2, ...)
Napi::Value dataPack(Napi::Env env, const Args &args);

// Implements love.data.unpack(format, data, pos?) -> tuple [...values, nextPos]
Napi::Value dataUnpack(Napi::Env env, const Args &args);

// Implements love.data.getPackedSize(format) -> number
Napi::Value dataGetPackedSize(Napi::Env env, const Args &args);

} // namespace lovejs
