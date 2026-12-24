/**
 * Copyright (c) 2026 SneakyAnimeow
 *
 * This file is part of love-js and is licensed under the MIT License.
 * See LICENSE-MIT for details.
 */

#include "modules.h"
#include "js_runtime.h"
#include "js_marshal.h"

#include "modules/filesystem/Filesystem.h"
#include "modules/filesystem/physfs/Filesystem.h"
#include "modules/filesystem/File.h"
#include "modules/filesystem/FileData.h"
#include "modules/filesystem/DroppedFile.h"
#include "modules/data/DataModule.h"

#include <sstream>

namespace love
{
namespace filesystem
{

// Required by src/modules/filesystem/physfs/File.cpp (previously defined in wrap_Filesystem.cpp).
bool hack_setupWriteDirectory()
{
	auto *fs = love::Module::getInstance<Filesystem>(love::Module::M_FILESYSTEM);
	if (fs != nullptr)
		return fs->setupWriteDirectory();
	return false;
}

} // namespace filesystem
} // namespace love

namespace lovejs
{

using namespace love::filesystem;

static Filesystem *fsInstance()
{
	return love::Module::getInstance<Filesystem>(love::Module::M_FILESYSTEM);
}

// --- FileData methods ---

static napi_value w_FileData_getFilename(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		FileData *fd = args.checkSelf<FileData>();
		return Napi::String::New(env, fd->getFilename());
	});
}

static napi_value w_FileData_getExtension(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		FileData *fd = args.checkSelf<FileData>();
		return Napi::String::New(env, fd->getExtension());
	});
}

// --- File methods ---

static napi_value w_File_open(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		File *f = args.checkSelf<File>();
		auto mode = checkEnum<File::Mode>(env, args[0], File::getConstant, "file open mode");
		try
		{
			bool ok = f->open(mode);
			return makeTuple(env, { Napi::Boolean::New(env, ok), env.Null() });
		}
		catch (const std::exception &e)
		{
			return makeTuple(env, { Napi::Boolean::New(env, false), Napi::String::New(env, e.what()) });
		}
	});
}

static napi_value w_File_close(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<File>()->close());
	});
}

static napi_value w_File_isOpen(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<File>()->isOpen());
	});
}

static napi_value w_File_getSize(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int64_t sz = args.checkSelf<File>()->getSize();
		if (sz < 0)
			return env.Null();
		return Napi::Number::New(env, static_cast<double>(sz));
	});
}

static napi_value w_File_read(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		File *f = args.checkSelf<File>();
		love::data::ContainerType ctype = love::data::CONTAINER_STRING;
		size_t sizeIdx = 0;

		if (args[0].IsString())
		{
			ctype = checkEnum<love::data::ContainerType>(env, args[0], love::data::getConstant, "container type");
			sizeIdx = 1;
		}
		int64_t size = args.optInt64(sizeIdx, File::ALL);

		try
		{
			FileData *fd = f->read(size);
			size_t actual = fd->getSize();
			if (ctype == love::data::CONTAINER_DATA)
			{
				Napi::Value v = pushNewObject(env, fd, static_cast<int64_t>(actual));
				return makeTuple(env, { v, Napi::Number::New(env, static_cast<double>(actual)) });
			}
			Napi::String str = Napi::String::New(env, static_cast<const char *>(fd->getData()), actual);
			fd->release();
			return makeTuple(env, { str, Napi::Number::New(env, static_cast<double>(actual)) });
		}
		catch (const std::exception &e)
		{
			return makeTuple(env, { env.Null(), Napi::String::New(env, e.what()) });
		}
	});
}

static napi_value w_File_write(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		File *f = args.checkSelf<File>();
		ByteSpan bytes;
		if (!tryExtractBytes(env, args[0], bytes))
			throw Napi::TypeError::New(env, "Expected string, Buffer, ArrayBuffer, or Data");
		int64_t len = args.optInt64(1, static_cast<int64_t>(bytes.size));
		if (len < 0 || static_cast<size_t>(len) > bytes.size)
			len = static_cast<int64_t>(bytes.size);
		try
		{
			bool ok = f->write(bytes.ptr, len);
			return makeTuple(env, { Napi::Boolean::New(env, ok), env.Null() });
		}
		catch (const std::exception &e)
		{
			return makeTuple(env, { Napi::Boolean::New(env, false), Napi::String::New(env, e.what()) });
		}
	});
}

