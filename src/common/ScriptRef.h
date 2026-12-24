/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#ifndef LOVE_SCRIPT_REF_H
#define LOVE_SCRIPT_REF_H

namespace love
{

/**
 * Runtime-agnostic handle to an opaque scripting-language value
 * (e.g. a Node-API napi_ref for JS/TS values attached as Box2D userData).
 **/
class ScriptRef
{
public:
	virtual ~ScriptRef() = default;
};

} // love

#endif // LOVE_SCRIPT_REF_H
