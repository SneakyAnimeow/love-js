/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#define CGLTF_IMPLEMENTATION
#define FAST_OBJ_IMPLEMENTATION
#include "libraries/cgltf/cgltf.h"
#include "libraries/fast_obj/fast_obj.h"

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "common/Module.h"
#include "modules/filesystem/Filesystem.h"
#include "modules/filesystem/FileData.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace lovejs
{
namespace
{

// ---------------------------------------------------------------------------
// Internal parsed representation (serialized to JS at the end).
// ---------------------------------------------------------------------------

struct Bounds
{
	bool has = false;
	float min[3] = { 0.0f, 0.0f, 0.0f };
	float max[3] = { 0.0f, 0.0f, 0.0f };

	void add(float x, float y, float z)
	{
		if (!has)
		{
			has = true;
			min[0] = max[0] = x;
			min[1] = max[1] = y;
			min[2] = max[2] = z;
			return;
		}
		min[0] = (std::min)(min[0], x);
		min[1] = (std::min)(min[1], y);
		min[2] = (std::min)(min[2], z);
		max[0] = (std::max)(max[0], x);
		max[1] = (std::max)(max[1], y);
		max[2] = (std::max)(max[2], z);
	}

	void merge(const Bounds &other)
	{
		if (!other.has)
			return;
		if (!has)
		{
			*this = other;
			return;
		}
		for (int i = 0; i < 3; ++i)
		{
			min[i] = (std::min)(min[i], other.min[i]);
			max[i] = (std::max)(max[i], other.max[i]);
		}
	}
};

struct ParsedTexture
{
	std::string name;
	std::string uri;
	std::string mimeType;
	bool hasBytes = false;
	std::vector<uint8_t> bytes;
};

struct ParsedMaterial
{
	std::string name;
	float baseColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	float metallic = 0.0f;
	float roughness = 0.6f;
	float emissive[3] = { 0.0f, 0.0f, 0.0f };
	float alphaCutoff = 0.0f;
	bool doubleSided = false;
	bool unlit = false;
	int baseColorTextureIndex = -1;
	int normalTextureIndex = -1;
	int metallicRoughnessTextureIndex = -1;
	int emissiveTextureIndex = -1;
	int aoTextureIndex = -1;
};

struct ParsedPrimitive
{
	int materialIndex = -1;
	std::vector<float> vertices; // 8 floats per vertex: px,py,pz,u,v,nx,ny,nz
	std::vector<uint32_t> indices;
	bool skinned = false;
	std::vector<float> joints;  // 4 floats per vertex
	std::vector<float> weights; // 4 floats per vertex
	Bounds bounds;
};

struct ParsedMesh
{
	std::string name;
	std::vector<ParsedPrimitive> primitives;
};

struct ParsedNode
{
	std::string name;
	int parent = -1;
	std::vector<int> children;
	int meshIndex = -1;
	int skinIndex = -1;
	float translation[3] = { 0.0f, 0.0f, 0.0f };
	float rotation[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	float scale[3] = { 1.0f, 1.0f, 1.0f };
	bool hasMatrix = false;
	float matrix[16] = {
		1.0f, 0.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 1.0f, 0.0f,
		0.0f, 0.0f, 0.0f, 1.0f
	};
};

struct ParsedSkin
{
	std::string name;
	std::vector<int> joints;
	std::vector<float> inverseBindMatrices;
};

struct ParsedAnimationChannel
{
	int targetNode = -1;
	std::string path;
	std::string interpolation;
	std::vector<float> times;
	std::vector<float> values;
};

struct ParsedAnimation
{
	std::string name;
	float duration = 0.0f;
	std::vector<ParsedAnimationChannel> channels;
};

struct ParsedModel
{
	std::vector<ParsedTexture> textures;
	std::vector<ParsedMaterial> materials;
	std::vector<ParsedMesh> meshes;
	std::vector<ParsedNode> nodes;
	std::vector<int> rootNodes;
	std::vector<ParsedSkin> skins;
	std::vector<ParsedAnimation> animations;
	Bounds bounds;
};

// ---------------------------------------------------------------------------
// String / path helpers.
// ---------------------------------------------------------------------------

static std::string toLowerAscii(const std::string &s)
{
	std::string out = s;
	for (char &c : out)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return out;
}

static std::string extensionLower(const std::string &path)
{
	size_t slash = path.find_last_of("/\\");
	size_t dot = path.find_last_of('.');
	if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
		return "";
	return toLowerAscii(path.substr(dot + 1));
}

static std::string dirName(const std::string &path)
{
	size_t p = path.find_last_of("/\\");
	if (p == std::string::npos)
		return "";
	if (p == 0)
		return path.substr(0, 1);
	return path.substr(0, p);
}

static std::string baseName(const std::string &path)
{
	size_t p = path.find_last_of("/\\");
	if (p == std::string::npos)
		return path;
	return path.substr(p + 1);
}

static bool isAbsolutePath(const std::string &path)
{
	if (path.empty())
		return false;
	if (path[0] == '/' || path[0] == '\\')
		return true;
	if (path.size() >= 2 && std::isalpha(static_cast<unsigned char>(path[0])) && path[1] == ':')
		return true;
	return false;
}

static std::string joinPath(const std::string &dir, const std::string &rel)
{
	if (dir.empty())
		return rel;
	if (rel.empty())
		return dir;
	if (isAbsolutePath(rel))
		return rel;
	char last = dir.back();
	if (last == '/' || last == '\\')
		return dir + rel;
	return dir + "/" + rel;
}

static std::string normalizeSlashes(std::string path)
{
	for (char &c : path)
	{
		if (c == '\\')
			c = '/';
	}
	return path;
}

// ---------------------------------------------------------------------------
// File reading: PhysFS first, then host filesystem.
// ---------------------------------------------------------------------------

static bool readBytes(const std::string &path, std::vector<uint8_t> &out)
{
	out.clear();
	if (path.empty())
		return false;

	auto *fs = love::Module::getInstance<love::filesystem::Filesystem>(love::Module::M_FILESYSTEM);
	if (fs != nullptr)
	{
		love::filesystem::FileData *fd = nullptr;
		try
		{
			fd = fs->read(path.c_str());
		}
		catch (...)
		{
			fd = nullptr;
		}

		if (fd != nullptr)
		{
			const uint8_t *ptr = static_cast<const uint8_t *>(fd->getData());
			size_t size = fd->getSize();
			if (ptr != nullptr && size > 0)
				out.assign(ptr, ptr + size);
			fd->release();
			return true;
		}
	}

	std::ifstream file(path, std::ios::binary);
	if (!file)
		return false;

	file.seekg(0, std::ios::end);
	std::streamoff size = file.tellg();
	if (size < 0)
		return false;
	file.seekg(0, std::ios::beg);

	out.resize(static_cast<size_t>(size));
	if (size > 0)
	{
		file.read(reinterpret_cast<char *>(out.data()), size);
		if (!file)
		{
			out.clear();
			return false;
		}
	}
	return true;
}

// ---------------------------------------------------------------------------
// Geometry helpers.
// ---------------------------------------------------------------------------

static void normalizeVec3(float v[3], const float fallback[3])
{
	float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
	if (len > 1e-12f)
	{
		v[0] /= len;
		v[1] /= len;
		v[2] /= len;
	}
	else
	{
		v[0] = fallback[0];
		v[1] = fallback[1];
		v[2] = fallback[2];
	}
}

static void faceNormal(const float p0[3], const float p1[3], const float p2[3], float out[3])
{
	float ux = p1[0] - p0[0];
	float uy = p1[1] - p0[1];
	float uz = p1[2] - p0[2];
	float vx = p2[0] - p0[0];
	float vy = p2[1] - p0[1];
	float vz = p2[2] - p0[2];

	out[0] = uy * vz - uz * vy;
	out[1] = uz * vx - ux * vz;
	out[2] = ux * vy - uy * vx;

	const float fallback[3] = { 0.0f, 0.0f, 1.0f };
	normalizeVec3(out, fallback);
}

// ---------------------------------------------------------------------------
// Format detection helpers.
// ---------------------------------------------------------------------------

enum class ModelFormat
{
	Unknown,
	Gltf,
	Obj,
	Stl
};

static uint32_t readLE32(const uint8_t *p)
{
	return static_cast<uint32_t>(p[0]) |
		(static_cast<uint32_t>(p[1]) << 8) |
		(static_cast<uint32_t>(p[2]) << 16) |
		(static_cast<uint32_t>(p[3]) << 24);
}

static float readLEFloat(const uint8_t *p)
{
	uint32_t bits = readLE32(p);
	float value = 0.0f;
	std::memcpy(&value, &bits, sizeof(value));
	return value;
}

static bool looksLikeBinaryStl(const std::vector<uint8_t> &bytes, uint32_t &triCountOut)
{
	if (bytes.size() < 84)
		return false;
	uint32_t count = readLE32(bytes.data() + 80);
	uint64_t expected = 84ULL + static_cast<uint64_t>(count) * 50ULL;
	if (static_cast<uint64_t>(bytes.size()) != expected)
		return false;
	triCountOut = count;
	return true;
}

static bool containsTokenCI(const std::vector<uint8_t> &bytes, const char *needle, size_t limit)
{
	size_t nlen = std::strlen(needle);
	if (nlen == 0 || bytes.size() < nlen)
		return false;
	size_t end = (std::min)(bytes.size(), limit);
	for (size_t i = 0; i + nlen <= end; ++i)
	{
		bool match = true;
		for (size_t j = 0; j < nlen; ++j)
		{
			char a = static_cast<char>(std::tolower(static_cast<unsigned char>(bytes[i + j])));
			char b = static_cast<char>(std::tolower(static_cast<unsigned char>(needle[j])));
			if (a != b)
			{
				match = false;
				break;
			}
		}
		if (match)
			return true;
	}
	return false;
}

static bool looksLikeAsciiStl(const std::vector<uint8_t> &bytes)
{
	size_t i = 0;
	if (bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF)
		i = 3;
	while (i < bytes.size() && std::isspace(static_cast<unsigned char>(bytes[i])))
		++i;
	if (i + 5 > bytes.size())
		return false;
	const char *solid = "solid";
	for (size_t k = 0; k < 5; ++k)
	{
		char c = static_cast<char>(std::tolower(static_cast<unsigned char>(bytes[i + k])));
		if (c != solid[k])
			return false;
	}
	return containsTokenCI(bytes, "facet", 1024 * 1024) && containsTokenCI(bytes, "vertex", 1024 * 1024);
}

static bool looksLikeObj(const std::vector<uint8_t> &bytes)
{
	size_t limit = (std::min)(bytes.size(), static_cast<size_t>(256 * 1024));
	size_t pos = 0;
	if (limit >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF)
		pos = 3;

	int linesChecked = 0;
	while (pos < limit && linesChecked < 512)
	{
		size_t lineStart = pos;
		while (pos < limit && bytes[pos] != '\n')
			++pos;
		size_t lineEnd = pos;
		if (pos < limit)
			++pos;

		size_t p = lineStart;
		while (p < lineEnd && (bytes[p] == ' ' || bytes[p] == '\t' || bytes[p] == '\r'))
			++p;
		if (p >= lineEnd || bytes[p] == '#')
			continue;

		++linesChecked;
		auto tokenMatches = [&](const char *tok) -> bool
		{
			size_t len = std::strlen(tok);
			if (p + len > lineEnd)
				return false;
			for (size_t k = 0; k < len; ++k)
			{
				if (bytes[p + k] != static_cast<uint8_t>(tok[k]))
					return false;
			}
			if (p + len == lineEnd)
				return true;
			uint8_t next = bytes[p + len];
			return next == ' ' || next == '\t' || next == '\r' || next == '\n';
		};

		if (tokenMatches("v") || tokenMatches("vt") || tokenMatches("vn") ||
			tokenMatches("f") || tokenMatches("o") || tokenMatches("g") ||
			tokenMatches("mtllib") || tokenMatches("usemtl"))
			return true;
	}
	return false;
}

static ModelFormat detectFormat(const std::string &filename, const std::vector<uint8_t> &bytes)
{
	std::string ext = extensionLower(filename);

	if (ext == "glb" || ext == "gltf")
		return ModelFormat::Gltf;

	if (bytes.size() >= 4 && std::memcmp(bytes.data(), "glTF", 4) == 0)
		return ModelFormat::Gltf;

	size_t first = 0;
	if (bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF)
		first = 3;
	while (first < bytes.size() && std::isspace(static_cast<unsigned char>(bytes[first])))
		++first;
	if (first < bytes.size() && bytes[first] == '{')
		return ModelFormat::Gltf;

	if (ext == "obj")
		return ModelFormat::Obj;
	if (ext == "stl")
		return ModelFormat::Stl;

	uint32_t triCount = 0;
	if (looksLikeBinaryStl(bytes, triCount))
		return ModelFormat::Stl;
	if (looksLikeAsciiStl(bytes))
		return ModelFormat::Stl;
	if (looksLikeObj(bytes))
		return ModelFormat::Obj;

	return ModelFormat::Unknown;
}

// ---------------------------------------------------------------------------
// glTF / GLB parsing.
// ---------------------------------------------------------------------------

struct CgltfDataGuard
{
	cgltf_data *data = nullptr;

	~CgltfDataGuard()
	{
		if (data != nullptr)
			cgltf_free(data);
	}
};

static const char *cgltfResultString(cgltf_result result)
{
	switch (result)
	{
	case cgltf_result_success:
		return "success";
	case cgltf_result_data_too_short:
		return "data too short";
	case cgltf_result_unknown_format:
		return "unknown format";
	case cgltf_result_invalid_json:
		return "invalid JSON";
	case cgltf_result_invalid_gltf:
		return "invalid glTF";
	case cgltf_result_invalid_options:
		return "invalid options";
	case cgltf_result_file_not_found:
		return "file not found";
	case cgltf_result_io_error:
		return "I/O error";
	case cgltf_result_out_of_memory:
		return "out of memory";
	case cgltf_result_legacy_gltf:
		return "legacy glTF";
	default:
		return "unknown error";
	}
}

static cgltf_result cgltfReadFile(
	const cgltf_memory_options *memoryOptions,
	const cgltf_file_options * /*fileOptions*/,
	const char *path,
	cgltf_size *size,
	void **data)
{
	if (path == nullptr || size == nullptr || data == nullptr)
		return cgltf_result_invalid_options;

	std::vector<uint8_t> bytes;
	if (!readBytes(path, bytes))
		return cgltf_result_file_not_found;

	cgltf_size count = static_cast<cgltf_size>(bytes.size());
	cgltf_size allocSize = count > 0 ? count : 1;

	void *buffer = nullptr;
	if (memoryOptions != nullptr && memoryOptions->alloc_func != nullptr)
		buffer = memoryOptions->alloc_func(memoryOptions->user_data, allocSize);
	else
		buffer = std::malloc(static_cast<size_t>(allocSize));

	if (buffer == nullptr)
		return cgltf_result_out_of_memory;

	if (count > 0)
		std::memcpy(buffer, bytes.data(), bytes.size());

	*size = count;
	*data = buffer;
	return cgltf_result_success;
}

static void cgltfReleaseFile(
	const cgltf_memory_options *memoryOptions,
	const cgltf_file_options * /*fileOptions*/,
	void *data,
	cgltf_size /*size*/)
{
	if (data == nullptr)
		return;
	if (memoryOptions != nullptr && memoryOptions->free_func != nullptr)
		memoryOptions->free_func(memoryOptions->user_data, data);
	else
		std::free(data);
}

static int nodeIndex(const cgltf_data *data, const cgltf_node *node)
{
	if (node == nullptr || data->nodes == nullptr)
		return -1;
	const cgltf_node *begin = data->nodes;
	const cgltf_node *end = data->nodes + data->nodes_count;
	if (node < begin || node >= end)
		return -1;
	return static_cast<int>(node - begin);
}

static int meshIndex(const cgltf_data *data, const cgltf_mesh *mesh)
{
	if (mesh == nullptr || data->meshes == nullptr)
		return -1;
	const cgltf_mesh *begin = data->meshes;
	const cgltf_mesh *end = data->meshes + data->meshes_count;
	if (mesh < begin || mesh >= end)
		return -1;
	return static_cast<int>(mesh - begin);
}

static int skinIndex(const cgltf_data *data, const cgltf_skin *skin)
{
	if (skin == nullptr || data->skins == nullptr)
		return -1;
	const cgltf_skin *begin = data->skins;
	const cgltf_skin *end = data->skins + data->skins_count;
	if (skin < begin || skin >= end)
		return -1;
	return static_cast<int>(skin - begin);
}

static int materialIndex(const cgltf_data *data, const cgltf_material *material)
{
	if (material == nullptr || data->materials == nullptr)
		return -1;
	const cgltf_material *begin = data->materials;
	const cgltf_material *end = data->materials + data->materials_count;
	if (material < begin || material >= end)
		return -1;
	return static_cast<int>(material - begin);
}

static int imageIndex(const cgltf_data *data, const cgltf_image *image)
{
	if (image == nullptr || data->images == nullptr)
		return -1;
	const cgltf_image *begin = data->images;
	const cgltf_image *end = data->images + data->images_count;
	if (image < begin || image >= end)
		return -1;
	return static_cast<int>(image - begin);
}

static int textureViewImageIndex(const cgltf_data *data, const cgltf_texture_view &view)
{
	if (view.texture == nullptr || view.texture->image == nullptr)
		return -1;
	return imageIndex(data, view.texture->image);
}

static std::string extractDataUriMimeType(const std::string &uri)
{
	// data:[<mediatype>][;base64],<data>
	size_t comma = uri.find(',');
	if (comma == std::string::npos)
		return "";
	std::string header = uri.substr(5, comma - 5);
	size_t semi = header.find(';');
	if (semi != std::string::npos)
		header = header.substr(0, semi);
	return header;
}

static std::vector<uint8_t> decodeDataUriBase64(const std::string &uri)
{
	std::vector<uint8_t> result;
	size_t comma = uri.find(',');
	if (comma == std::string::npos)
		return result;

	std::string header = toLowerAscii(uri.substr(0, comma));
	if (header.size() < 7 || header.compare(header.size() - 7, 7, ";base64") != 0)
		return result;

	std::string clean;
	clean.reserve(uri.size() - comma);
	for (size_t i = comma + 1; i < uri.size(); ++i)
	{
		char c = uri[i];
		if (std::isalnum(static_cast<unsigned char>(c)) || c == '+' || c == '/' || c == '=')
			clean.push_back(c);
	}

	size_t nonPadding = clean.size();
	while (nonPadding > 0 && clean[nonPadding - 1] == '=')
		--nonPadding;
	size_t decodedSize = (nonPadding * 3) / 4;
	if (decodedSize == 0)
		return result;

	cgltf_options options = {};
	void *decoded = nullptr;
	cgltf_result res = cgltf_load_buffer_base64(&options, static_cast<cgltf_size>(decodedSize), clean.c_str(), &decoded);
	if (res == cgltf_result_success && decoded != nullptr)
	{
		const uint8_t *ptr = static_cast<const uint8_t *>(decoded);
		result.assign(ptr, ptr + decodedSize);
		std::free(decoded);
	}
	return result;
}

static void parseGltfTexture(const cgltf_image &image, const std::string &baseDir, ParsedTexture &out)
{
	out.name = image.name != nullptr ? image.name : "";
	out.mimeType = image.mime_type != nullptr ? image.mime_type : "";

	if (image.buffer_view != nullptr)
	{
		const uint8_t *ptr = cgltf_buffer_view_data(image.buffer_view);
		cgltf_size size = image.buffer_view->size;
		if (ptr != nullptr && size > 0)
			out.bytes.assign(ptr, ptr + size);
		out.hasBytes = true;
		return;
	}

	if (image.uri != nullptr)
	{
		std::string uri = image.uri;
		if (uri.compare(0, 5, "data:") == 0)
		{
			if (out.mimeType.empty())
				out.mimeType = extractDataUriMimeType(uri);
			out.bytes = decodeDataUriBase64(uri);
			out.hasBytes = true;
		}
		else
		{
			std::string decoded = uri;
			if (!decoded.empty())
				cgltf_decode_uri(decoded.data());
			if (!isAbsolutePath(decoded))
				out.uri = normalizeSlashes(joinPath(baseDir, decoded));
			else
				out.uri = normalizeSlashes(decoded);
		}
	}
}

static ParsedModel parseGltf(const std::vector<uint8_t> &bytes, const std::string &gltfPath, const std::string &baseDir)
{
	ParsedModel model;

	cgltf_options options = {};
	options.file.read = &cgltfReadFile;
	options.file.release = &cgltfReleaseFile;

	cgltf_data *raw = nullptr;
	cgltf_result res = cgltf_parse(&options, bytes.data(), static_cast<cgltf_size>(bytes.size()), &raw);
	if (res != cgltf_result_success || raw == nullptr)
		throw std::runtime_error(std::string("Failed to parse glTF: ") + cgltfResultString(res));

	CgltfDataGuard guard;
	guard.data = raw;

	res = cgltf_load_buffers(&options, raw, gltfPath.c_str());
	if (res != cgltf_result_success)
		throw std::runtime_error(std::string("Failed to load glTF buffers: ") + cgltfResultString(res));

	// Validation failures are non-fatal; we still extract whatever is usable.
	(void)cgltf_validate(raw);

	// Textures (represented per image, indexed by image index).
	model.textures.reserve(raw->images_count);
	for (cgltf_size i = 0; i < raw->images_count; ++i)
	{
		ParsedTexture tex;
		parseGltfTexture(raw->images[i], baseDir, tex);
		model.textures.push_back(std::move(tex));
	}

	// Materials.
	model.materials.reserve(raw->materials_count);
	for (cgltf_size i = 0; i < raw->materials_count; ++i)
	{
		const cgltf_material &mat = raw->materials[i];
		ParsedMaterial out;
		out.name = mat.name != nullptr ? mat.name : "";

		out.baseColor[0] = mat.pbr_metallic_roughness.base_color_factor[0];
		out.baseColor[1] = mat.pbr_metallic_roughness.base_color_factor[1];
		out.baseColor[2] = mat.pbr_metallic_roughness.base_color_factor[2];
		out.baseColor[3] = mat.pbr_metallic_roughness.base_color_factor[3];

		if (mat.has_pbr_metallic_roughness)
		{
			out.metallic = mat.pbr_metallic_roughness.metallic_factor;
			out.roughness = mat.pbr_metallic_roughness.roughness_factor;
		}
		else
		{
			out.metallic = 0.0f;
			out.roughness = 0.6f;
		}

		out.emissive[0] = mat.emissive_factor[0];
		out.emissive[1] = mat.emissive_factor[1];
		out.emissive[2] = mat.emissive_factor[2];
		out.alphaCutoff = mat.alpha_mode == cgltf_alpha_mode_mask ? mat.alpha_cutoff : 0.0f;
		out.doubleSided = mat.double_sided != 0;
		out.unlit = mat.unlit != 0;
		out.baseColorTextureIndex = textureViewImageIndex(raw, mat.pbr_metallic_roughness.base_color_texture);
		out.normalTextureIndex = textureViewImageIndex(raw, mat.normal_texture);
		out.metallicRoughnessTextureIndex = textureViewImageIndex(raw, mat.pbr_metallic_roughness.metallic_roughness_texture);
		out.emissiveTextureIndex = textureViewImageIndex(raw, mat.emissive_texture);
		out.aoTextureIndex = textureViewImageIndex(raw, mat.occlusion_texture);
		model.materials.push_back(std::move(out));
	}

	// Meshes / primitives.
	model.meshes.reserve(raw->meshes_count);
	for (cgltf_size mi = 0; mi < raw->meshes_count; ++mi)
	{
		const cgltf_mesh &mesh = raw->meshes[mi];
		ParsedMesh parsedMesh;
		parsedMesh.name = mesh.name != nullptr ? mesh.name : "";

		for (cgltf_size pi = 0; pi < mesh.primitives_count; ++pi)
		{
			const cgltf_primitive &prim = mesh.primitives[pi];
			if (prim.type != cgltf_primitive_type_triangles &&
				prim.type != cgltf_primitive_type_triangle_strip &&
				prim.type != cgltf_primitive_type_triangle_fan)
				continue;

			const cgltf_accessor *posAcc = cgltf_find_accessor(&prim, cgltf_attribute_type_position, 0);
			if (posAcc == nullptr || posAcc->count == 0)
				continue;

			size_t vertexCount = static_cast<size_t>(posAcc->count);
			std::vector<float> vertices(vertexCount * 8, 0.0f);
			Bounds bounds;

			for (size_t i = 0; i < vertexCount; ++i)
			{
				float p[3] = { 0.0f, 0.0f, 0.0f };
				cgltf_accessor_read_float(posAcc, static_cast<cgltf_size>(i), p, 3);
				vertices[i * 8 + 0] = p[0];
				vertices[i * 8 + 1] = p[1];
				vertices[i * 8 + 2] = p[2];
				bounds.add(p[0], p[1], p[2]);
			}

			const cgltf_accessor *uvAcc = cgltf_find_accessor(&prim, cgltf_attribute_type_texcoord, 0);
			if (uvAcc != nullptr)
			{
				size_t uvCount = (std::min)(vertexCount, static_cast<size_t>(uvAcc->count));
				for (size_t i = 0; i < uvCount; ++i)
				{
					float uv[2] = { 0.0f, 0.0f };
					cgltf_accessor_read_float(uvAcc, static_cast<cgltf_size>(i), uv, 2);
					vertices[i * 8 + 3] = uv[0];
					vertices[i * 8 + 4] = uv[1];
				}
			}

			const cgltf_accessor *normalAcc = cgltf_find_accessor(&prim, cgltf_attribute_type_normal, 0);
			bool hasNormals = normalAcc != nullptr;
			if (hasNormals)
			{
				size_t normalCount = (std::min)(vertexCount, static_cast<size_t>(normalAcc->count));
				for (size_t i = 0; i < normalCount; ++i)
				{
					float n[3] = { 0.0f, 0.0f, 1.0f };
					cgltf_accessor_read_float(normalAcc, static_cast<cgltf_size>(i), n, 3);
					vertices[i * 8 + 5] = n[0];
					vertices[i * 8 + 6] = n[1];
					vertices[i * 8 + 7] = n[2];
				}
			}

			// Raw index stream (or sequential if non-indexed).
			std::vector<uint32_t> sourceIndices;
			if (prim.indices != nullptr)
			{
				size_t indexCount = static_cast<size_t>(prim.indices->count);
				sourceIndices.resize(indexCount);
				for (size_t i = 0; i < indexCount; ++i)
					sourceIndices[i] = static_cast<uint32_t>(cgltf_accessor_read_index(prim.indices, static_cast<cgltf_size>(i)));
			}
			else
			{
				sourceIndices.resize(vertexCount);
				for (size_t i = 0; i < vertexCount; ++i)
					sourceIndices[i] = static_cast<uint32_t>(i);
			}

			std::vector<uint32_t> indices;
			if (prim.type == cgltf_primitive_type_triangles)
			{
				indices = std::move(sourceIndices);
				if (indices.size() % 3 != 0)
					indices.resize(indices.size() - (indices.size() % 3));
			}
			else if (prim.type == cgltf_primitive_type_triangle_strip)
			{
				for (size_t i = 0; i + 2 < sourceIndices.size(); ++i)
				{
					if ((i & 1) == 0)
					{
						indices.push_back(sourceIndices[i]);
						indices.push_back(sourceIndices[i + 1]);
						indices.push_back(sourceIndices[i + 2]);
					}
					else
					{
						indices.push_back(sourceIndices[i + 1]);
						indices.push_back(sourceIndices[i]);
						indices.push_back(sourceIndices[i + 2]);
					}
				}
			}
			else // triangle fan
			{
				for (size_t i = 1; i + 1 < sourceIndices.size(); ++i)
				{
					indices.push_back(sourceIndices[0]);
					indices.push_back(sourceIndices[i]);
					indices.push_back(sourceIndices[i + 1]);
				}
			}

			if (!hasNormals)
			{
				std::vector<float> accum(vertexCount * 3, 0.0f);
				for (size_t t = 0; t + 2 < indices.size(); t += 3)
				{
					uint32_t ia = indices[t];
					uint32_t ib = indices[t + 1];
					uint32_t ic = indices[t + 2];
					if (ia >= vertexCount || ib >= vertexCount || ic >= vertexCount)
						continue;

					const float *pa = &vertices[static_cast<size_t>(ia) * 8];
					const float *pb = &vertices[static_cast<size_t>(ib) * 8];
					const float *pc = &vertices[static_cast<size_t>(ic) * 8];

					float ux = pb[0] - pa[0], uy = pb[1] - pa[1], uz = pb[2] - pa[2];
					float vx = pc[0] - pa[0], vy = pc[1] - pa[1], vz = pc[2] - pa[2];
					float nx = uy * vz - uz * vy;
					float ny = uz * vx - ux * vz;
					float nz = ux * vy - uy * vx;

					const uint32_t ids[3] = { ia, ib, ic };
					for (int k = 0; k < 3; ++k)
					{
						size_t off = static_cast<size_t>(ids[k]) * 3;
						accum[off + 0] += nx;
						accum[off + 1] += ny;
						accum[off + 2] += nz;
					}
				}

				const float fallback[3] = { 0.0f, 1.0f, 0.0f };
				for (size_t i = 0; i < vertexCount; ++i)
				{
					float n[3] = {
						accum[i * 3 + 0],
						accum[i * 3 + 1],
						accum[i * 3 + 2]
					};
					normalizeVec3(n, fallback);
					vertices[i * 8 + 5] = n[0];
					vertices[i * 8 + 6] = n[1];
					vertices[i * 8 + 7] = n[2];
				}
			}

			const cgltf_accessor *jointsAcc = cgltf_find_accessor(&prim, cgltf_attribute_type_joints, 0);
			const cgltf_accessor *weightsAcc = cgltf_find_accessor(&prim, cgltf_attribute_type_weights, 0);
			bool skinned = jointsAcc != nullptr && weightsAcc != nullptr;
			std::vector<float> joints;
			std::vector<float> weights;

			if (skinned)
			{
				joints.assign(vertexCount * 4, 0.0f);
				weights.assign(vertexCount * 4, 0.0f);

				for (size_t i = 0; i < vertexCount; ++i)
				{
					cgltf_uint j[4] = { 0, 0, 0, 0 };
					if (i < static_cast<size_t>(jointsAcc->count))
						cgltf_accessor_read_uint(jointsAcc, static_cast<cgltf_size>(i), j, 4);
					for (int k = 0; k < 4; ++k)
						joints[i * 4 + k] = static_cast<float>(j[k]);

					float w[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
					if (i < static_cast<size_t>(weightsAcc->count))
						cgltf_accessor_read_float(weightsAcc, static_cast<cgltf_size>(i), w, 4);

					float sum = w[0] + w[1] + w[2] + w[3];
					if (sum > 1e-8f)
					{
						for (int k = 0; k < 4; ++k)
							w[k] /= sum;
					}
					else
					{
						w[0] = 1.0f;
						w[1] = w[2] = w[3] = 0.0f;
					}
					for (int k = 0; k < 4; ++k)
						weights[i * 4 + k] = w[k];
				}
			}

			ParsedPrimitive out;
			out.materialIndex = materialIndex(raw, prim.material);
			out.vertices = std::move(vertices);
			out.indices = std::move(indices);
			out.skinned = skinned;
			out.joints = std::move(joints);
			out.weights = std::move(weights);
			out.bounds = bounds;
			model.bounds.merge(bounds);
			parsedMesh.primitives.push_back(std::move(out));
		}

		model.meshes.push_back(std::move(parsedMesh));
	}

	// Nodes.
	model.nodes.reserve(raw->nodes_count);
	for (cgltf_size i = 0; i < raw->nodes_count; ++i)
	{
		const cgltf_node &n = raw->nodes[i];
		ParsedNode out;
		out.name = n.name != nullptr ? n.name : "";
		out.parent = nodeIndex(raw, n.parent);
		out.children.reserve(n.children_count);
		for (cgltf_size k = 0; k < n.children_count; ++k)
		{
			int child = nodeIndex(raw, n.children[k]);
			if (child >= 0)
				out.children.push_back(child);
		}
		out.meshIndex = meshIndex(raw, n.mesh);
		out.skinIndex = skinIndex(raw, n.skin);
		for (int k = 0; k < 3; ++k)
		{
			out.translation[k] = n.translation[k];
			out.scale[k] = n.scale[k];
		}
		for (int k = 0; k < 4; ++k)
			out.rotation[k] = n.rotation[k];
		out.hasMatrix = n.has_matrix != 0;
		for (int k = 0; k < 16; ++k)
			out.matrix[k] = n.matrix[k];
		model.nodes.push_back(std::move(out));
	}

	if (raw->scene != nullptr)
	{
		model.rootNodes.reserve(raw->scene->nodes_count);
		for (cgltf_size i = 0; i < raw->scene->nodes_count; ++i)
		{
			int idx = nodeIndex(raw, raw->scene->nodes[i]);
			if (idx >= 0)
				model.rootNodes.push_back(idx);
		}
	}
	else
	{
		for (size_t i = 0; i < model.nodes.size(); ++i)
		{
			if (model.nodes[i].parent < 0)
				model.rootNodes.push_back(static_cast<int>(i));
		}
	}

	// Skins.
	model.skins.reserve(raw->skins_count);
	for (cgltf_size i = 0; i < raw->skins_count; ++i)
	{
		const cgltf_skin &skin = raw->skins[i];
		ParsedSkin out;
		out.name = skin.name != nullptr ? skin.name : "";
		out.joints.reserve(skin.joints_count);
		for (cgltf_size k = 0; k < skin.joints_count; ++k)
		{
			int idx = nodeIndex(raw, skin.joints[k]);
			if (idx >= 0)
				out.joints.push_back(idx);
		}

		size_t jointCount = static_cast<size_t>(skin.joints_count);
		out.inverseBindMatrices.resize(jointCount * 16);
		for (size_t j = 0; j < jointCount; ++j)
		{
			float *m = &out.inverseBindMatrices[j * 16];
			m[0] = 1.0f; m[4] = 0.0f; m[8] = 0.0f; m[12] = 0.0f;
			m[1] = 0.0f; m[5] = 1.0f; m[9] = 0.0f; m[13] = 0.0f;
			m[2] = 0.0f; m[6] = 0.0f; m[10] = 1.0f; m[14] = 0.0f;
			m[3] = 0.0f; m[7] = 0.0f; m[11] = 0.0f; m[15] = 1.0f;

			if (skin.inverse_bind_matrices != nullptr && j < static_cast<size_t>(skin.inverse_bind_matrices->count))
				cgltf_accessor_read_float(skin.inverse_bind_matrices, static_cast<cgltf_size>(j), m, 16);
		}
		model.skins.push_back(std::move(out));
	}

	// Animations.
	model.animations.reserve(raw->animations_count);
	for (cgltf_size i = 0; i < raw->animations_count; ++i)
	{
		const cgltf_animation &anim = raw->animations[i];
		ParsedAnimation out;
		out.name = anim.name != nullptr ? anim.name : "";

		for (cgltf_size ci = 0; ci < anim.channels_count; ++ci)
		{
			const cgltf_animation_channel &ch = anim.channels[ci];
			if (ch.sampler == nullptr || ch.sampler->input == nullptr || ch.sampler->output == nullptr)
				continue;

			std::string path;
			switch (ch.target_path)
			{
			case cgltf_animation_path_type_translation:
				path = "translation";
				break;
			case cgltf_animation_path_type_rotation:
				path = "rotation";
				break;
			case cgltf_animation_path_type_scale:
				path = "scale";
				break;
			default:
				continue; // weights / invalid
			}

			std::string interpolation = "linear";
			switch (ch.sampler->interpolation)
			{
			case cgltf_interpolation_type_step:
				interpolation = "step";
				break;
			case cgltf_interpolation_type_cubic_spline:
				interpolation = "cubicspline";
				break;
			case cgltf_interpolation_type_linear:
			default:
				interpolation = "linear";
				break;
			}

			ParsedAnimationChannel channel;
			channel.targetNode = nodeIndex(raw, ch.target_node);
			channel.path = path;
			channel.interpolation = interpolation;

			cgltf_size inputFloats = cgltf_accessor_unpack_floats(ch.sampler->input, nullptr, 0);
			if (inputFloats > 0)
			{
				channel.times.resize(static_cast<size_t>(inputFloats));
				cgltf_size got = cgltf_accessor_unpack_floats(ch.sampler->input, channel.times.data(), inputFloats);
				channel.times.resize(static_cast<size_t>(got));
			}

			cgltf_size outputFloats = cgltf_accessor_unpack_floats(ch.sampler->output, nullptr, 0);
			if (outputFloats > 0)
			{
				channel.values.resize(static_cast<size_t>(outputFloats));
				cgltf_size got = cgltf_accessor_unpack_floats(ch.sampler->output, channel.values.data(), outputFloats);
				channel.values.resize(static_cast<size_t>(got));
			}

			for (float t : channel.times)
			{
				if (t > out.duration)
					out.duration = t;
			}

			out.channels.push_back(std::move(channel));
		}

		model.animations.push_back(std::move(out));
	}

	return model;
}

// ---------------------------------------------------------------------------
// Wavefront OBJ parsing.
// ---------------------------------------------------------------------------

struct FastObjMeshGuard
{
	fastObjMesh *mesh = nullptr;

	~FastObjMeshGuard()
	{
		if (mesh != nullptr)
			fast_obj_destroy(mesh);
	}
};

struct FastObjFile
{
	const uint8_t *ptr = nullptr;
	size_t size = 0;
	size_t pos = 0;
	bool ownsData = false;
	std::vector<uint8_t> owned;
};

struct FastObjContext
{
	std::string mainPath;
	const uint8_t *mainPtr = nullptr;
	size_t mainSize = 0;
};

static void *fastObjFileOpen(const char *path, void *userData)
{
	if (path == nullptr)
		return nullptr;

	FastObjContext *ctx = static_cast<FastObjContext *>(userData);
	if (ctx != nullptr && ctx->mainPath == path)
	{
		FastObjFile *file = new FastObjFile();
		file->ptr = ctx->mainPtr;
		file->size = ctx->mainSize;
		file->pos = 0;
		file->ownsData = false;
		return file;
	}

	std::vector<uint8_t> bytes;
	if (!readBytes(path, bytes))
		return nullptr;

	FastObjFile *file = new FastObjFile();
	file->owned = std::move(bytes);
	file->size = file->owned.size();
	file->ptr = file->owned.empty() ? nullptr : file->owned.data();
	file->pos = 0;
	file->ownsData = true;
	return file;
}

static void fastObjFileClose(void *handle, void * /*userData*/)
{
	FastObjFile *file = static_cast<FastObjFile *>(handle);
	delete file;
}

static size_t fastObjFileRead(void *handle, void *dst, size_t bytes, void * /*userData*/)
{
	FastObjFile *file = static_cast<FastObjFile *>(handle);
	if (file == nullptr || dst == nullptr || file->pos >= file->size)
		return 0;
	size_t available = file->size - file->pos;
	size_t count = (std::min)(bytes, available);
	if (count > 0 && file->ptr != nullptr)
	{
		std::memcpy(dst, file->ptr + file->pos, count);
		file->pos += count;
	}
	return count;
}

static unsigned long fastObjFileSize(void *handle, void * /*userData*/)
{
	FastObjFile *file = static_cast<FastObjFile *>(handle);
	if (file == nullptr)
		return 0;
	return static_cast<unsigned long>(file->size);
}

struct ObjVertexKey
{
	uint32_t p = 0;
	uint32_t t = 0;
	uint32_t n = 0;

	bool operator==(const ObjVertexKey &other) const
	{
		return p == other.p && t == other.t && n == other.n;
	}
};

struct ObjVertexKeyHash
{
	size_t operator()(const ObjVertexKey &key) const
	{
		uint64_t h = key.p;
		h = h * 0x9E3779B185EBCA87ULL ^ key.t;
		h = h * 0xC2B2AE3D27D4EB4FULL ^ key.n;
		return static_cast<size_t>(h ^ (h >> 29));
	}
};

struct ObjPrimitiveBuilder
{
	ParsedPrimitive primitive;
	std::unordered_map<ObjVertexKey, uint32_t, ObjVertexKeyHash> vertexMap;
};

static ParsedModel parseObj(const std::vector<uint8_t> &bytes, const std::string &mainPath)
{
	ParsedModel model;

	FastObjContext ctx;
	ctx.mainPath = mainPath;
	ctx.mainPtr = bytes.empty() ? nullptr : bytes.data();
	ctx.mainSize = bytes.size();

	fastObjCallbacks callbacks = {};
	callbacks.file_open = &fastObjFileOpen;
	callbacks.file_close = &fastObjFileClose;
	callbacks.file_read = &fastObjFileRead;
	callbacks.file_size = &fastObjFileSize;

	fastObjMesh *raw = fast_obj_read_with_callbacks(mainPath.c_str(), &callbacks, &ctx);
	if (raw == nullptr)
		throw std::runtime_error("Failed to parse OBJ file");

	FastObjMeshGuard guard;
	guard.mesh = raw;

	// Materials.
	model.materials.reserve(raw->material_count);
	for (unsigned int i = 0; i < raw->material_count; ++i)
	{
		const fastObjMaterial &src = raw->materials[i];
		ParsedMaterial mat;
		mat.name = src.name != nullptr ? src.name : "";
		mat.baseColor[0] = src.Kd[0];
		mat.baseColor[1] = src.Kd[1];
		mat.baseColor[2] = src.Kd[2];
		mat.baseColor[3] = src.d;
		mat.metallic = 0.0f;
		mat.roughness = 0.6f;
		mat.emissive[0] = src.Ke[0];
		mat.emissive[1] = src.Ke[1];
		mat.emissive[2] = src.Ke[2];
		mat.alphaCutoff = 0.0f;
		mat.doubleSided = false;
		mat.unlit = false;
		mat.baseColorTextureIndex = (src.map_Kd > 0 && src.map_Kd < raw->texture_count)
			? static_cast<int>(src.map_Kd) - 1
			: -1;
		model.materials.push_back(std::move(mat));
	}

	// Textures (index 0 in fast_obj is a dummy texture).
	for (unsigned int i = 1; i < raw->texture_count; ++i)
	{
		const fastObjTexture &src = raw->textures[i];
		ParsedTexture tex;
		tex.name = src.name != nullptr ? src.name : "";
		const char *path = src.path != nullptr ? src.path : src.name;
		if (path != nullptr && path[0] != '\0')
			tex.uri = normalizeSlashes(path);
		model.textures.push_back(std::move(tex));
	}

	std::vector<ObjPrimitiveBuilder> groups;
	std::unordered_map<int, size_t> groupIndexByMaterial;
	std::vector<int> groupOrder;

	bool hasNormals = raw->normal_count > 1;
	size_t indexCursor = 0;

	for (unsigned int fi = 0; fi < raw->face_count; ++fi)
	{
		unsigned int fv = raw->face_vertices[fi];
		size_t faceStart = indexCursor;
		indexCursor += fv;
		if (fv < 3)
			continue;

		int faceMaterial = -1;
		if (raw->material_count > 0 && raw->face_materials != nullptr)
		{
			unsigned int mi = raw->face_materials[fi];
			if (mi < raw->material_count)
				faceMaterial = static_cast<int>(mi);
		}

		auto groupIt = groupIndexByMaterial.find(faceMaterial);
		size_t groupIndex = 0;
		if (groupIt == groupIndexByMaterial.end())
		{
			groupIndex = groups.size();
			groups.emplace_back();
			groups.back().primitive.materialIndex = faceMaterial;
			groupIndexByMaterial[faceMaterial] = groupIndex;
			groupOrder.push_back(faceMaterial);
		}
		else
		{
			groupIndex = groupIt->second;
		}

		ObjPrimitiveBuilder &builder = groups[groupIndex];
		ParsedPrimitive &prim = builder.primitive;

		for (unsigned int k = 1; k + 1 < fv; ++k)
		{
			const fastObjIndex cornerIdx[3] = {
				raw->indices[faceStart],
				raw->indices[faceStart + k],
				raw->indices[faceStart + k + 1]
			};

			float pos[3][3] = {};
			bool valid = true;
			for (int c = 0; c < 3; ++c)
			{
				unsigned int p = cornerIdx[c].p;
				if (p == 0 || p >= raw->position_count)
				{
					valid = false;
					break;
				}
				pos[c][0] = raw->positions[p * 3 + 0];
				pos[c][1] = raw->positions[p * 3 + 1];
				pos[c][2] = raw->positions[p * 3 + 2];
			}
			if (!valid)
				continue;

			float computedNormal[3];
			faceNormal(pos[0], pos[1], pos[2], computedNormal);

			for (int c = 0; c < 3; ++c)
			{
				const fastObjIndex &idx = cornerIdx[c];
				float normal[3] = { computedNormal[0], computedNormal[1], computedNormal[2] };
				if (hasNormals && idx.n > 0 && idx.n < raw->normal_count)
				{
					normal[0] = raw->normals[idx.n * 3 + 0];
					normal[1] = raw->normals[idx.n * 3 + 1];
					normal[2] = raw->normals[idx.n * 3 + 2];
					const float fallback[3] = { computedNormal[0], computedNormal[1], computedNormal[2] };
					normalizeVec3(normal, fallback);
				}

				float u = 0.0f;
				float v = 0.0f;
				if (idx.t > 0 && idx.t < raw->texcoord_count)
				{
					u = raw->texcoords[idx.t * 2 + 0];
					v = raw->texcoords[idx.t * 2 + 1];
				}

				uint32_t vertexIndex = 0;
				if (hasNormals && idx.n > 0)
				{
					ObjVertexKey key;
					key.p = idx.p;
					key.t = idx.t;
					key.n = idx.n;
					auto it = builder.vertexMap.find(key);
					if (it != builder.vertexMap.end())
					{
						vertexIndex = it->second;
					}
					else
					{
						vertexIndex = static_cast<uint32_t>(prim.vertices.size() / 8);
						prim.vertices.push_back(pos[c][0]);
						prim.vertices.push_back(pos[c][1]);
						prim.vertices.push_back(pos[c][2]);
						prim.vertices.push_back(u);
						prim.vertices.push_back(v);
						prim.vertices.push_back(normal[0]);
						prim.vertices.push_back(normal[1]);
						prim.vertices.push_back(normal[2]);
						prim.bounds.add(pos[c][0], pos[c][1], pos[c][2]);
						builder.vertexMap[key] = vertexIndex;
					}
				}
				else
				{
					// Flat shading: unique vertices per face corner so each facet keeps its normal.
					vertexIndex = static_cast<uint32_t>(prim.vertices.size() / 8);
					prim.vertices.push_back(pos[c][0]);
					prim.vertices.push_back(pos[c][1]);
					prim.vertices.push_back(pos[c][2]);
					prim.vertices.push_back(u);
					prim.vertices.push_back(v);
					prim.vertices.push_back(normal[0]);
					prim.vertices.push_back(normal[1]);
					prim.vertices.push_back(normal[2]);
					prim.bounds.add(pos[c][0], pos[c][1], pos[c][2]);
				}

				prim.indices.push_back(vertexIndex);
			}
		}
	}

	ParsedMesh mesh;
	mesh.name = "";
	for (int material : groupOrder)
	{
		size_t gi = groupIndexByMaterial[material];
		ObjPrimitiveBuilder &builder = groups[gi];
		if (builder.primitive.vertices.empty())
			continue;
		model.bounds.merge(builder.primitive.bounds);
		mesh.primitives.push_back(std::move(builder.primitive));
	}
	model.meshes.push_back(std::move(mesh));

	ParsedNode node;
	node.meshIndex = 0;
	model.nodes.push_back(std::move(node));
	model.rootNodes.push_back(0);

	return model;
}

// ---------------------------------------------------------------------------
// STL parsing.
// ---------------------------------------------------------------------------

static ParsedModel parseStl(const std::vector<uint8_t> &bytes)
{
	ParsedModel model;
	ParsedPrimitive prim;
	prim.materialIndex = -1;

	uint32_t triCount = 0;
	if (looksLikeBinaryStl(bytes, triCount))
	{
		prim.vertices.reserve(static_cast<size_t>(triCount) * 3 * 8);
		prim.indices.reserve(static_cast<size_t>(triCount) * 3);

		size_t offset = 84;
		for (uint32_t t = 0; t < triCount; ++t)
		{
			// Stored normal (12 bytes) is ignored in favor of computed face normals.
			offset += 12;

			float pos[3][3];
			for (int k = 0; k < 3; ++k)
			{
				pos[k][0] = readLEFloat(bytes.data() + offset + 0);
				pos[k][1] = readLEFloat(bytes.data() + offset + 4);
				pos[k][2] = readLEFloat(bytes.data() + offset + 8);
				offset += 12;
			}
			offset += 2; // attribute byte count

			float normal[3];
			faceNormal(pos[0], pos[1], pos[2], normal);

			for (int k = 0; k < 3; ++k)
			{
				uint32_t idx = static_cast<uint32_t>(prim.vertices.size() / 8);
				prim.vertices.push_back(pos[k][0]);
				prim.vertices.push_back(pos[k][1]);
				prim.vertices.push_back(pos[k][2]);
				prim.vertices.push_back(0.0f);
				prim.vertices.push_back(0.0f);
				prim.vertices.push_back(normal[0]);
				prim.vertices.push_back(normal[1]);
				prim.vertices.push_back(normal[2]);
				prim.indices.push_back(idx);
				prim.bounds.add(pos[k][0], pos[k][1], pos[k][2]);
			}
		}
	}
	else
	{
		std::string text(reinterpret_cast<const char *>(bytes.data()), bytes.size());
		std::istringstream stream(text);
		std::string token;
		std::vector<float> facetVertices;
		bool sawFacet = false;

		auto flushFacet = [&]()
		{
			size_t vertexCount = facetVertices.size() / 3;
			for (size_t k = 1; k + 1 < vertexCount; ++k)
			{
				const float *p0 = &facetVertices[0];
				const float *p1 = &facetVertices[k * 3];
				const float *p2 = &facetVertices[(k + 1) * 3];
				float pos[3][3] = {
					{ p0[0], p0[1], p0[2] },
					{ p1[0], p1[1], p1[2] },
					{ p2[0], p2[1], p2[2] }
				};
				float normal[3];
				faceNormal(pos[0], pos[1], pos[2], normal);
				for (int c = 0; c < 3; ++c)
				{
					uint32_t idx = static_cast<uint32_t>(prim.vertices.size() / 8);
					prim.vertices.push_back(pos[c][0]);
					prim.vertices.push_back(pos[c][1]);
					prim.vertices.push_back(pos[c][2]);
					prim.vertices.push_back(0.0f);
					prim.vertices.push_back(0.0f);
					prim.vertices.push_back(normal[0]);
					prim.vertices.push_back(normal[1]);
					prim.vertices.push_back(normal[2]);
					prim.indices.push_back(idx);
					prim.bounds.add(pos[c][0], pos[c][1], pos[c][2]);
				}
			}
			facetVertices.clear();
		};

		while (stream >> token)
		{
			std::string lower = toLowerAscii(token);
			if (lower == "facet")
			{
				sawFacet = true;
				facetVertices.clear();
				std::string normalWord;
				if (!(stream >> normalWord))
					break;
				float dummy = 0.0f;
				if (!(stream >> dummy >> dummy >> dummy))
					break;
			}
			else if (lower == "vertex")
			{
				float x = 0.0f, y = 0.0f, z = 0.0f;
				if (!(stream >> x >> y >> z))
					break;
				facetVertices.push_back(x);
				facetVertices.push_back(y);
				facetVertices.push_back(z);
			}
			else if (lower == "endfacet")
			{
				flushFacet();
			}
		}
		flushFacet();
		if (!sawFacet)
		{
			// Try binary check once more for malformed headers without an exact size.
		}
	}

	if (prim.vertices.empty())
		throw std::runtime_error("Failed to parse STL file: no triangles found");

	model.bounds.merge(prim.bounds);

	ParsedMesh mesh;
	mesh.name = "";
	mesh.primitives.push_back(std::move(prim));
	model.meshes.push_back(std::move(mesh));

	ParsedNode node;
	node.meshIndex = 0;
	model.nodes.push_back(std::move(node));
	model.rootNodes.push_back(0);

	return model;
}

// ---------------------------------------------------------------------------
// JS serialization.
// ---------------------------------------------------------------------------

static Napi::Object makeFloatArray(Napi::Env env, const float *values, size_t count)
{
	Napi::Array arr = Napi::Array::New(env, count);
	for (size_t i = 0; i < count; ++i)
		arr.Set(static_cast<uint32_t>(i), Napi::Number::New(env, static_cast<double>(values[i])));
	return arr;
}

static Napi::Array makeIntArray(Napi::Env env, const std::vector<int> &values)
{
	Napi::Array arr = Napi::Array::New(env, values.size());
	for (size_t i = 0; i < values.size(); ++i)
		arr.Set(static_cast<uint32_t>(i), Napi::Number::New(env, static_cast<double>(values[i])));
	return arr;
}

static Napi::Float32Array makeFloat32Array(Napi::Env env, const std::vector<float> &values)
{
	Napi::Float32Array arr = Napi::Float32Array::New(env, values.size());
	if (!values.empty())
		std::memcpy(arr.Data(), values.data(), values.size() * sizeof(float));
	return arr;
}

static Napi::Uint32Array makeUint32Array(Napi::Env env, const std::vector<uint32_t> &values)
{
	Napi::Uint32Array arr = Napi::Uint32Array::New(env, values.size());
	if (!values.empty())
		std::memcpy(arr.Data(), values.data(), values.size() * sizeof(uint32_t));
	return arr;
}

static Napi::Value makeBufferValue(Napi::Env env, const std::vector<uint8_t> &bytes)
{
	if (bytes.empty())
		return Napi::Buffer<uint8_t>::New(env, 0);
	return Napi::Buffer<uint8_t>::Copy(env, bytes.data(), bytes.size());
}

static Napi::Object serializeModel(Napi::Env env, const ParsedModel &model)
{
	Napi::Object out = Napi::Object::New(env);

	// Textures.
	Napi::Array textures = Napi::Array::New(env, model.textures.size());
	for (size_t i = 0; i < model.textures.size(); ++i)
	{
		const ParsedTexture &src = model.textures[i];
		Napi::Object tex = Napi::Object::New(env);
		tex.Set("name", Napi::String::New(env, src.name));
		tex.Set("uri", src.uri.empty() ? static_cast<Napi::Value>(env.Null()) : static_cast<Napi::Value>(Napi::String::New(env, src.uri)));
		tex.Set("mimeType", Napi::String::New(env, src.mimeType));
		tex.Set("data", src.hasBytes ? makeBufferValue(env, src.bytes) : static_cast<Napi::Value>(env.Null()));
		textures.Set(static_cast<uint32_t>(i), tex);
	}
	out.Set("textures", textures);

	// Materials.
	Napi::Array materials = Napi::Array::New(env, model.materials.size());
	for (size_t i = 0; i < model.materials.size(); ++i)
	{
		const ParsedMaterial &src = model.materials[i];
		Napi::Object mat = Napi::Object::New(env);
		mat.Set("name", Napi::String::New(env, src.name));
		mat.Set("baseColor", makeFloatArray(env, src.baseColor, 4));
		mat.Set("metallic", Napi::Number::New(env, static_cast<double>(src.metallic)));
		mat.Set("roughness", Napi::Number::New(env, static_cast<double>(src.roughness)));
		mat.Set("emissive", makeFloatArray(env, src.emissive, 3));
		mat.Set("alphaCutoff", Napi::Number::New(env, static_cast<double>(src.alphaCutoff)));
		mat.Set("doubleSided", Napi::Boolean::New(env, src.doubleSided));
		mat.Set("unlit", Napi::Boolean::New(env, src.unlit));
		mat.Set("baseColorTextureIndex", Napi::Number::New(env, static_cast<double>(src.baseColorTextureIndex)));
		mat.Set("normalTextureIndex", Napi::Number::New(env, static_cast<double>(src.normalTextureIndex)));
		mat.Set("metallicRoughnessTextureIndex", Napi::Number::New(env, static_cast<double>(src.metallicRoughnessTextureIndex)));
		mat.Set("emissiveTextureIndex", Napi::Number::New(env, static_cast<double>(src.emissiveTextureIndex)));
		mat.Set("aoTextureIndex", Napi::Number::New(env, static_cast<double>(src.aoTextureIndex)));
		materials.Set(static_cast<uint32_t>(i), mat);
	}
	out.Set("materials", materials);

	// Meshes.
	Napi::Array meshes = Napi::Array::New(env, model.meshes.size());
	for (size_t i = 0; i < model.meshes.size(); ++i)
	{
		const ParsedMesh &srcMesh = model.meshes[i];
		Napi::Object meshObj = Napi::Object::New(env);
		meshObj.Set("name", Napi::String::New(env, srcMesh.name));

		Napi::Array primitives = Napi::Array::New(env, srcMesh.primitives.size());
		for (size_t pi = 0; pi < srcMesh.primitives.size(); ++pi)
		{
			const ParsedPrimitive &src = srcMesh.primitives[pi];
			Napi::Object prim = Napi::Object::New(env);
			prim.Set("materialIndex", Napi::Number::New(env, static_cast<double>(src.materialIndex)));
			prim.Set("vertices", makeFloat32Array(env, src.vertices));
			prim.Set("indices", makeUint32Array(env, src.indices));
			prim.Set("joints", src.skinned ? static_cast<Napi::Value>(makeFloat32Array(env, src.joints)) : static_cast<Napi::Value>(env.Null()));
			prim.Set("weights", src.skinned ? static_cast<Napi::Value>(makeFloat32Array(env, src.weights)) : static_cast<Napi::Value>(env.Null()));

			const float minVals[3] = {
				src.bounds.has ? src.bounds.min[0] : 0.0f,
				src.bounds.has ? src.bounds.min[1] : 0.0f,
				src.bounds.has ? src.bounds.min[2] : 0.0f
			};
			const float maxVals[3] = {
				src.bounds.has ? src.bounds.max[0] : 0.0f,
				src.bounds.has ? src.bounds.max[1] : 0.0f,
				src.bounds.has ? src.bounds.max[2] : 0.0f
			};
			prim.Set("min", makeFloatArray(env, minVals, 3));
			prim.Set("max", makeFloatArray(env, maxVals, 3));
			primitives.Set(static_cast<uint32_t>(pi), prim);
		}
		meshObj.Set("primitives", primitives);
		meshes.Set(static_cast<uint32_t>(i), meshObj);
	}
	out.Set("meshes", meshes);

	// Nodes.
	Napi::Array nodes = Napi::Array::New(env, model.nodes.size());
	for (size_t i = 0; i < model.nodes.size(); ++i)
	{
		const ParsedNode &src = model.nodes[i];
		Napi::Object node = Napi::Object::New(env);
		node.Set("name", Napi::String::New(env, src.name));
		node.Set("parent", Napi::Number::New(env, static_cast<double>(src.parent)));
		node.Set("children", makeIntArray(env, src.children));
		node.Set("meshIndex", Napi::Number::New(env, static_cast<double>(src.meshIndex)));
		node.Set("skinIndex", Napi::Number::New(env, static_cast<double>(src.skinIndex)));
		node.Set("translation", makeFloatArray(env, src.translation, 3));
		node.Set("rotation", makeFloatArray(env, src.rotation, 4));
		node.Set("scale", makeFloatArray(env, src.scale, 3));
		if (src.hasMatrix)
		{
			Napi::Float32Array mat = Napi::Float32Array::New(env, 16);
			std::memcpy(mat.Data(), src.matrix, 16 * sizeof(float));
			node.Set("matrix", mat);
		}
		else
		{
			node.Set("matrix", env.Null());
		}
		nodes.Set(static_cast<uint32_t>(i), node);
	}
	out.Set("nodes", nodes);

	// Root nodes.
	out.Set("rootNodes", makeIntArray(env, model.rootNodes));

	// Skins.
	Napi::Array skins = Napi::Array::New(env, model.skins.size());
	for (size_t i = 0; i < model.skins.size(); ++i)
	{
		const ParsedSkin &src = model.skins[i];
		Napi::Object skin = Napi::Object::New(env);
		skin.Set("name", Napi::String::New(env, src.name));
		skin.Set("joints", makeIntArray(env, src.joints));
		skin.Set("inverseBindMatrices", makeFloat32Array(env, src.inverseBindMatrices));
		skins.Set(static_cast<uint32_t>(i), skin);
	}
	out.Set("skins", skins);

	// Animations.
	Napi::Array animations = Napi::Array::New(env, model.animations.size());
	for (size_t i = 0; i < model.animations.size(); ++i)
	{
		const ParsedAnimation &src = model.animations[i];
		Napi::Object anim = Napi::Object::New(env);
		anim.Set("name", Napi::String::New(env, src.name));
		anim.Set("duration", Napi::Number::New(env, static_cast<double>(src.duration)));

		Napi::Array channels = Napi::Array::New(env, src.channels.size());
		for (size_t ci = 0; ci < src.channels.size(); ++ci)
		{
			const ParsedAnimationChannel &srcCh = src.channels[ci];
			Napi::Object ch = Napi::Object::New(env);
			ch.Set("targetNode", Napi::Number::New(env, static_cast<double>(srcCh.targetNode)));
			ch.Set("path", Napi::String::New(env, srcCh.path));
			ch.Set("interpolation", Napi::String::New(env, srcCh.interpolation));
			ch.Set("times", makeFloat32Array(env, srcCh.times));
			ch.Set("values", makeFloat32Array(env, srcCh.values));
			channels.Set(static_cast<uint32_t>(ci), ch);
		}
		anim.Set("channels", channels);
		animations.Set(static_cast<uint32_t>(i), anim);
	}
	out.Set("animations", animations);

	// Overall bounds.
	const float minVals[3] = {
		model.bounds.has ? model.bounds.min[0] : 0.0f,
		model.bounds.has ? model.bounds.min[1] : 0.0f,
		model.bounds.has ? model.bounds.min[2] : 0.0f
	};
	const float maxVals[3] = {
		model.bounds.has ? model.bounds.max[0] : 0.0f,
		model.bounds.has ? model.bounds.max[1] : 0.0f,
		model.bounds.has ? model.bounds.max[2] : 0.0f
	};
	Napi::Object bounds = Napi::Object::New(env);
	bounds.Set("min", makeFloatArray(env, minVals, 3));
	bounds.Set("max", makeFloatArray(env, maxVals, 3));
	out.Set("bounds", bounds);

	return out;
}

// ---------------------------------------------------------------------------
// Module method.
// ---------------------------------------------------------------------------

static napi_value w_parseModel(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		if (args.length() < 1 || args.isNoneOrNil(0))
			throw Napi::TypeError::New(env, "parseModel: expected filename, Data, Buffer, or ArrayBuffer");

		bool baseDirProvided = args.length() > 1 && !args.isNoneOrNil(1);
		std::string baseDir = baseDirProvided ? args.checkString(1) : std::string();

		std::string sourcePath;
		std::string hintFilename;
		std::vector<uint8_t> bytes;

		Napi::Value source = args[0];
		if (source.IsString())
		{
			sourcePath = source.As<Napi::String>().Utf8Value();
			if (!readBytes(sourcePath, bytes))
				throw Napi::Error::New(env, "Failed to read model file: " + sourcePath);
			if (!baseDirProvided)
				baseDir = dirName(sourcePath);
		}
		else
		{
			ByteSpan span;
			if (!tryExtractBytes(env, source, span))
				throw Napi::TypeError::New(env, "parseModel: expected filename, Data, Buffer, Uint8Array, or ArrayBuffer");
			if (span.size > 0 && span.ptr != nullptr)
			{
				const uint8_t *begin = reinterpret_cast<const uint8_t *>(span.ptr);
				bytes.assign(begin, begin + span.size);
			}

			if (isObject<love::filesystem::FileData>(env, source))
			{
				love::filesystem::FileData *fd = checkObject<love::filesystem::FileData>(env, source);
				if (fd != nullptr)
					hintFilename = fd->getFilename();
			}
		}

		if (bytes.empty())
			throw Napi::Error::New(env, "Model source is empty");

		const std::string &nameHint = !sourcePath.empty() ? sourcePath : hintFilename;
		ModelFormat format = detectFormat(nameHint, bytes);

		ParsedModel model;
		switch (format)
		{
		case ModelFormat::Gltf:
		{
			std::string gltfPath;
			if (!baseDir.empty())
			{
				std::string fileName = !sourcePath.empty() ? baseName(sourcePath) : "model.gltf";
				gltfPath = joinPath(baseDir, fileName);
			}
			else if (!sourcePath.empty())
			{
				gltfPath = sourcePath;
			}
			else
			{
				gltfPath = "model.gltf";
			}
			model = parseGltf(bytes, gltfPath, baseDir);
			break;
		}
		case ModelFormat::Obj:
		{
			std::string mainPath;
			if (!baseDir.empty())
			{
				std::string fileName = !sourcePath.empty() ? baseName(sourcePath) : "model.obj";
				mainPath = joinPath(baseDir, fileName);
			}
			else if (!sourcePath.empty())
			{
				mainPath = sourcePath;
			}
			else
			{
				mainPath = "model.obj";
			}
			model = parseObj(bytes, mainPath);
			break;
		}
		case ModelFormat::Stl:
			model = parseStl(bytes);
			break;
		case ModelFormat::Unknown:
		default:
			throw Napi::Error::New(env, "Unsupported or unrecognized model format");
		}

		return serializeModel(env, model);
	});
}

} // namespace

Napi::Object openD3Model(Napi::Env env)
{
	return registerModule(env, nullptr, "_d3model", {
		{ "parseModel", w_parseModel },
	});
}

} // namespace lovejs
