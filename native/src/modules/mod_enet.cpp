/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include <enet/enet.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace lovejs
{

namespace
{

const napi_type_tag ENET_HOST_TYPE_TAG = {
	0x656e6574686f7374ULL,
	0x686f737474797065ULL
};

const napi_type_tag ENET_PEER_TYPE_TAG = {
	0x656e657470656572ULL,
	0x7065657274797065ULL
};

std::once_flag g_enetInitFlag;

void ensureEnetInitialized()
{
	std::call_once(g_enetInitFlag, []() {
		enet_initialize();
	});
}

struct HostState
{
	ENetHost *host = nullptr;

	void destroy()
	{
		if (host != nullptr)
		{
			ENetHost *h = host;
			host = nullptr;
			enet_host_destroy(h);
		}
	}

	~HostState()
	{
		destroy();
	}
};

struct HostWrap
{
	std::shared_ptr<HostState> state;
	napi_env env = nullptr;
	napi_ref peerCache = nullptr;
};

struct PeerWrap
{
	std::shared_ptr<HostState> state;
	ENetPeer *peer = nullptr;
};

struct EnetEnvState
{
	napi_env env = nullptr;
	napi_ref hostCtor = nullptr;
	napi_ref peerCtor = nullptr;
};

std::mutex g_enetEnvMutex;
std::unordered_map<napi_env, EnetEnvState *> g_enetEnvStates;

// --- Host / Peer unwrapping helpers ---

HostWrap *tryUnwrapHost(Napi::Env env, Napi::Value val)
{
	if (!val.IsObject())
		return nullptr;

	bool matches = false;
	if (napi_check_object_type_tag(env, val, &ENET_HOST_TYPE_TAG, &matches) != napi_ok || !matches)
		return nullptr;

	void *native = nullptr;
	if (napi_unwrap(env, val, &native) != napi_ok || native == nullptr)
		return nullptr;

	return static_cast<HostWrap *>(native);
}

PeerWrap *tryUnwrapPeer(Napi::Env env, Napi::Value val)
{
	if (!val.IsObject())
		return nullptr;

	bool matches = false;
	if (napi_check_object_type_tag(env, val, &ENET_PEER_TYPE_TAG, &matches) != napi_ok || !matches)
		return nullptr;

	void *native = nullptr;
	if (napi_unwrap(env, val, &native) != napi_ok || native == nullptr)
		return nullptr;

	return static_cast<PeerWrap *>(native);
}

HostWrap *checkHostSelf(Napi::Env env, const Args &args)
{
	HostWrap *w = tryUnwrapHost(env, args.thisValue());
	if (w == nullptr)
		throw Napi::TypeError::New(env, "Expected ENetHost receiver");

	if (!w->state || w->state->host == nullptr)
		throw Napi::Error::New(env, "Cannot use ENetHost after it has been destroyed.");

	return w;
}

PeerWrap *checkPeerSelf(Napi::Env env, const Args &args)
{
	PeerWrap *w = tryUnwrapPeer(env, args.thisValue());
	if (w == nullptr)
		throw Napi::TypeError::New(env, "Expected ENetPeer receiver");

	if (!w->state || w->state->host == nullptr)
		throw Napi::Error::New(env, "Cannot use ENetPeer after its host has been destroyed.");

	if (w->peer == nullptr)
		throw Napi::Error::New(env, "Cannot use an invalid ENetPeer.");

	return w;
}

// --- Finalizers ---

void finalizeHost(napi_env env, void *data, void * /*hint*/)
{
	HostWrap *w = static_cast<HostWrap *>(data);
	if (w == nullptr)
		return;

	if (w->peerCache != nullptr)
	{
		napi_delete_reference(env, w->peerCache);
		w->peerCache = nullptr;
	}

	if (w->state)
		w->state->destroy();

	delete w;
}

void finalizePeer(napi_env /*env*/, void *data, void * /*hint*/)
{
	PeerWrap *w = static_cast<PeerWrap *>(data);
	delete w;
}

// --- Per-env class setup ---

napi_value jsDummyConstructor(napi_env env, napi_callback_info info)
{
	napi_value thisVal = nullptr;
	napi_get_cb_info(env, info, nullptr, nullptr, &thisVal, nullptr);
	return thisVal;
}

void defineClassMethods(
	napi_env env,
	napi_value ctor,
	const std::vector<MethodDef> &methods)
{
	napi_value proto = nullptr;
	if (napi_get_named_property(env, ctor, "prototype", &proto) != napi_ok || proto == nullptr)
		throw Napi::Error::New(env, "Failed to get enet prototype");

	std::vector<napi_property_descriptor> props;
	props.reserve(methods.size());
	for (const auto &m : methods)
	{
		napi_property_descriptor desc = {};
		desc.utf8name = m.name;
		desc.method = m.cb;
		desc.attributes = static_cast<napi_property_attributes>(napi_writable | napi_configurable);
		props.push_back(desc);
	}

	if (!props.empty() && napi_define_properties(env, proto, props.size(), props.data()) != napi_ok)
		throw Napi::Error::New(env, "Failed to define enet methods");
}

napi_value createClass(
	napi_env env,
	const char *name,
	napi_callback ctor,
	const std::vector<MethodDef> &methods)
{
	napi_value ctorVal = nullptr;
	if (napi_define_class(env, name, NAPI_AUTO_LENGTH, ctor, nullptr, 0, nullptr, &ctorVal) != napi_ok || ctorVal == nullptr)
		throw Napi::Error::New(env, std::string("Failed to define ") + name);

	defineClassMethods(env, ctorVal, methods);
	return ctorVal;
}

void cleanupEnetEnv(void *arg)
{
	EnetEnvState *state = static_cast<EnetEnvState *>(arg);
	if (state == nullptr)
		return;

	{
		std::lock_guard<std::mutex> lock(g_enetEnvMutex);
		g_enetEnvStates.erase(state->env);
	}

	if (state->hostCtor != nullptr)
		napi_delete_reference(state->env, state->hostCtor);
	if (state->peerCtor != nullptr)
		napi_delete_reference(state->env, state->peerCtor);
	delete state;
}

// Forward declarations for callback tables.
napi_value w_host_service(napi_env rawEnv, napi_callback_info info);
napi_value w_host_check_events(napi_env rawEnv, napi_callback_info info);
napi_value w_host_compress_with_range_coder(napi_env rawEnv, napi_callback_info info);
napi_value w_host_connect(napi_env rawEnv, napi_callback_info info);
napi_value w_host_flush(napi_env rawEnv, napi_callback_info info);
napi_value w_host_broadcast(napi_env rawEnv, napi_callback_info info);
napi_value w_host_channel_limit(napi_env rawEnv, napi_callback_info info);
napi_value w_host_bandwidth_limit(napi_env rawEnv, napi_callback_info info);
napi_value w_host_get_socket_address(napi_env rawEnv, napi_callback_info info);
napi_value w_host_total_sent_data(napi_env rawEnv, napi_callback_info info);
napi_value w_host_total_received_data(napi_env rawEnv, napi_callback_info info);
napi_value w_host_service_time(napi_env rawEnv, napi_callback_info info);
napi_value w_host_peer_count(napi_env rawEnv, napi_callback_info info);
napi_value w_host_get_peer(napi_env rawEnv, napi_callback_info info);
napi_value w_host_destroy(napi_env rawEnv, napi_callback_info info);

napi_value w_peer_connect_id(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_disconnect(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_disconnect_now(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_disconnect_later(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_index(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_ping(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_ping_interval(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_reset(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_send(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_state(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_receive(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_round_trip_time(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_last_round_trip_time(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_throttle_configure(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_timeout(napi_env rawEnv, napi_callback_info info);
napi_value w_peer_toString(napi_env rawEnv, napi_callback_info info);

EnetEnvState *getEnetEnvState(Napi::Env env)
{
	napi_env rawEnv = env;
	{
		std::lock_guard<std::mutex> lock(g_enetEnvMutex);
		auto it = g_enetEnvStates.find(rawEnv);
		if (it != g_enetEnvStates.end())
			return it->second;
	}

	EnetEnvState *state = new EnetEnvState();
	state->env = rawEnv;

	try
	{
		napi_value hostCtor = createClass(rawEnv, "ENetHost", jsDummyConstructor, {
			{ "service", w_host_service },
			{ "check_events", w_host_check_events },
			{ "compress_with_range_coder", w_host_compress_with_range_coder },
			{ "connect", w_host_connect },
			{ "flush", w_host_flush },
			{ "broadcast", w_host_broadcast },
			{ "channel_limit", w_host_channel_limit },
			{ "bandwidth_limit", w_host_bandwidth_limit },
			{ "get_socket_address", w_host_get_socket_address },
			{ "total_sent_data", w_host_total_sent_data },
			{ "total_received_data", w_host_total_received_data },
			{ "service_time", w_host_service_time },
			{ "peer_count", w_host_peer_count },
			{ "get_peer", w_host_get_peer },
			{ "destroy", w_host_destroy },
		});

		napi_value peerCtor = createClass(rawEnv, "ENetPeer", jsDummyConstructor, {
			{ "connect_id", w_peer_connect_id },
			{ "disconnect", w_peer_disconnect },
			{ "disconnect_now", w_peer_disconnect_now },
			{ "disconnect_later", w_peer_disconnect_later },
			{ "index", w_peer_index },
			{ "ping", w_peer_ping },
			{ "ping_interval", w_peer_ping_interval },
			{ "reset", w_peer_reset },
			{ "send", w_peer_send },
			{ "state", w_peer_state },
			{ "receive", w_peer_receive },
			{ "round_trip_time", w_peer_round_trip_time },
			{ "last_round_trip_time", w_peer_last_round_trip_time },
			{ "throttle_configure", w_peer_throttle_configure },
			{ "timeout", w_peer_timeout },
			{ "toString", w_peer_toString },
		});

		if (napi_create_reference(rawEnv, hostCtor, 1, &state->hostCtor) != napi_ok ||
			napi_create_reference(rawEnv, peerCtor, 1, &state->peerCtor) != napi_ok)
			throw Napi::Error::New(env, "Failed to retain enet constructors");
	}
	catch (...)
	{
		if (state->hostCtor != nullptr)
			napi_delete_reference(rawEnv, state->hostCtor);
		if (state->peerCtor != nullptr)
			napi_delete_reference(rawEnv, state->peerCtor);
		delete state;
		throw;
	}

	if (napi_add_env_cleanup_hook(rawEnv, cleanupEnetEnv, state) != napi_ok)
	{
		if (state->hostCtor != nullptr)
			napi_delete_reference(rawEnv, state->hostCtor);
		if (state->peerCtor != nullptr)
			napi_delete_reference(rawEnv, state->peerCtor);
		delete state;
		throw Napi::Error::New(env, "Failed to register enet environment cleanup hook");
	}

	{
		std::lock_guard<std::mutex> lock(g_enetEnvMutex);
		g_enetEnvStates[rawEnv] = state;
	}

	return state;
}

// --- Address / packet parsing helpers ---

ENetAddress parseAddress(Napi::Env env, const std::string &addr)
{
	ENetAddress address = {};
	char hostStr[128] = { 0 };
	char portStr[32] = { 0 };
	int hostIdx = 0;
	int portIdx = 0;
	bool scanningPort = false;

	for (size_t i = 0; i < addr.size(); i++)
	{
		if (hostIdx >= 128 || portIdx >= 32)
			throw Napi::Error::New(env, "Hostname too long");

		char c = addr[i];
		if (scanningPort)
		{
			portStr[portIdx++] = c;
		}
		else
		{
			if (c == ':')
				scanningPort = true;
			else
				hostStr[hostIdx++] = c;
		}
	}
	hostStr[hostIdx] = '\0';
	portStr[portIdx] = '\0';

	if (hostIdx == 0)
		throw Napi::Error::New(env, "Failed to parse address");
	if (portIdx == 0)
		throw Napi::Error::New(env, "Missing port in address");

	if (std::strcmp("*", hostStr) == 0)
		address.host = ENET_HOST_ANY;
	else if (enet_address_set_host(&address, hostStr) != 0)
		throw Napi::Error::New(env, "Failed to resolve host name");

	if (std::strcmp("*", portStr) == 0)
		address.port = ENET_PORT_ANY;
	else
		address.port = static_cast<enet_uint16>(std::atoi(portStr));

	return address;
}

ENetPacket *readPacket(Napi::Env env, const Args &args, size_t dataIdx, enet_uint8 &channelId)
{
	channelId = 0;
	enet_uint32 flags = ENET_PACKET_FLAG_RELIABLE;

	if (!args.isNoneOrNil(dataIdx + 2))
	{
		std::string flagStr = args.checkString(dataIdx + 2);
		if (flagStr == "unsequenced")
			flags = ENET_PACKET_FLAG_UNSEQUENCED;
		else if (flagStr == "reliable")
			flags = ENET_PACKET_FLAG_RELIABLE;
		else if (flagStr == "unreliable")
			flags = 0;
		else
			throw Napi::Error::New(env, "Unknown packet flag: " + flagStr);
	}

	if (!args.isNoneOrNil(dataIdx + 1))
		channelId = static_cast<enet_uint8>(args.checkInt(dataIdx + 1));

	ByteSpan bytes;
	if (!tryExtractBytes(env, args[dataIdx], bytes))
		throw Napi::TypeError::New(env, "Expected string, Buffer, Uint8Array, ArrayBuffer, or Data");

	ENetPacket *packet = enet_packet_create(bytes.ptr, bytes.size, flags);
	if (packet == nullptr)
		throw Napi::Error::New(env, "Failed to create packet");
	return packet;
}

// --- Object wrapping helpers ---

Napi::Value pushHost(Napi::Env env, ENetHost *host)
{
	EnetEnvState *es = getEnetEnvState(env);
	napi_value ctor = nullptr;
	if (napi_get_reference_value(env, es->hostCtor, &ctor) != napi_ok || ctor == nullptr)
		throw Napi::Error::New(env, "ENetHost constructor unavailable");

	napi_value instance = nullptr;
	if (napi_new_instance(env, ctor, 0, nullptr, &instance) != napi_ok || instance == nullptr)
		throw Napi::Error::New(env, "Failed to create ENetHost instance");

	auto *wrapper = new HostWrap();
	wrapper->env = env;
	wrapper->state = std::make_shared<HostState>();
	wrapper->state->host = host;

	Napi::Value mapCtor = env.Global().Get("Map");
	if (mapCtor.IsFunction())
	{
		Napi::Object map = mapCtor.As<Napi::Function>().New({});
		if (napi_create_reference(env, map, 1, &wrapper->peerCache) != napi_ok)
			wrapper->peerCache = nullptr;
	}

	if (napi_type_tag_object(env, instance, &ENET_HOST_TYPE_TAG) != napi_ok)
	{
		if (wrapper->peerCache != nullptr)
			napi_delete_reference(env, wrapper->peerCache);
		delete wrapper;
		throw Napi::Error::New(env, "Failed to tag ENetHost instance");
	}

	if (napi_wrap(env, instance, wrapper, finalizeHost, nullptr, nullptr) != napi_ok)
	{
		if (wrapper->peerCache != nullptr)
			napi_delete_reference(env, wrapper->peerCache);
		delete wrapper;
		throw Napi::Error::New(env, "Failed to wrap ENetHost instance");
	}

	return Napi::Value(env, instance);
}

Napi::Value pushPeer(Napi::Env env, HostWrap *hostWrap, ENetPeer *peer)
{
	if (hostWrap == nullptr || !hostWrap->state || hostWrap->state->host == nullptr)
		throw Napi::Error::New(env, "Cannot create peer for a destroyed host.");

	char keyBuf[32];
	std::snprintf(keyBuf, sizeof(keyBuf), "%p", static_cast<void *>(peer));

	if (hostWrap->peerCache != nullptr)
	{
		napi_value mapVal = nullptr;
		if (napi_get_reference_value(env, hostWrap->peerCache, &mapVal) == napi_ok && mapVal != nullptr)
		{
			Napi::Value existing = Napi::Object(env, mapVal).Get(keyBuf);
			if (existing.IsObject())
				return existing;
		}
	}

	EnetEnvState *es = getEnetEnvState(env);
	napi_value ctor = nullptr;
	if (napi_get_reference_value(env, es->peerCtor, &ctor) != napi_ok || ctor == nullptr)
		throw Napi::Error::New(env, "ENetPeer constructor unavailable");

	napi_value instance = nullptr;
	if (napi_new_instance(env, ctor, 0, nullptr, &instance) != napi_ok || instance == nullptr)
		throw Napi::Error::New(env, "Failed to create ENetPeer instance");

	auto *wrapper = new PeerWrap();
	wrapper->state = hostWrap->state;
	wrapper->peer = peer;

	if (napi_type_tag_object(env, instance, &ENET_PEER_TYPE_TAG) != napi_ok)
	{
		delete wrapper;
		throw Napi::Error::New(env, "Failed to tag ENetPeer instance");
	}

	if (napi_wrap(env, instance, wrapper, finalizePeer, nullptr, nullptr) != napi_ok)
	{
		delete wrapper;
		throw Napi::Error::New(env, "Failed to wrap ENetPeer instance");
	}

	Napi::Value result(env, instance);
	if (hostWrap->peerCache != nullptr)
	{
		napi_value mapVal = nullptr;
		if (napi_get_reference_value(env, hostWrap->peerCache, &mapVal) == napi_ok && mapVal != nullptr)
			Napi::Object(env, mapVal).Set(keyBuf, result);
	}

	return result;
}

Napi::Value pushEvent(Napi::Env env, HostWrap *hostWrap, ENetEvent &event)
{
	Napi::Object obj = Napi::Object::New(env);

	if (event.peer != nullptr)
		obj.Set("peer", pushPeer(env, hostWrap, event.peer));

	switch (event.type)
	{
	case ENET_EVENT_TYPE_CONNECT:
		obj.Set("type", Napi::String::New(env, "connect"));
		obj.Set("data", Napi::Number::New(env, event.data));
		break;
	case ENET_EVENT_TYPE_DISCONNECT:
		obj.Set("type", Napi::String::New(env, "disconnect"));
		obj.Set("data", Napi::Number::New(env, event.data));
		break;
	case ENET_EVENT_TYPE_RECEIVE:
	{
		obj.Set("type", Napi::String::New(env, "receive"));
		if (event.packet != nullptr)
		{
			const char *ptr = reinterpret_cast<const char *>(event.packet->data);
			size_t len = event.packet->dataLength;
			obj.Set("data", len > 0 && ptr != nullptr
				? Napi::String::New(env, ptr, len)
				: Napi::String::New(env, ""));
			obj.Set("dataBuffer", len > 0 && ptr != nullptr
				? Napi::Buffer<uint8_t>::Copy(env, event.packet->data, len)
				: Napi::Buffer<uint8_t>::New(env, 0));
			enet_packet_destroy(event.packet);
			event.packet = nullptr;
		}
		else
		{
			obj.Set("data", Napi::String::New(env, ""));
			obj.Set("dataBuffer", Napi::Buffer<uint8_t>::New(env, 0));
		}
		obj.Set("channel", Napi::Number::New(env, event.channelID));
		break;
	}
	default:
		obj.Set("type", Napi::String::New(env, "none"));
		break;
	}

	return obj;
}

size_t findPeerIndex(Napi::Env env, ENetPeer *peer)
{
	ENetHost *host = peer->host;
	for (size_t i = 0; i < host->peerCount; i++)
	{
		if (peer == &(host->peers[i]))
			return i;
	}
	throw Napi::Error::New(env, "enet: could not find peer id!");
}

// --- Host methods ---

napi_value w_host_service(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		HostWrap *w = checkHostSelf(env, args);
		ENetHost *host = w->state->host;

		int timeout = args.optInt(0, 0);
		ENetEvent event = {};
		int out = enet_host_service(host, &event, static_cast<enet_uint32>(timeout));
		if (out == 0)
			return env.Null();
		if (out < 0)
			throw Napi::Error::New(env, "Error during service");

		return pushEvent(env, w, event);
	});
}

napi_value w_host_check_events(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		HostWrap *w = checkHostSelf(env, args);
		ENetHost *host = w->state->host;

		ENetEvent event = {};
		int out = enet_host_check_events(host, &event);
		if (out == 0)
			return env.Null();
		if (out < 0)
			throw Napi::Error::New(env, "Error checking event");

		return pushEvent(env, w, event);
	});
}

napi_value w_host_compress_with_range_coder(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetHost *host = checkHostSelf(env, args)->state->host;
		int result = enet_host_compress_with_range_coder(host);
		return Napi::Boolean::New(env, result == 0);
	});
}

napi_value w_host_connect(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		HostWrap *w = checkHostSelf(env, args);
		ENetHost *host = w->state->host;

		ENetAddress address = parseAddress(env, args.checkString(0));
		size_t channelCount = static_cast<size_t>(args.optInt(1, 1));
		enet_uint32 data = static_cast<enet_uint32>(args.optInt(2, 0));

		ENetPeer *peer = enet_host_connect(host, &address, channelCount, data);
		if (peer == nullptr)
			throw Napi::Error::New(env, "Failed to create peer");

		return pushPeer(env, w, peer);
	});
}

napi_value w_host_flush(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetHost *host = checkHostSelf(env, args)->state->host;
		enet_host_flush(host);
		return env.Undefined();
	});
}

napi_value w_host_broadcast(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetHost *host = checkHostSelf(env, args)->state->host;

		enet_uint8 channelId = 0;
		ENetPacket *packet = readPacket(env, args, 0, channelId);
		enet_host_broadcast(host, channelId, packet);
		return env.Undefined();
	});
}

napi_value w_host_channel_limit(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetHost *host = checkHostSelf(env, args)->state->host;

		size_t limit = static_cast<size_t>(args.checkInt(0));
		enet_host_channel_limit(host, limit);
		return env.Undefined();
	});
}

napi_value w_host_bandwidth_limit(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetHost *host = checkHostSelf(env, args)->state->host;

		enet_uint32 incoming = static_cast<enet_uint32>(args.checkInt(0));
		enet_uint32 outgoing = static_cast<enet_uint32>(args.checkInt(1));
		enet_host_bandwidth_limit(host, incoming, outgoing);
		return env.Undefined();
	});
}

