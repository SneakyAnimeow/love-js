#pragma once

#include <napi.h>

namespace lovejs
{

// Implements love.data.pack(container, format, v1, v2, ...)
Napi::Value dataPack(Napi::Env env, const class Args &args);

// Implements love.data.unpack(format, data, pos?) -> tuple [...values, nextPos]
Napi::Value dataUnpack(Napi::Env env, const class Args &args);

// Implements love.data.getPackedSize(format) -> number
Napi::Value dataGetPackedSize(Napi::Env env, const class Args &args);

} // namespace lovejs
