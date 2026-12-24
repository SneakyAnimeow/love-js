/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "graphics_internal.h"

#include "modules/graphics/Text.h"
#include "modules/graphics/Texture.h"

#include <algorithm>
#include <string>
#include <vector>

namespace lovejs
{

using namespace love::graphics;
using love::uint32;

// --- Font methods ---

static napi_value w_Font_getHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Font>()->getHeight());
	});
}

static napi_value w_Font_getWidth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Font>()->getWidth(args.checkString(0)));
	});
}

static napi_value w_Font_getWrap(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Font *font = args.checkSelf<Font>();

		std::vector<Font::ColoredString> text;
		readColoredStringsArg(env, args[0], text);

		float wrap = static_cast<float>(args.checkNumber(1));
		std::vector<std::string> lines;
		std::vector<int> widths;
		font->getWrap(text, wrap, lines, &widths);

		int maxWidth = 0;
		for (int w : widths)
			maxWidth = std::max(maxWidth, w);

		Napi::Array linesArr = Napi::Array::New(env, lines.size());
		for (size_t i = 0; i < lines.size(); i++)
			linesArr.Set(static_cast<uint32_t>(i), Napi::String::New(env, lines[i]));

		return makeTuple(env, {
			Napi::Number::New(env, maxWidth),
			linesArr,
		});
	});
}

static napi_value w_Font_setLineHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<Font>()->setLineHeight(static_cast<float>(args.checkNumber(0)));
		return env.Undefined();
	});
}

static napi_value w_Font_getLineHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Font>()->getLineHeight());
	});
}

static napi_value w_Font_setFilter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Font *font = args.checkSelf<Font>();
		Texture::Filter f = font->getFilter();
		f.min = checkEnum<Texture::FilterMode>(env, args[0], Texture::getConstant, "filter mode");
		f.mag = args.isNoneOrNil(1)
			? f.min
			: checkEnum<Texture::FilterMode>(env, args[1], Texture::getConstant, "filter mode");
		f.anisotropy = static_cast<float>(args.optNumber(2, 1.0));
		font->setFilter(f);
		return env.Undefined();
	});
}

static napi_value w_Font_getFilter(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const Texture::Filter &f = args.checkSelf<Font>()->getFilter();
		const char *minStr = nullptr;
		const char *magStr = nullptr;
		if (!Texture::getConstant(f.min, minStr) || !Texture::getConstant(f.mag, magStr))
			throw love::Exception("Unknown filter mode.");

		return makeTuple(env, {
			Napi::String::New(env, minStr),
			Napi::String::New(env, magStr),
			Napi::Number::New(env, f.anisotropy),
		});
	});
}

static napi_value w_Font_getAscent(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Font>()->getAscent());
	});
}

static napi_value w_Font_getDescent(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Font>()->getDescent());
	});
}

static napi_value w_Font_getBaseline(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Font>()->getBaseline());
	});
}

static napi_value w_Font_hasGlyphs(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Font *font = args.checkSelf<Font>();
		if (args.length() == 0)
			throw Napi::TypeError::New(env, "Expected at least one glyph");

		bool has = true;
		for (size_t i = 0; i < args.length(); i++)
		{
			if (args[i].IsString())
				has = font->hasGlyphs(args[i].As<Napi::String>().Utf8Value());
			else if (args[i].IsNumber())
				has = font->hasGlyph(static_cast<uint32>(args[i].As<Napi::Number>().DoubleValue()));
			else
				throw Napi::TypeError::New(env, "Expected a string or glyph codepoint");

			if (!has)
				break;
		}
		return Napi::Boolean::New(env, has);
	});
}

static napi_value w_Font_getKerning(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Font *font = args.checkSelf<Font>();
		float kerning = 0.0f;
		if (args[0].IsString())
			kerning = font->getKerning(args.checkString(0), args.checkString(1));
		else
			kerning = font->getKerning(
				static_cast<uint32>(args.checkNumber(0)),
				static_cast<uint32>(args.checkNumber(1)));
		return Napi::Number::New(env, kerning);
	});
}

static napi_value w_Font_setFallbacks(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Font *font = args.checkSelf<Font>();
		std::vector<Font *> fallbacks;
		fallbacks.reserve(args.length());
		for (size_t i = 0; i < args.length(); i++)
			fallbacks.push_back(args.checkObj<Font>(i));
		font->setFallbacks(fallbacks);
		return env.Undefined();
	});
}