napi_value w_host_get_socket_address(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetHost *host = checkHostSelf(env, args)->state->host;

		ENetAddress address = {};
		enet_socket_get_address(host->socket, &address);

		char buf[64];
		std::snprintf(
			buf,
			sizeof(buf),
			"%u.%u.%u.%u:%u",
			static_cast<unsigned>(address.host & 0xFF),
			static_cast<unsigned>((address.host >> 8) & 0xFF),
			static_cast<unsigned>((address.host >> 16) & 0xFF),
			static_cast<unsigned>((address.host >> 24) & 0xFF),
			static_cast<unsigned>(address.port));
		return Napi::String::New(env, buf);
	});
}

napi_value w_host_total_sent_data(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetHost *host = checkHostSelf(env, args)->state->host;
		return Napi::Number::New(env, host->totalSentData);
	});
}

napi_value w_host_total_received_data(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetHost *host = checkHostSelf(env, args)->state->host;
		return Napi::Number::New(env, host->totalReceivedData);
	});
}

napi_value w_host_service_time(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetHost *host = checkHostSelf(env, args)->state->host;
		return Napi::Number::New(env, host->serviceTime);
	});
}

napi_value w_host_peer_count(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetHost *host = checkHostSelf(env, args)->state->host;
		return Napi::Number::New(env, static_cast<double>(host->peerCount));
	});
}

