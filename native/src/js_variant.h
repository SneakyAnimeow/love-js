#pragma once

#include <napi.h>
#include "common/Variant.h"

namespace lovejs
{

love::Variant variantFromJS(Napi::Env env, Napi::Value val);
Napi::Value variantToJS(Napi::Env env, const love::Variant &var);

} // namespace lovejs