static napi_value w_File_flush(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		try
		{
			bool ok = args.checkSelf<File>()->flush();
			return makeTuple(env, { Napi::Boolean::New(env, ok), env.Null() });
		}
		catch (const std::exception &e)
		{
			return makeTuple(env, { Napi::Boolean::New(env, false), Napi::String::New(env, e.what()) });
		}
	});
}

static napi_value w_File_isEOF(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Boolean::New(env, args.checkSelf<File>()->isEOF());
	});
}

static napi_value w_File_tell(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::Number::New(env, static_cast<double>(args.checkSelf<File>()->tell()));
	});
}

static napi_value w_File_seek(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		int64_t pos = args.checkInt64(0);
		if (pos < 0)
			return Napi::Boolean::New(env, false);
		return Napi::Boolean::New(env, args.checkSelf<File>()->seek(static_cast<uint64_t>(pos)));
	});
}

static napi_value w_File_getMode(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		const char *s = nullptr;
		File::getConstant(args.checkSelf<File>()->getMode(), s);
		return Napi::String::New(env, s ? s : "c");
	});
}

static napi_value w_File_getFilename(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		return Napi::String::New(env, args.checkSelf<File>()->getFilename());
	});
}

static napi_value w_File_setBuffer(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		File *f = args.checkSelf<File>();
		auto mode = checkEnum<File::BufferMode>(env, args[0], File::getConstant, "buffer mode");
		int64_t size = args.optInt64(1, 0);
		try
		{
			bool ok = f->setBuffer(mode, size);
			return makeTuple(env, { Napi::Boolean::New(env, ok), env.Null() });
		}
		catch (const std::exception &e)
		{
			return makeTuple(env, { Napi::Boolean::New(env, false), Napi::String::New(env, e.what()) });
		}
	});
}

static napi_value w_File_getBuffer(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::int64 size = 0;
		File::BufferMode mode = args.checkSelf<File>()->getBuffer(size);
		const char *s = nullptr;
		File::getConstant(mode, s);
		return makeTuple(env, { Napi::String::New(env, s ? s : "none"), Napi::Number::New(env, static_cast<double>(size)) });
	});
}

// --- Filesystem module functions ---

static napi_value w_init(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string arg0 = args.checkString(0);
		fsInstance()->init(arg0.c_str());
		return env.Undefined();
	});
}

static napi_value w_setFused(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		fsInstance()->setFused(args.toBool(0));
		return env.Undefined();
	});
}

static napi_value w_isFused(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, fsInstance()->isFused());
	});
}

static napi_value w_setAndroidSaveExternal(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		fsInstance()->setAndroidSaveExternal(args.optBool(0, false));
		return env.Undefined();
	});
}

static napi_value w_setIdentity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string id = args.checkString(0);
		bool append = args.optBool(1, false);
		if (!fsInstance()->setIdentity(id.c_str(), append))
			throw love::Exception("Could not set write directory.");
		return env.Undefined();
	});
}

static napi_value w_getIdentity(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::String::New(env, fsInstance()->getIdentity());
	});
}

static napi_value w_setSource(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string src = args.checkString(0);
		if (!fsInstance()->setSource(src.c_str()))
			throw love::Exception("Could not set source.");
		return env.Undefined();
	});
}

static napi_value w_getSource(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::String::New(env, fsInstance()->getSource());
	});
}

static napi_value w_mount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		if (isObject<love::Data>(env, args[0]))
		{
			love::Data *d = args.checkObj<love::Data>(0);
			std::string archivename;
			size_t idx = 1;
			if (isObject<FileData>(env, args[0]) && args.length() < 3)
			{
				archivename = static_cast<FileData *>(d)->getFilename();
			}
			else
			{
				archivename = args.checkString(1);
				idx = 2;
			}
			std::string mountpoint = args.checkString(idx);
			bool append = args.optBool(idx + 1, false);
			return Napi::Boolean::New(env, fsInstance()->mount(d, archivename.c_str(), mountpoint.c_str(), append));
		}

		std::string archive = args.checkString(0);
		std::string mountpoint = args.checkString(1);
		bool append = args.optBool(2, false);
		return Napi::Boolean::New(env, fsInstance()->mount(archive.c_str(), mountpoint.c_str(), append));
	});
}

