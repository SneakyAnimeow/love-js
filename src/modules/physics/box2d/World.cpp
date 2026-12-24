/**
 * Copyright (c) 2006-2024 LOVE Development Team
 *
 * This software is provided 'as-is', without any express or implied
 * warranty.  In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software. If you use this software
 *    in a product, an acknowledgment in the product documentation would be
 *    appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 **/

/*
 * Modified for love-js (11.5-js, Node.js/TypeScript fork of LÖVE):
 * Decoupled from Lua under LOVE_NO_LUA for Node-API integration.
 * Modifications Copyright (c) 2026 SneakyAnimeow — MIT License (see LICENSE-MIT).
 * This is an altered source version and is not the original LÖVE software.
 */

#include "World.h"

#include "Fixture.h"
#include "Shape.h"
#include "Contact.h"
#include "Physics.h"
#ifndef LOVE_NO_LUA
#include "common/Reference.h"
// Needed for World::getJoints. It should be moved to wrapper code...
#include "wrap_Joint.h"
#endif

namespace love
{
namespace physics
{
namespace box2d
{

love::Type World::type("World", &Object::type);

#ifdef LOVE_NO_LUA
World::ContactCallback::ContactCallback(World *world)
	: ref(nullptr)
	, world(world)
{
}

World::ContactCallback::~ContactCallback()
{
	reset();
}

void World::ContactCallback::reset()
{
	delete ref;
	ref = nullptr;
	fn = nullptr;
}

void World::ContactCallback::process(b2Contact *contact, const b2ContactImpulse *impulse)
{
	if (!fn)
		return;

	Fixture *a = (Fixture *) world->findObject(contact->GetFixtureA());
	if (a == nullptr)
		throw love::Exception("A fixture has escaped Memoizer!");

	Fixture *b = (Fixture *) world->findObject(contact->GetFixtureB());
	if (b == nullptr)
		throw love::Exception("A fixture has escaped Memoizer!");

	Contact *cobj = (Contact *) world->findObject(contact);
	if (!cobj)
		cobj = new Contact(world, contact);
	else
		cobj->retain();

	float normalImpulses[b2_maxManifoldPoints] = {};
	float tangentImpulses[b2_maxManifoldPoints] = {};
	int count = 0;
	if (impulse)
	{
		count = impulse->count;
		for (int c = 0; c < count; c++)
		{
			normalImpulses[c] = Physics::scaleUp(impulse->normalImpulses[c]);
			tangentImpulses[c] = Physics::scaleUp(impulse->tangentImpulses[c]);
		}
	}

	try
	{
		fn(a, b, cobj, impulse ? normalImpulses : nullptr, impulse ? tangentImpulses : nullptr, count);
	}
	catch (...)
	{
		cobj->release();
		throw;
	}
	cobj->release();
}

World::ContactFilter::ContactFilter()
	: ref(nullptr)
{
}

World::ContactFilter::~ContactFilter()
{
	reset();
}

void World::ContactFilter::reset()
{
	delete ref;
	ref = nullptr;
	fn = nullptr;
}

bool World::ContactFilter::process(Fixture *a, Fixture *b)
{
	int filterA[3], filterB[3];
	a->getFilterData(filterA);
	b->getFilterData(filterB);

	if (filterA[2] != 0 && filterA[2] == filterB[2])
		return filterA[2] > 0;

	if ((filterA[1] & filterB[0]) == 0 || (filterB[1] & filterA[0]) == 0)
		return false;

	if (fn)
		return fn(a, b);
	return true;
}

World::QueryCallback::QueryCallback(World *world, const QueryCallbackFn &fn)
	: world(world)
	, fn(fn)
{
}

World::QueryCallback::~QueryCallback()
{
}

bool World::QueryCallback::ReportFixture(b2Fixture *fixture)
{
	if (!fn)
		return true;
	Fixture *f = (Fixture *) world->findObject(fixture);
	if (!f)
		throw love::Exception("A fixture has escaped Memoizer!");
	return fn(f);
}

World::RayCastCallback::RayCastCallback(World *world, const RayCastCallbackFn &fn)
	: world(world)
	, fn(fn)
{
}

World::RayCastCallback::~RayCastCallback()
{
}

float32 World::RayCastCallback::ReportFixture(b2Fixture *fixture, const b2Vec2 &point, const b2Vec2 &normal, float32 fraction)
{
	if (!fn)
		return 0;
	Fixture *f = (Fixture *) world->findObject(fixture);
	if (!f)
		throw love::Exception("A fixture has escaped Memoizer!");
	b2Vec2 scaledPoint = Physics::scaleUp(point);
	return fn(f, scaledPoint.x, scaledPoint.y, normal.x, normal.y, fraction);
}
#else
World::ContactCallback::ContactCallback(World *world)
	: ref(nullptr)
	, L(nullptr)
	, world(world)
{
}

World::ContactCallback::~ContactCallback()
{
	if (ref != nullptr)
		delete ref;
}

void World::ContactCallback::process(b2Contact *contact, const b2ContactImpulse *impulse)
{
	// Process contacts.
	if (ref != nullptr && L != nullptr)
	{
		ref->push(L);

		// Push first fixture.
		{
			Fixture *a = (Fixture *)world->findObject(contact->GetFixtureA());
			if (a != nullptr)
				luax_pushtype(L, a);
			else
				throw love::Exception("A fixture has escaped Memoizer!");
		}

		// Push second fixture.
		{
			Fixture *b = (Fixture *)world->findObject(contact->GetFixtureB());
			if (b != nullptr)
				luax_pushtype(L, b);
			else
				throw love::Exception("A fixture has escaped Memoizer!");
		}

		Contact *cobj = (Contact *)world->findObject(contact);
		if (!cobj)
			cobj = new Contact(world, contact);
		else
			cobj->retain();

		luax_pushtype(L, cobj);
		cobj->release();

		int args = 3;
		if (impulse)
		{
			for (int c = 0; c < impulse->count; c++)
			{
				lua_pushnumber(L, Physics::scaleUp(impulse->normalImpulses[c]));
				lua_pushnumber(L, Physics::scaleUp(impulse->tangentImpulses[c]));
				args += 2;
			}
		}
		lua_call(L, args, 0);
	}

}

World::ContactFilter::ContactFilter()
	: ref(nullptr)
	, L(nullptr)
{
}

World::ContactFilter::~ContactFilter()
{
	if (ref != nullptr)
		delete ref;
}

bool World::ContactFilter::process(Fixture *a, Fixture *b)
{
	// Handle masks, reimplemented from the manual
	int filterA[3], filterB[3];
	// [0] categoryBits
	// [1] maskBits
	// [2] groupIndex
	a->getFilterData(filterA);
	b->getFilterData(filterB);

	if (filterA[2] != 0 && // 0 is the default group, so this does not count
		filterA[2] == filterB[2]) // if they are in the same group
		return filterA[2] > 0; // Negative indexes mean you don't collide

	if ((filterA[1] & filterB[0]) == 0 ||
		(filterB[1] & filterA[0]) == 0)
		return false; // A and B aren't set to collide

	if (ref != nullptr && L != nullptr)
	{
		ref->push(L);
		luax_pushtype(L, a);
		luax_pushtype(L, b);
		lua_call(L, 2, 1);
		return luax_toboolean(L, -1);
	}
	return true;
}

World::QueryCallback::QueryCallback(World *world, lua_State *L, int idx)
	: world(world)
	, L(L)
	, funcidx(idx)
{
	luaL_checktype(L, funcidx, LUA_TFUNCTION);
}

World::QueryCallback::~QueryCallback()
{
}

bool World::QueryCallback::ReportFixture(b2Fixture *fixture)
{
	if (L != nullptr)
	{
		lua_pushvalue(L, funcidx);
		Fixture *f = (Fixture *)world->findObject(fixture);
		if (!f)
			throw love::Exception("A fixture has escaped Memoizer!");
		luax_pushtype(L, f);
		lua_call(L, 1, 1);
		bool cont = luax_toboolean(L, -1);
		lua_pop(L, 1);
		return cont;
	}

	return true;
}

World::RayCastCallback::RayCastCallback(World *world, lua_State *L, int idx)
	: world(world)
	, L(L)
	, funcidx(idx)
{
	luaL_checktype(L, funcidx, LUA_TFUNCTION);
}

World::RayCastCallback::~RayCastCallback()
{
}

float32 World::RayCastCallback::ReportFixture(b2Fixture *fixture, const b2Vec2 &point, const b2Vec2 &normal, float32 fraction)
{
	if (L != nullptr)
	{
		lua_pushvalue(L, funcidx);
		Fixture *f = (Fixture *)world->findObject(fixture);
		if (!f)
			throw love::Exception("A fixture has escaped Memoizer!");
		luax_pushtype(L, f);
		b2Vec2 scaledPoint = Physics::scaleUp(point);
		lua_pushnumber(L, scaledPoint.x);
		lua_pushnumber(L, scaledPoint.y);
		lua_pushnumber(L, normal.x);
		lua_pushnumber(L, normal.y);
		lua_pushnumber(L, fraction);
		lua_call(L, 6, 1);
		if (!lua_isnumber(L, -1))
			luaL_error(L, "Raycast callback didn't return a number!");
		float32 fraction = (float32) lua_tonumber(L, -1);
		lua_pop(L, 1);
		return fraction;
	}

	return 0;
}
#endif // LOVE_NO_LUA

void World::SayGoodbye(b2Fixture *fixture)
{
	Fixture *f = (Fixture *)findObject(fixture);
	// Hint implicit destruction with true.
	if (f) f->destroy(true);
}

void World::SayGoodbye(b2Joint *joint)
{
	Joint *j = (Joint *)findObject(joint);
	// Hint implicit destruction with true.
	if (j) j->destroyJoint(true);
}

World::World()
	: world(nullptr)
	, destructWorld(false)
	, begin(this)
	, end(this)
	, presolve(this)
	, postsolve(this)
{
	world = new b2World(b2Vec2(0,0));
	world->SetAllowSleeping(true);
	world->SetContactListener(this);
	world->SetContactFilter(this);
	world->SetDestructionListener(this);
	b2BodyDef def;
	groundBody = world->CreateBody(&def);
	registerObject(world, this);
}

World::World(b2Vec2 gravity, bool sleep)
	: world(nullptr)
	, destructWorld(false)
	, begin(this)
	, end(this)
	, presolve(this)
	, postsolve(this)
{
	world = new b2World(Physics::scaleDown(gravity));
	world->SetAllowSleeping(sleep);
	world->SetContactListener(this);
	world->SetContactFilter(this);
	world->SetDestructionListener(this);
	b2BodyDef def;
	groundBody = world->CreateBody(&def);
	registerObject(world, this);
}

World::~World()
{
	destroy();
}

void World::update(float dt)
{
	update(dt, 8, 3); // Box2D 2.3's recommended defaults.
}

void World::update(float dt, int velocityIterations, int positionIterations)
{
	world->Step(dt, velocityIterations, positionIterations);

	// Destroy all objects marked during the time step.
	for (Body *b : destructBodies)
	{
		if (b->body != nullptr) b->destroy();
		// Release for reference in vector.
		b->release();
	}
	for (Fixture *f : destructFixtures)
	{
		if (f->isValid()) f->destroy();
		// Release for reference in vector.
		f->release();
	}
	for (Joint *j : destructJoints)
	{
		if (j->isValid()) j->destroyJoint();
		// Release for reference in vector.
		j->release();
	}
	destructBodies.clear();
	destructFixtures.clear();
	destructJoints.clear();

	if (destructWorld)
		destroy();
}

void World::BeginContact(b2Contact *contact)
{
	begin.process(contact);
}

void World::EndContact(b2Contact *contact)
{
	end.process(contact);

	// Letting the Contact know that the b2Contact will be destroyed any second.
	Contact *c = (Contact *)findObject(contact);
	if (c != nullptr)
		c->invalidate();
}

void World::PreSolve(b2Contact *contact, const b2Manifold *oldManifold)
{
	B2_NOT_USED(oldManifold); // not sure what to do with this
	presolve.process(contact);
}

void World::PostSolve(b2Contact *contact, const b2ContactImpulse *impulse)
{
	postsolve.process(contact, impulse);
}

bool World::ShouldCollide(b2Fixture *fixtureA, b2Fixture *fixtureB)
{
	// Fixtures should be memoized, if we created them
	Fixture *a = (Fixture *)findObject(fixtureA);
	Fixture *b = (Fixture *)findObject(fixtureB);
	if (!a || !b)
		throw love::Exception("A fixture has escaped Memoizer!");
	return filter.process(a, b);
}

bool World::isValid() const
{
	return world != nullptr;
}

#ifdef LOVE_NO_LUA
void World::setCallbacks(ScriptRef *beginRef, ContactCallbackFn beginFn,
                         ScriptRef *endRef, ContactCallbackFn endFn,
                         ScriptRef *presolveRef, ContactCallbackFn presolveFn,
                         ScriptRef *postsolveRef, ContactCallbackFn postsolveFn)
{
	begin.reset();
	end.reset();
	presolve.reset();
	postsolve.reset();

	begin.ref = beginRef;
	begin.fn = std::move(beginFn);
	end.ref = endRef;
	end.fn = std::move(endFn);
	presolve.ref = presolveRef;
	presolve.fn = std::move(presolveFn);
	postsolve.ref = postsolveRef;
	postsolve.fn = std::move(postsolveFn);
}

void World::getCallbackRefs(ScriptRef *&beginRef, ScriptRef *&endRef, ScriptRef *&presolveRef, ScriptRef *&postsolveRef) const
{
	beginRef = begin.ref;
	endRef = end.ref;
	presolveRef = presolve.ref;
	postsolveRef = postsolve.ref;
}

void World::setContactFilter(ScriptRef *filterRef, ContactFilterFn filterFn)
{
	filter.reset();
	filter.ref = filterRef;
	filter.fn = std::move(filterFn);
}

ScriptRef *World::getContactFilterRef() const
{
	return filter.ref;
}
#else
int World::setCallbacks(lua_State *L)
{
	int nargs = lua_gettop(L);

	for (int i = 1; i <= 4; i++)
	{
		if (!lua_isnoneornil(L, i))
			luaL_checktype(L, i, LUA_TFUNCTION);
	}

	delete begin.ref;
	begin.ref = nullptr;

	delete end.ref;
	end.ref = nullptr;

	delete presolve.ref;
	presolve.ref = nullptr;

	delete postsolve.ref;
	postsolve.ref = nullptr;

	if (nargs >= 1)
	{
		lua_pushvalue(L, 1);
		begin.ref = luax_refif(L, LUA_TFUNCTION);
		begin.L = L;
	}

	if (nargs >= 2)
	{
		lua_pushvalue(L, 2);
		end.ref = luax_refif(L, LUA_TFUNCTION);
		end.L = L;
	}

	if (nargs >= 3)
	{
		lua_pushvalue(L, 3);
		presolve.ref = luax_refif(L, LUA_TFUNCTION);
		presolve.L = L;
	}

	if (nargs >= 4)
	{
		lua_pushvalue(L, 4);
		postsolve.ref = luax_refif(L, LUA_TFUNCTION);
		postsolve.L = L;
	}

	return 0;
}

int World::getCallbacks(lua_State *L)
{
	begin.ref ? begin.ref->push(L) : lua_pushnil(L);
	end.ref ? end.ref->push(L) : lua_pushnil(L);
	presolve.ref ? presolve.ref->push(L) : lua_pushnil(L);
	postsolve.ref ? postsolve.ref->push(L) : lua_pushnil(L);
	return 4;
}

void World::setCallbacksL(lua_State *L)
{
	begin.L = end.L = presolve.L = postsolve.L = filter.L = L;
}

int World::setContactFilter(lua_State *L)
{
	if (!lua_isnoneornil(L, 1))
		luaL_checktype(L, 1, LUA_TFUNCTION);

	if (filter.ref)
		delete filter.ref;
	filter.ref = luax_refif(L, LUA_TFUNCTION);
	filter.L = L;
	return 0;
}

int World::getContactFilter(lua_State *L)
{
	filter.ref ? filter.ref->push(L) : lua_pushnil(L);
	return 1;
}
#endif

void World::setGravity(float x, float y)
{
	world->SetGravity(Physics::scaleDown(b2Vec2(x, y)));
}

void World::getGravity(float &x, float &y) const
{
	b2Vec2 v = Physics::scaleUp(world->GetGravity());
	x = v.x;
	y = v.y;
}

#ifndef LOVE_NO_LUA
int World::getGravity(lua_State *L)
{
	b2Vec2 v = Physics::scaleUp(world->GetGravity());
	lua_pushnumber(L, v.x);
	lua_pushnumber(L, v.y);
	return 2;
}
#endif

void World::translateOrigin(float x, float y)
{
	world->ShiftOrigin(Physics::scaleDown(b2Vec2(x, y)));
}

void World::setSleepingAllowed(bool allow)
{
	world->SetAllowSleeping(allow);
}

bool World::isSleepingAllowed() const
{
	return world->GetAllowSleeping();
}

bool World::isLocked() const
{
	return world->IsLocked();
}

int World::getBodyCount() const
{
	return world->GetBodyCount()-1; // ignore the ground body
}

int World::getJointCount() const
{
	return world->GetJointCount();
}

int World::getContactCount() const
{
	return world->GetContactCount();
}

std::vector<Body *> World::getBodies() const
{
	std::vector<Body *> bodies;
	for (b2Body *b = world->GetBodyList(); b != nullptr; b = b->GetNext())
	{
		if (b == groundBody)
			continue;
		Body *body = (Body *) findObject(b);
		if (!body)
			throw love::Exception("A body has escaped Memoizer!");
		bodies.push_back(body);
	}
	return bodies;
}

std::vector<Joint *> World::getJoints() const
{
	std::vector<Joint *> joints;
	for (b2Joint *j = world->GetJointList(); j != nullptr; j = j->GetNext())
	{
		Joint *joint = (Joint *) findObject(j);
		if (!joint)
			throw love::Exception("A joint has escaped Memoizer!");
		joints.push_back(joint);
	}
	return joints;
}

std::vector<Contact *> World::getContacts()
{
	std::vector<Contact *> contacts;
	for (b2Contact *c = world->GetContactList(); c != nullptr; c = c->GetNext())
	{
		Contact *contact = (Contact *) findObject(c);
		if (!contact)
			contact = new Contact(this, c);
		else
			contact->retain();
		contacts.push_back(contact);
	}
	return contacts;
}

#ifndef LOVE_NO_LUA
int World::getBodies(lua_State *L) const
{
	lua_newtable(L);
	b2Body *b = world->GetBodyList();
	int i = 1;
	do
	{
		if (!b)
			break;
		if (b == groundBody)
			continue;
		Body *body = (Body *)findObject(b);
		if (!body)
			throw love::Exception("A body has escaped Memoizer!");
		luax_pushtype(L, body);
		lua_rawseti(L, -2, i);
		i++;
	}
	while ((b = b->GetNext()));
	return 1;
}

int World::getJoints(lua_State *L) const
{
	lua_newtable(L);
	b2Joint *j = world->GetJointList();
	int i = 1;
	do
	{
		if (!j) break;
		Joint *joint = (Joint *)findObject(j);
		if (!joint) throw love::Exception("A joint has escaped Memoizer!");
		luax_pushjoint(L, joint);
		lua_rawseti(L, -2, i);
		i++;
	}
	while ((j = j->GetNext()));
	return 1;
}

int World::getContacts(lua_State *L)
{
	lua_newtable(L);
	b2Contact *c = world->GetContactList();
	int i = 1;
	do
	{
		if (!c) break;
		Contact *contact = (Contact *)findObject(c);
		if (!contact)
			contact = new Contact(this, c);
		else
			contact->retain();
		luax_pushtype(L, contact);
		contact->release();
		lua_rawseti(L, -2, i);
		i++;
	}
	while ((c = c->GetNext()));
	return 1;
}
#endif

b2Body *World::getGroundBody() const
{
	return groundBody;
}

#ifdef LOVE_NO_LUA
void World::queryBoundingBox(float lx, float ly, float ux, float uy, const QueryCallbackFn &cb)
{
	b2AABB box;
	box.lowerBound = Physics::scaleDown(b2Vec2(lx, ly));
	box.upperBound = Physics::scaleDown(b2Vec2(ux, uy));
	QueryCallback query(this, cb);
	world->QueryAABB(&query, box);
}

void World::rayCast(float x1, float y1, float x2, float y2, const RayCastCallbackFn &cb)
{
	b2Vec2 v1 = Physics::scaleDown(b2Vec2(x1, y1));
	b2Vec2 v2 = Physics::scaleDown(b2Vec2(x2, y2));
	RayCastCallback raycast(this, cb);
	world->RayCast(&raycast, v1, v2);
}
#else
int World::queryBoundingBox(lua_State *L)
{
	b2AABB box;
	float lx = (float)luaL_checknumber(L, 1);
	float ly = (float)luaL_checknumber(L, 2);
	float ux = (float)luaL_checknumber(L, 3);
	float uy = (float)luaL_checknumber(L, 4);
	box.lowerBound = Physics::scaleDown(b2Vec2(lx, ly));
	box.upperBound = Physics::scaleDown(b2Vec2(ux, uy));
	luaL_checktype(L, 5, LUA_TFUNCTION);
	QueryCallback query(this, L, 5);
	world->QueryAABB(&query, box);
	return 0;
}

int World::rayCast(lua_State *L)
{
	float x1 = (float)luaL_checknumber(L, 1);
	float y1 = (float)luaL_checknumber(L, 2);
	float x2 = (float)luaL_checknumber(L, 3);
	float y2 = (float)luaL_checknumber(L, 4);
	b2Vec2 v1 = Physics::scaleDown(b2Vec2(x1, y1));
	b2Vec2 v2 = Physics::scaleDown(b2Vec2(x2, y2));
	luaL_checktype(L, 5, LUA_TFUNCTION);
	RayCastCallback raycast(this, L, 5);
	world->RayCast(&raycast, v1, v2);
	return 0;
}
#endif

void World::destroy()
{
	if (world == nullptr)
		return;

	if (world->IsLocked())
	{
		destructWorld = true;
		return;
	}

#ifdef LOVE_NO_LUA
	begin.reset();
	end.reset();
	presolve.reset();
	postsolve.reset();
	filter.reset();
#else
	// Remove userdata reference to avoid it sticking around after GC
	if (begin.ref)     begin.ref->unref();
	if (end.ref)       end.ref->unref();
	if (presolve.ref)  presolve.ref->unref();
	if (postsolve.ref) postsolve.ref->unref();
	if (filter.ref)    filter.ref->unref();

	//disable callbacks
	begin.ref = end.ref = presolve.ref = postsolve.ref = filter.ref = nullptr;
#endif

	// Cleaning up the world.
	b2Body *b = world->GetBodyList();
	while (b)
	{
		b2Body *t = b;
		b = b->GetNext();
		if (t == groundBody)
			continue;
		Body *body = (Body *)findObject(t);
		if (!body)
			throw love::Exception("A body has escaped Memoizer!");
		body->destroy();
	}

	world->DestroyBody(groundBody);
	unregisterObject(world);

	delete world;
	world = nullptr;
}

void World::registerObject(void *b2object, love::Object *object)
{
	box2dObjectMap[b2object] = object;
}

void World::unregisterObject(void *b2object)
{
	box2dObjectMap.erase(b2object);
}

love::Object *World::findObject(void *b2object) const
{
	auto it = box2dObjectMap.find(b2object);
	if (it != box2dObjectMap.end())
		return it->second;
	else
		return nullptr;
}

} // box2d
} // physics
} // love