static napi_value w_Font_getDPIScale(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, args.checkSelf<Font>()->getDPIScale());
	});
}

// --- Text methods ---

static napi_value w_Text_set(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Text *text = args.checkSelf<Text>();
		std::vector<Font::ColoredString> str;
		readColoredStringsArg(env, args[0], str);
		text->set(str);
		return env.Undefined();
	});
}

static napi_value w_Text_setf(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Text *text = args.checkSelf<Text>();
		std::vector<Font::ColoredString> str;
		readColoredStringsArg(env, args[0], str);
		float wrap = static_cast<float>(args.checkNumber(1));
		Font::AlignMode align = checkEnum<Font::AlignMode>(env, args[2], Font::getConstant, "align mode");
		text->set(str, wrap, align);
		return env.Undefined();
	});
}

static napi_value w_Text_add(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Text *text = args.checkSelf<Text>();
		std::vector<Font::ColoredString> str;
		readColoredStringsArg(env, args[0], str);
		love::Matrix4 m = readTransformMatrixArg(env, args, 1);
		return Napi::Number::New(env, text->add(str, m) + 1);
	});
}

static napi_value w_Text_addf(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Text *text = args.checkSelf<Text>();
		std::vector<Font::ColoredString> str;
		readColoredStringsArg(env, args[0], str);
		float wrap = static_cast<float>(args.checkNumber(1));
		Font::AlignMode align = checkEnum<Font::AlignMode>(env, args[2], Font::getConstant, "align mode");
		love::Matrix4 m = readTransformMatrixArg(env, args, 3);
		return Napi::Number::New(env, text->addf(str, wrap, align, m) + 1);
	});
}

static napi_value w_Text_clear(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<Text>()->clear();
		return env.Undefined();
	});
}

static napi_value w_Text_setFont(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		args.checkSelf<Text>()->setFont(args.checkObj<Font>(0));
		return env.Undefined();
	});
}

static napi_value w_Text_getFont(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return pushObject(env, args.checkSelf<Text>()->getFont());
	});
}

static int readTextIndex(const Args &args)
{
	return args.isNoneOrNil(0) ? -1 : args.checkInt(0) - 1;
}

static napi_value w_Text_getWidth(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Text *text = args.checkSelf<Text>();
		return Napi::Number::New(env, text->getWidth(readTextIndex(args)));
	});
}

static napi_value w_Text_getHeight(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Text *text = args.checkSelf<Text>();
		return Napi::Number::New(env, text->getHeight(readTextIndex(args)));
	});
}

static napi_value w_Text_getDimensions(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		Text *text = args.checkSelf<Text>();
		int index = readTextIndex(args);
		return makeTuple(env, {
			Napi::Number::New(env, text->getWidth(index)),
			Napi::Number::New(env, text->getHeight(index)),
		});
	});
}

void registerGraphicsFontTextTypes(Napi::Env env)
{
	registerType(env, &Font::type, &love::Object::type, {
		{ "getHeight", w_Font_getHeight },
		{ "getWidth", w_Font_getWidth },
		{ "getWrap", w_Font_getWrap },
		{ "setLineHeight", w_Font_setLineHeight },
		{ "getLineHeight", w_Font_getLineHeight },
		{ "setFilter", w_Font_setFilter },
		{ "getFilter", w_Font_getFilter },
		{ "getAscent", w_Font_getAscent },
		{ "getDescent", w_Font_getDescent },
		{ "getBaseline", w_Font_getBaseline },
		{ "hasGlyphs", w_Font_hasGlyphs },
		{ "getKerning", w_Font_getKerning },
		{ "setFallbacks", w_Font_setFallbacks },
		{ "getDPIScale", w_Font_getDPIScale },
	});

	registerType(env, &Text::type, &Drawable::type, {
		{ "set", w_Text_set },
		{ "setf", w_Text_setf },
		{ "add", w_Text_add },
		{ "addf", w_Text_addf },
		{ "clear", w_Text_clear },
		{ "setFont", w_Text_setFont },
		{ "getFont", w_Text_getFont },
		{ "getWidth", w_Text_getWidth },
		{ "getHeight", w_Text_getHeight },
		{ "getDimensions", w_Text_getDimensions },
	});
}

} // namespace lovejs