napi_value w_host_get_peer(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		HostWrap *w = checkHostSelf(env, args);
		ENetHost *host = w->state->host;

		int peerIndex = args.checkInt(0) - 1;
		if (peerIndex < 0 || static_cast<size_t>(peerIndex) >= host->peerCount)
			throw Napi::RangeError::New(env, "Invalid peer index");

		ENetPeer *peer = &(host->peers[peerIndex]);
		return pushPeer(env, w, peer);
	});
}

napi_value w_host_destroy(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		HostWrap *w = tryUnwrapHost(env, args.thisValue());
		if (w == nullptr)
			throw Napi::TypeError::New(env, "Expected ENetHost receiver");

		if (w->state)
			w->state->destroy();

		if (w->peerCache != nullptr)
		{
			napi_delete_reference(env, w->peerCache);
			w->peerCache = nullptr;
		}

		return env.Undefined();
	});
}

// --- Peer methods ---

napi_value w_peer_connect_id(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;
		return Napi::Number::New(env, peer->connectID);
	});
}

napi_value w_peer_disconnect(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;
		enet_uint32 data = args.isNoneOrNil(0) ? 0 : static_cast<enet_uint32>(args.checkNumber(0));
		enet_peer_disconnect(peer, data);
		return env.Undefined();
	});
}