static napi_value w_unmount(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		if (isObject<love::Data>(env, args[0]))
			return Napi::Boolean::New(env, fsInstance()->unmount(args.checkObj<love::Data>(0)));
		std::string archive = args.checkString(0);
		return Napi::Boolean::New(env, fsInstance()->unmount(archive.c_str()));
	});
}

static napi_value w_newFile(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string filename = args.checkString(0);
		File *f = fsInstance()->newFile(filename.c_str());

		if (!args.isNoneOrNil(1))
		{
			auto mode = checkEnum<File::Mode>(env, args[1], File::getConstant, "file open mode");
			try
			{
				if (!f->open(mode))
				{
					f->release();
					return makeTuple(env, { env.Null(), Napi::String::New(env, "Could not open file.") });
				}
			}
			catch (const std::exception &e)
			{
				f->release();
				return makeTuple(env, { env.Null(), Napi::String::New(env, e.what()) });
			}
		}

		return pushNewObject(env, f);
	});
}

static napi_value w_newFileData(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		if (args.length() == 1)
		{
			if (isObject<File>(env, args[0]))
			{
				File *f = args.checkObj<File>(0);
				FileData *fd = f->read();
				return pushNewObject(env, fd, static_cast<int64_t>(fd->getSize()));
			}
			std::string filepath = args.checkString(0);
			try
			{
				FileData *fd = fsInstance()->read(filepath.c_str());
				return makeTuple(env, { pushNewObject(env, fd, static_cast<int64_t>(fd->getSize())), env.Null() });
			}
			catch (const std::exception &e)
			{
				return makeTuple(env, { env.Null(), Napi::String::New(env, e.what()) });
			}
		}

		ByteSpan bytes;
		if (!tryExtractBytes(env, args[0], bytes))
			throw Napi::TypeError::New(env, "Expected string, Buffer, ArrayBuffer, or Data");
		std::string name = args.checkString(1);
		FileData *fd = fsInstance()->newFileData(bytes.ptr, bytes.size, name.c_str());
		return pushNewObject(env, fd, static_cast<int64_t>(fd->getSize()));
	});
}

static napi_value w_getWorkingDirectory(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::String::New(env, fsInstance()->getWorkingDirectory());
	});
}

static napi_value w_getUserDirectory(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::String::New(env, fsInstance()->getUserDirectory());
	});
}

static napi_value w_getAppdataDirectory(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::String::New(env, fsInstance()->getAppdataDirectory());
	});
}

static napi_value w_getSaveDirectory(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::String::New(env, fsInstance()->getSaveDirectory());
	});
}

static napi_value w_getSourceBaseDirectory(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::String::New(env, fsInstance()->getSourceBaseDirectory());
	});
}

static napi_value w_getRealDirectory(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string filename = args.checkString(0);
		try
		{
			return Napi::String::New(env, fsInstance()->getRealDirectory(filename.c_str()));
		}
		catch (const std::exception &)
		{
			return env.Null();
		}
	});
}

static napi_value w_getExecutablePath(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::String::New(env, fsInstance()->getExecutablePath());
	});
}

static napi_value w_createDirectory(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string dir = args.checkString(0);
		return Napi::Boolean::New(env, fsInstance()->createDirectory(dir.c_str()));
	});
}

static napi_value w_remove(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string path = args.checkString(0);
		return Napi::Boolean::New(env, fsInstance()->remove(path.c_str()));
	});
}

