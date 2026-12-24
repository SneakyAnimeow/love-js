/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "data_pack.h"
#include "js_marshal.h"
#include "modules/data/DataModule.h"

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace lovejs
{

namespace
{

constexpr int MAX_INT_SIZE = 16;

struct PackHeader
{
	bool isLittle;
	int maxAlign;
};

static bool nativeIsLittle()
{
	const uint16_t x = 1;
	return *reinterpret_cast<const uint8_t *>(&x) == 1;
}

static void initHeader(PackHeader &h)
{
	h.isLittle = nativeIsLittle();
	h.maxAlign = 1;
}

enum class KOption
{
	Kint,
	Kuint,
	Kfloat,
	Kchar,
	Kstring,
	Kzstr,
	Kpadding,
	Kpaddalign,
	Knop
};

static int getNum(const char **fmt, int def)
{
	if (!std::isdigit(static_cast<unsigned char>(**fmt)))
		return def;
	int a = 0;
	while (std::isdigit(static_cast<unsigned char>(**fmt)))
	{
		if (a > (std::numeric_limits<int>::max() - 9) / 10)
			throw love::Exception("format integer overflow");
		a = a * 10 + (**fmt - '0');
		(*fmt)++;
	}
	return a;
}

static int getNumLimit(const PackHeader &h, const char **fmt, int def)
{
	int sz = getNum(fmt, def);
	if (sz > MAX_INT_SIZE || sz <= 0)
		throw love::Exception("integral size (%d) out of limits [1,%d]", sz, MAX_INT_SIZE);
	(void) h;
	return sz;
}

static KOption getOption(PackHeader &h, const char **fmt, int &size)
{
	int opt = *((*fmt)++);
	size = 0;
	switch (opt)
	{
	case 'b': size = sizeof(char); return KOption::Kint;
	case 'B': size = sizeof(char); return KOption::Kuint;
	case 'h': size = sizeof(short); return KOption::Kint;
	case 'H': size = sizeof(short); return KOption::Kuint;
	case 'l': size = sizeof(long); return KOption::Kint;
	case 'L': size = sizeof(long); return KOption::Kuint;
	case 'j': size = sizeof(int64_t); return KOption::Kint;
	case 'J': size = sizeof(uint64_t); return KOption::Kuint;
	case 'T': size = sizeof(size_t); return KOption::Kuint;
	case 'f': size = sizeof(float); return KOption::Kfloat;
	case 'd': size = sizeof(double); return KOption::Kfloat;
	case 'n': size = sizeof(double); return KOption::Kfloat;
	case 'i': size = getNumLimit(h, fmt, sizeof(int)); return KOption::Kint;
	case 'I': size = getNumLimit(h, fmt, sizeof(int)); return KOption::Kuint;
	case 's': size = getNumLimit(h, fmt, sizeof(size_t)); return KOption::Kstring;
	case 'c':
		size = getNum(fmt, -1);
		if (size == -1)
			throw love::Exception("missing size for format option 'c'");
		return KOption::Kchar;
	case 'z': return KOption::Kzstr;
	case 'x': size = 1; return KOption::Kpadding;
	case 'X': return KOption::Kpaddalign;
	case ' ': break;
	case '<': h.isLittle = true; break;
	case '>': h.isLittle = false; break;
	case '=': h.isLittle = nativeIsLittle(); break;
	case '!': h.maxAlign = getNumLimit(h, fmt, static_cast<int>(alignof(std::max_align_t))); break;
	default:
		throw love::Exception("invalid format option '%c'", opt);
	}
	return KOption::Knop;
}

static KOption getDetails(PackHeader &h, size_t totalsize, const char **fmt, int &psize, int &ntoalign)
{
	KOption opt = getOption(h, fmt, psize);
	int align = psize;
	if (opt == KOption::Kpaddalign)
	{
		if (**fmt == '\0' || getOption(h, fmt, align) == KOption::Kchar || align == 0)
			throw love::Exception("invalid next option for option 'X'");
	}
	if (align <= 1 || opt == KOption::Kchar)
		ntoalign = 0;
	else
	{
		if (align > h.maxAlign)
			align = h.maxAlign;
		if ((align & (align - 1)) != 0)
			throw love::Exception("format asks for alignment not power of 2");
		ntoalign = (align - static_cast<int>(totalsize & (align - 1))) & (align - 1);
	}
	return opt;
}

static void packInt(std::vector<uint8_t> &buf, uint64_t n, bool isLittle, int size, bool neg)
{
	size_t base = buf.size();
	buf.resize(base + size);
	buf[base + (isLittle ? 0 : size - 1)] = static_cast<uint8_t>(n & 0xFF);
	for (int i = 1; i < size; i++)
	{
		n >>= 8;
		buf[base + (isLittle ? i : size - 1 - i)] = static_cast<uint8_t>(n & 0xFF);
	}
	if (neg && size > static_cast<int>(sizeof(uint64_t)))
	{
		for (int i = sizeof(uint64_t); i < size; i++)
			buf[base + (isLittle ? i : size - 1 - i)] = 0xFF;
	}
}

static double unpackInt(const uint8_t *str, bool isLittle, int size, bool isSigned)
{
	uint64_t res = 0;
	int limit = (size <= static_cast<int>(sizeof(uint64_t))) ? size : static_cast<int>(sizeof(uint64_t));
	for (int i = limit - 1; i >= 0; i--)
	{
		res <<= 8;
		res |= static_cast<uint64_t>(str[isLittle ? i : size - 1 - i]);
	}
	if (size < static_cast<int>(sizeof(uint64_t)))
	{
		if (isSigned)
		{
			uint64_t mask = uint64_t(1) << (size * 8 - 1);
			res = ((res ^ mask) - mask);
			return static_cast<double>(static_cast<int64_t>(res));
		}
		return static_cast<double>(res);
	}
	else if (size > static_cast<int>(sizeof(uint64_t)))
	{
		uint8_t mask = (!isSigned || static_cast<int64_t>(res) >= 0) ? 0 : 0xFF;
		for (int i = limit; i < size; i++)
		{
			if (str[isLittle ? i : size - 1 - i] != mask)
				throw love::Exception("%d-byte integer does not fit into 64-bit integer", size);
		}
	}
	return isSigned ? static_cast<double>(static_cast<int64_t>(res)) : static_cast<double>(res);
}

static void copyWithEndian(void *dst, const void *src, int size, bool isLittle)
{
	if (isLittle == nativeIsLittle())
	{
		std::memcpy(dst, src, size);
	}
	else
	{
		const auto *s = static_cast<const uint8_t *>(src);
		auto *d = static_cast<uint8_t *>(dst);
		for (int i = 0; i < size; i++)
			d[i] = s[size - 1 - i];
	}
}

} // anonymous namespace

Napi::Value dataPack(Napi::Env env, const Args &args)
{
	auto ctype = checkEnum<love::data::ContainerType>(env, args[0], love::data::getConstant, "container type");
	std::string fmtStr = args.checkString(1);
	const char *fmt = fmtStr.c_str();

	PackHeader h;
	initHeader(h);
	std::vector<uint8_t> out;
	size_t argIdx = 2;

	while (*fmt != '\0')
	{
		int size = 0;
		int ntoalign = 0;
		KOption opt = getDetails(h, out.size(), &fmt, size, ntoalign);

		while (ntoalign-- > 0)
			out.push_back(0);

		switch (opt)
		{
		case KOption::Kint:
		{
			int64_t n = args.checkInt64(argIdx++);
			if (size < static_cast<int>(sizeof(int64_t)))
			{
				int64_t lim = int64_t(1) << (size * 8 - 1);
				if (n < -lim || n >= lim)
					throw love::Exception("integer overflow");
			}
			packInt(out, static_cast<uint64_t>(n), h.isLittle, size, n < 0);
			break;
		}
		case KOption::Kuint:
		{
			double d = args.checkNumber(argIdx++);
			uint64_t n = static_cast<uint64_t>(d);
			if (size < static_cast<int>(sizeof(uint64_t)))
			{
				uint64_t lim = uint64_t(1) << (size * 8);
				if (d < 0 || n >= lim)
					throw love::Exception("unsigned overflow");
			}
			packInt(out, n, h.isLittle, size, false);
			break;
		}
		case KOption::Kfloat:
		{
			double d = args.checkNumber(argIdx++);
			size_t base = out.size();
			out.resize(base + size);
			if (size == sizeof(float))
			{
				float f = static_cast<float>(d);
				copyWithEndian(out.data() + base, &f, sizeof(float), h.isLittle);
			}
			else
			{
				copyWithEndian(out.data() + base, &d, sizeof(double), h.isLittle);
			}
			break;
		}
		case KOption::Kchar:
		{
			std::string s = args.checkString(argIdx++);
			if (static_cast<int>(s.size()) > size)
				throw love::Exception("string longer than given size");
			out.insert(out.end(), s.begin(), s.end());
			for (int pad = size - static_cast<int>(s.size()); pad > 0; pad--)
				out.push_back(0);
			break;
		}
		case KOption::Kstring:
		{
			std::string s = args.checkString(argIdx++);
			if (size < static_cast<int>(sizeof(size_t)) && s.size() >= (size_t(1) << (size * 8)))
				throw love::Exception("string length does not fit in given size");
			packInt(out, static_cast<uint64_t>(s.size()), h.isLittle, size, false);
			out.insert(out.end(), s.begin(), s.end());
			break;
		}
		case KOption::Kzstr:
		{
			std::string s = args.checkString(argIdx++);
			if (s.find('\0') != std::string::npos)
				throw love::Exception("string contains zeros");
			out.insert(out.end(), s.begin(), s.end());
			out.push_back(0);
			break;
		}
		case KOption::Kpadding:
			out.push_back(0);
			break;
		case KOption::Kpaddalign:
		case KOption::Knop:
			break;
		}
	}

	if (ctype == love::data::CONTAINER_DATA)
	{
		auto *mod = love::Module::getInstance<love::data::DataModule>(love::Module::M_DATA);
		if (!mod)
			throw love::Exception("love.data module is not initialized.");
		love::data::ByteData *bd = mod->newByteData(out.size());
		if (!out.empty())
			std::memcpy(bd->getData(), out.data(), out.size());
		return pushNewObject(env, bd, static_cast<int64_t>(bd->getSize()));
	}

	return Napi::String::New(env, reinterpret_cast<const char *>(out.data()), out.size());
}

Napi::Value dataUnpack(Napi::Env env, const Args &args)
{
	std::string fmtStr = args.checkString(0);
	ByteSpan bytes;
	if (!tryExtractBytes(env, args[1], bytes))
		throw Napi::TypeError::New(env, "Bad argument #2 to unpack: Data, Buffer, ArrayBuffer, or string expected");

	// Lua 5.3 / LÖVE pos is 1-based (defaults to 1; negative counts from end).
	int64_t posArg = args.optInt64(2, 1);
	if (posArg < 0)
		posArg = static_cast<int64_t>(bytes.size) + posArg + 1;
	if (posArg < 1 || static_cast<size_t>(posArg - 1) > bytes.size)
		throw love::Exception("initial position out of string");

	size_t pos = static_cast<size_t>(posArg - 1);
	const auto *data = reinterpret_cast<const uint8_t *>(bytes.ptr);
	const char *fmt = fmtStr.c_str();

	PackHeader h;
	initHeader(h);

	std::vector<Napi::Value> results;

	while (*fmt != '\0')
	{
		int size = 0;
		int ntoalign = 0;
		KOption opt = getDetails(h, pos, &fmt, size, ntoalign);

		if (static_cast<size_t>(ntoalign) + static_cast<size_t>(size) > bytes.size - pos)
			throw love::Exception("data string too short");
		pos += static_cast<size_t>(ntoalign);

		switch (opt)
		{
		case KOption::Kint:
		case KOption::Kuint:
		{
			double v = unpackInt(data + pos, h.isLittle, size, opt == KOption::Kint);
			results.push_back(Napi::Number::New(env, v));
			break;
		}
		case KOption::Kfloat:
		{
			if (size == sizeof(float))
			{
				float f = 0.0f;
				copyWithEndian(&f, data + pos, sizeof(float), h.isLittle);
				results.push_back(Napi::Number::New(env, static_cast<double>(f)));
			}
			else
			{
				double d = 0.0;
				copyWithEndian(&d, data + pos, sizeof(double), h.isLittle);
				results.push_back(Napi::Number::New(env, d));
			}
			break;
		}
		case KOption::Kchar:
		{
			results.push_back(Napi::String::New(env, reinterpret_cast<const char *>(data + pos), size));
			break;
		}
		case KOption::Kstring:
		{
			size_t len = static_cast<size_t>(unpackInt(data + pos, h.isLittle, size, false));
			if (len > bytes.size - pos - size)
				throw love::Exception("data string too short");
			results.push_back(Napi::String::New(env, reinterpret_cast<const char *>(data + pos + size), len));
			pos += len;
			break;
		}
		case KOption::Kzstr:
		{
			const void *nul = std::memchr(data + pos, '\0', bytes.size - pos);
			if (nul == nullptr)
				throw love::Exception("unfinished string for format 'z'");
			size_t len = static_cast<const uint8_t *>(nul) - (data + pos);
			results.push_back(Napi::String::New(env, reinterpret_cast<const char *>(data + pos), len));
			pos += len + 1;
			break;
		}
		case KOption::Kpaddalign:
		case KOption::Kpadding:
		case KOption::Knop:
			break;
		}
		pos += static_cast<size_t>(size);
	}

	// Trailing next-position (1-based, matching LÖVE / Lua 5.3).
	results.push_back(Napi::Number::New(env, static_cast<double>(pos + 1)));

	Napi::Array out = Napi::Array::New(env, results.size());
	for (uint32_t i = 0; i < results.size(); i++)
		out.Set(i, results[i]);
	return out;
}

Napi::Value dataGetPackedSize(Napi::Env env, const Args &args)
{
	std::string fmtStr = args.checkString(0);
	const char *fmt = fmtStr.c_str();
	PackHeader h;
	initHeader(h);
	size_t totalsize = 0;

	while (*fmt != '\0')
	{
		int size = 0;
		int ntoalign = 0;
		KOption opt = getDetails(h, totalsize, &fmt, size, ntoalign);
		if (opt == KOption::Kstring || opt == KOption::Kzstr)
			throw love::Exception("variable-length format");
		totalsize += static_cast<size_t>(ntoalign) + static_cast<size_t>(size);
	}

	return Napi::Number::New(env, static_cast<double>(totalsize));
}

} // namespace lovejs
