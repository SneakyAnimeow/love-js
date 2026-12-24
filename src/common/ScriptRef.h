/**
 * Copyright (c) 2006-2024 LOVE Development Team
 *
 * This software is provided 'as-is', without any express or implied
 * warranty.  In no event will the authors be held liable for any damages
 * arising from the use of this software.
 **/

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