static napi_value w_read(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		love::data::ContainerType ctype = love::data::CONTAINER_STRING;
		size_t idx = 0;

		if (args.length() >= 2 && args[0].IsString() && args[1].IsString())
		{
			ctype = checkEnum<love::data::ContainerType>(env, args[0], love::data::getConstant, "container type");
			idx = 1;
		}

		std::string filename = args.checkString(idx);
		int64_t size = args.optInt64(idx + 1, File::ALL);

		try
		{
			FileData *fd = fsInstance()->read(filename.c_str(), size);
			size_t actual = fd->getSize();
			if (ctype == love::data::CONTAINER_DATA)
			{
				Napi::Value v = pushNewObject(env, fd, static_cast<int64_t>(actual));
				return makeTuple(env, { v, Napi::Number::New(env, static_cast<double>(actual)) });
			}
			Napi::String str = Napi::String::New(env, static_cast<const char *>(fd->getData()), actual);
			fd->release();
			return makeTuple(env, { str, Napi::Number::New(env, static_cast<double>(actual)) });
		}
		catch (const std::exception &e)
		{
			return makeTuple(env, { env.Null(), Napi::String::New(env, e.what()) });
		}
	});
}

static napi_value w_write(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string filename = args.checkString(0);
		ByteSpan bytes;
		if (!tryExtractBytes(env, args[1], bytes))
			throw Napi::TypeError::New(env, "Expected string, Buffer, ArrayBuffer, or Data");
		int64_t size = args.optInt64(2, static_cast<int64_t>(bytes.size));
		if (size < 0 || static_cast<size_t>(size) > bytes.size)
			size = static_cast<int64_t>(bytes.size);

		try
		{
			fsInstance()->write(filename.c_str(), bytes.ptr, size);
			return makeTuple(env, { Napi::Boolean::New(env, true), env.Null() });
		}
		catch (const std::exception &e)
		{
			return makeTuple(env, { Napi::Boolean::New(env, false), Napi::String::New(env, e.what()) });
		}
	});
}

static napi_value w_append(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string filename = args.checkString(0);
		ByteSpan bytes;
		if (!tryExtractBytes(env, args[1], bytes))
			throw Napi::TypeError::New(env, "Expected string, Buffer, ArrayBuffer, or Data");
		int64_t size = args.optInt64(2, static_cast<int64_t>(bytes.size));
		if (size < 0 || static_cast<size_t>(size) > bytes.size)
			size = static_cast<int64_t>(bytes.size);

		try
		{
			fsInstance()->append(filename.c_str(), bytes.ptr, size);
			return makeTuple(env, { Napi::Boolean::New(env, true), env.Null() });
		}
		catch (const std::exception &e)
		{
			return makeTuple(env, { Napi::Boolean::New(env, false), Napi::String::New(env, e.what()) });
		}
	});
}

static napi_value w_getDirectoryItems(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string dir = args.checkString(0);
		std::vector<std::string> items;
		fsInstance()->getDirectoryItems(dir.c_str(), items);
		Napi::Array arr = Napi::Array::New(env, items.size());
		for (uint32_t i = 0; i < items.size(); i++)
			arr.Set(i, Napi::String::New(env, items[i]));
		return arr;
	});
}

static napi_value w_getInfo(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string filepath = args.checkString(0);
		Filesystem::Info finfo = {};
		Filesystem::FileType filterType = Filesystem::FILETYPE_MAX_ENUM;
		Napi::Object outObj;
		bool hasOutObj = false;

		if (args[1].IsString())
		{
			filterType = checkEnum<Filesystem::FileType>(env, args[1], Filesystem::getConstant, "file type");
			if (args[2].IsObject())
			{
				outObj = args[2].As<Napi::Object>();
				hasOutObj = true;
			}
		}
		else if (args[1].IsObject())
		{
			outObj = args[1].As<Napi::Object>();
			hasOutObj = true;
		}

		if (!fsInstance()->getInfo(filepath.c_str(), finfo))
			return env.Null();

		if (filterType != Filesystem::FILETYPE_MAX_ENUM && finfo.type != filterType)
			return env.Null();

		const char *typeStr = nullptr;
		if (!Filesystem::getConstant(finfo.type, typeStr))
			return env.Null();

		if (!hasOutObj)
			outObj = Napi::Object::New(env);

		outObj.Set("type", Napi::String::New(env, typeStr));
		outObj.Set("size", finfo.size >= 0 ? Napi::Value(Napi::Number::New(env, static_cast<double>(finfo.size))) : env.Null());
		outObj.Set("modtime", finfo.modtime >= 0 ? Napi::Value(Napi::Number::New(env, static_cast<double>(finfo.modtime))) : env.Null());
		return outObj;
	});
}