napi_value w_peer_disconnect_now(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;
		enet_uint32 data = args.isNoneOrNil(0) ? 0 : static_cast<enet_uint32>(args.checkNumber(0));
		enet_peer_disconnect_now(peer, data);
		return env.Undefined();
	});
}

napi_value w_peer_disconnect_later(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;
		enet_uint32 data = args.isNoneOrNil(0) ? 0 : static_cast<enet_uint32>(args.checkNumber(0));
		enet_peer_disconnect_later(peer, data);
		return env.Undefined();
	});
}

napi_value w_peer_index(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;
		size_t index = findPeerIndex(env, peer);
		return Napi::Number::New(env, static_cast<double>(index + 1));
	});
}

napi_value w_peer_ping(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;
		enet_peer_ping(peer);
		return env.Undefined();
	});
}

napi_value w_peer_ping_interval(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;

		if (args.length() > 0 && !args.isNoneOrNil(0))
		{
			enet_uint32 interval = static_cast<enet_uint32>(args.checkNumber(0));
			enet_peer_ping_interval(peer, interval);
		}

		return Napi::Number::New(env, peer->pingInterval);
	});
}

napi_value w_peer_reset(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;
		enet_peer_reset(peer);
		return env.Undefined();
	});
}

napi_value w_peer_send(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;

		enet_uint8 channelId = 0;
		ENetPacket *packet = readPacket(env, args, 0, channelId);
		int ret = enet_peer_send(peer, channelId, packet);
		if (ret < 0)
			enet_packet_destroy(packet);

		return Napi::Number::New(env, ret);
	});
}

