/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#pragma once

#include <napi.h>

namespace lovejs
{

Napi::Object openData(Napi::Env env);
Napi::Object openFilesystem(Napi::Env env);
Napi::Object openTimer(Napi::Env env);
Napi::Object openSystem(Napi::Env env);
Napi::Object openEvent(Napi::Env env);
Napi::Object openWindow(Napi::Env env);
Napi::Object openKeyboard(Napi::Env env);
Napi::Object openMouse(Napi::Env env);
Napi::Object openGraphics(Napi::Env env);
Napi::Object openMath(Napi::Env env);
Napi::Object openImage(Napi::Env env);
Napi::Object openFont(Napi::Env env);
Napi::Object openSound(Napi::Env env);
Napi::Object openAudio(Napi::Env env);
Napi::Object openJoystick(Napi::Env env);
Napi::Object openTouch(Napi::Env env);
Napi::Object openVideo(Napi::Env env);
Napi::Object openPhysics(Napi::Env env);
Napi::Object openThread(Napi::Env env);
Napi::Object openEnet(Napi::Env env);
Napi::Object openD3Model(Napi::Env env);
Napi::Object openD3Physics(Napi::Env env);

} // namespace lovejs