static napi_value w_setSymlinksEnabled(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		fsInstance()->setSymlinksEnabled(args.toBool(0));
		return env.Undefined();
	});
}

static napi_value w_areSymlinksEnabled(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		return Napi::Boolean::New(env, fsInstance()->areSymlinksEnabled());
	});
}

static napi_value w_getRequirePath(napi_env rawEnv, napi_callback_info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		std::stringstream ss;
		bool first = true;
		for (const auto &el : fsInstance()->getRequirePath())
		{
			if (!first) ss << ";";
			first = false;
			ss << el;
		}
		return Napi::String::New(env, ss.str());
	});
}

static napi_value w_setRequirePath(napi_env rawEnv, napi_callback_info info)
{
	return wrapNative(rawEnv, [&](Napi::Env env) -> napi_value {
		Args args(rawEnv, info);
		std::string str = args.checkString(0);
		auto &paths = fsInstance()->getRequirePath();
		paths.clear();
		std::stringstream ss(str);
		std::string item;
		while (std::getline(ss, item, ';'))
			paths.push_back(item);
		return env.Undefined();
	});
}

Napi::Object openFilesystem(Napi::Env env)
{
	Filesystem *inst = fsInstance();
	if (inst == nullptr)
		inst = new physfs::Filesystem();

	registerType(env, &File::type, &love::Object::type, {
		{ "open", w_File_open },
		{ "close", w_File_close },
		{ "isOpen", w_File_isOpen },
		{ "getSize", w_File_getSize },
		{ "read", w_File_read },
		{ "write", w_File_write },
		{ "flush", w_File_flush },
		{ "isEOF", w_File_isEOF },
		{ "tell", w_File_tell },
		{ "seek", w_File_seek },
		{ "getMode", w_File_getMode },
		{ "getFilename", w_File_getFilename },
		{ "setBuffer", w_File_setBuffer },
		{ "getBuffer", w_File_getBuffer },
	});
	registerType(env, &DroppedFile::type, &File::type, {});
	registerType(env, &FileData::type, &love::Data::type, {
		{ "getFilename", w_FileData_getFilename },
		{ "getExtension", w_FileData_getExtension },
	});

	return registerModule(env, inst, "filesystem", {
		{ "init", w_init },
		{ "setFused", w_setFused },
		{ "isFused", w_isFused },
		{ "_setAndroidSaveExternal", w_setAndroidSaveExternal },
		{ "setIdentity", w_setIdentity },
		{ "getIdentity", w_getIdentity },
		{ "setSource", w_setSource },
		{ "getSource", w_getSource },
		{ "mount", w_mount },
		{ "unmount", w_unmount },
		{ "newFile", w_newFile },
		{ "newFileData", w_newFileData },
		{ "getWorkingDirectory", w_getWorkingDirectory },
		{ "getUserDirectory", w_getUserDirectory },
		{ "getAppdataDirectory", w_getAppdataDirectory },
		{ "getSaveDirectory", w_getSaveDirectory },
		{ "getSourceBaseDirectory", w_getSourceBaseDirectory },
		{ "getRealDirectory", w_getRealDirectory },
		{ "getExecutablePath", w_getExecutablePath },
		{ "createDirectory", w_createDirectory },
		{ "remove", w_remove },
		{ "read", w_read },
		{ "write", w_write },
		{ "append", w_append },
		{ "getDirectoryItems", w_getDirectoryItems },
		{ "getInfo", w_getInfo },
		{ "setSymlinksEnabled", w_setSymlinksEnabled },
		{ "areSymlinksEnabled", w_areSymlinksEnabled },
		{ "getRequirePath", w_getRequirePath },
		{ "setRequirePath", w_setRequirePath },
	});
}

} // namespace lovejs