napi_value w_peer_state(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;

		const char *stateStr = "unknown";
		switch (peer->state)
		{
		case ENET_PEER_STATE_DISCONNECTED:
			stateStr = "disconnected";
			break;
		case ENET_PEER_STATE_CONNECTING:
			stateStr = "connecting";
			break;
		case ENET_PEER_STATE_ACKNOWLEDGING_CONNECT:
			stateStr = "acknowledging_connect";
			break;
		case ENET_PEER_STATE_CONNECTION_PENDING:
			stateStr = "connection_pending";
			break;
		case ENET_PEER_STATE_CONNECTION_SUCCEEDED:
			stateStr = "connection_succeeded";
			break;
		case ENET_PEER_STATE_CONNECTED:
			stateStr = "connected";
			break;
		case ENET_PEER_STATE_DISCONNECT_LATER:
			stateStr = "disconnect_later";
			break;
		case ENET_PEER_STATE_DISCONNECTING:
			stateStr = "disconnecting";
			break;
		case ENET_PEER_STATE_ACKNOWLEDGING_DISCONNECT:
			stateStr = "acknowledging_disconnect";
			break;
		case ENET_PEER_STATE_ZOMBIE:
			stateStr = "zombie";
			break;
		default:
			break;
		}

		return Napi::String::New(env, stateStr);
	});
}

napi_value w_peer_receive(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;

		enet_uint8 channelId = 0;
		ENetPacket *packet = enet_peer_receive(peer, &channelId);
		if (packet == nullptr)
			return env.Null();

		const char *ptr = reinterpret_cast<const char *>(packet->data);
		size_t len = packet->dataLength;
		Napi::String data = (len > 0 && ptr != nullptr)
			? Napi::String::New(env, ptr, len)
			: Napi::String::New(env, "");
		Napi::Number channel = Napi::Number::New(env, channelId);
		enet_packet_destroy(packet);

		return makeTuple(env, { data, channel });
	});
}

napi_value w_peer_round_trip_time(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;

		if (args.length() > 0 && !args.isNoneOrNil(0))
			peer->roundTripTime = static_cast<enet_uint32>(args.checkNumber(0));

		return Napi::Number::New(env, peer->roundTripTime);
	});
}

napi_value w_peer_last_round_trip_time(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;

		if (args.length() > 0 && !args.isNoneOrNil(0))
			peer->lastRoundTripTime = static_cast<enet_uint32>(args.checkNumber(0));

		return Napi::Number::New(env, peer->lastRoundTripTime);
	});
}

napi_value w_peer_throttle_configure(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;

		enet_uint32 interval = static_cast<enet_uint32>(args.checkNumber(0));
		enet_uint32 acceleration = static_cast<enet_uint32>(args.checkNumber(1));
		enet_uint32 deceleration = static_cast<enet_uint32>(args.checkNumber(2));
		enet_peer_throttle_configure(peer, interval, acceleration, deceleration);
		return env.Undefined();
	});
}

napi_value w_peer_timeout(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;

		enet_uint32 timeoutLimit = static_cast<enet_uint32>(args.optInt(0, 0));
		enet_uint32 timeoutMinimum = static_cast<enet_uint32>(args.optInt(1, 0));
		enet_uint32 timeoutMaximum = static_cast<enet_uint32>(args.optInt(2, 0));
		enet_peer_timeout(peer, timeoutLimit, timeoutMinimum, timeoutMaximum);

		return makeTuple(env, {
			Napi::Number::New(env, peer->timeoutLimit),
			Napi::Number::New(env, peer->timeoutMinimum),
			Napi::Number::New(env, peer->timeoutMaximum),
		});
	});
}

napi_value w_peer_toString(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ENetPeer *peer = checkPeerSelf(env, args)->peer;

		char hostStr[128] = { 0 };
		if (enet_address_get_host_ip(&peer->address, hostStr, sizeof(hostStr)) != 0)
			std::snprintf(hostStr, sizeof(hostStr), "0.0.0.0");

		char buf[160];
		std::snprintf(buf, sizeof(buf), "%s:%u", hostStr, static_cast<unsigned>(peer->address.port));
		return Napi::String::New(env, buf);
	});
}

// --- Module functions ---

napi_value w_host_create(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		ensureEnetInitialized();

		bool haveAddress = !args.isNoneOrNil(0);
		ENetAddress address = {};
		if (haveAddress)
			address = parseAddress(env, args.checkString(0));

		size_t peerCount = static_cast<size_t>(args.optInt(1, 64));
		size_t channelCount = static_cast<size_t>(args.optInt(2, 1));
		enet_uint32 inBandwidth = static_cast<enet_uint32>(args.optInt(3, 0));
		enet_uint32 outBandwidth = static_cast<enet_uint32>(args.optInt(4, 0));

		ENetHost *host = enet_host_create(
			haveAddress ? &address : nullptr,
			peerCount,
			channelCount,
			inBandwidth,
			outBandwidth);
		if (host == nullptr)
			throw Napi::Error::New(env, "enet: failed to create host (already listening?)");

		return pushHost(env, host);
	});
}

napi_value w_linked_version(napi_env rawEnv, napi_callback_info /*info*/)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		ENetVersion version = enet_linked_version();
		char buf[32];
		std::snprintf(
			buf,
			sizeof(buf),
			"%d.%d.%d",
			ENET_VERSION_GET_MAJOR(version),
			ENET_VERSION_GET_MINOR(version),
			ENET_VERSION_GET_PATCH(version));
		return Napi::String::New(env, buf);
	});
}

} // namespace

Napi::Object openEnet(Napi::Env env)
{
	ensureEnetInitialized();
	getEnetEnvState(env);

	return registerModule(env, nullptr, "enet", {
		{ "host_create", w_host_create },
		{ "linked_version", w_linked_version },
	});
}

} // namespace lovejs
