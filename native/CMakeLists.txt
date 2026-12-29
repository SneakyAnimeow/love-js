# Copyright (c) 2026 SneakyAnimeow — MIT License (see LICENSE-MIT)

cmake_minimum_required(VERSION 3.20)
project(lovejs_native LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
	enable_language(OBJC OBJCXX)
	if(LOVEJS_MACOS_SYSROOT)
		# Isolated cross-compile sysroot (e.g. arm64 Homebrew bottles on an Intel host)
		set(CMAKE_PREFIX_PATH "${LOVEJS_MACOS_SYSROOT}" "${LOVEJS_MACOS_SYSROOT}/opt/openal-soft" CACHE STRING "" FORCE)
		set(CMAKE_IGNORE_PREFIX_PATH "/usr/local" "/opt/homebrew" CACHE STRING "" FORCE)
		if(NOT OPENAL_INCLUDE_DIR AND EXISTS "${LOVEJS_MACOS_SYSROOT}/include/AL/al.h")
			set(OPENAL_INCLUDE_DIR "${LOVEJS_MACOS_SYSROOT}/include" CACHE PATH "" FORCE)
		endif()
		if(NOT OPENAL_LIBRARY AND EXISTS "${LOVEJS_MACOS_SYSROOT}/lib/libopenal.dylib")
			set(OPENAL_LIBRARY "${LOVEJS_MACOS_SYSROOT}/lib/libopenal.dylib" CACHE FILEPATH "" FORCE)
		endif()
		# Ensure LÖVE's Find*.cmake modules (which hardcode /usr/local in PATHS) pick the sysroot first
		set(CMAKE_FIND_FRAMEWORK LAST)
		foreach(_pkg_var IN ITEMS
			MODPLUG_INCLUDE_DIR MODPLUG_LIBRARY
			OGG_INCLUDE_DIR OGG_LIBRARY
			VORBIS_INCLUDE_DIR VORBIS_LIBRARY VORBISFILE_LIBRARY
			THEORA_INCLUDE_DIR THEORA_LIBRARY THEORADEC_LIBRARY
			MPG123_INCLUDE_DIR MPG123_LIBRARY
			FREETYPE_INCLUDE_DIR_ft2build FREETYPE_INCLUDE_DIR_freetype2 FREETYPE_LIBRARY
		)
			# Let find_path/find_library resolve from CMAKE_PREFIX_PATH with host prefixes ignored
		endforeach()
	else()
		list(APPEND CMAKE_PREFIX_PATH
			"/opt/homebrew"
			"/opt/homebrew/opt/openal-soft"
			"/usr/local"
			"/usr/local/opt/openal-soft"
		)
		# Prefer Homebrew openal-soft dylib over Apple's deprecated OpenAL.framework
		if(NOT OPENAL_LIBRARY AND EXISTS "/opt/homebrew/opt/openal-soft/lib/libopenal.dylib")
			set(OPENAL_INCLUDE_DIR "/opt/homebrew/opt/openal-soft/include" CACHE PATH "" FORCE)
			set(OPENAL_LIBRARY "/opt/homebrew/opt/openal-soft/lib/libopenal.dylib" CACHE FILEPATH "" FORCE)
		elseif(NOT OPENAL_LIBRARY AND EXISTS "/usr/local/opt/openal-soft/lib/libopenal.dylib")
			set(OPENAL_INCLUDE_DIR "/usr/local/opt/openal-soft/include" CACHE PATH "" FORCE)
			set(OPENAL_LIBRARY "/usr/local/opt/openal-soft/lib/libopenal.dylib" CACHE FILEPATH "" FORCE)
		endif()
	endif()
endif()

# Build Lua-free LÖVE core static library (works both inside the fork root and as a sibling love/ directory)
set(LOVE_CORE_ONLY ON CACHE BOOL "" FORCE)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../src/common/Object.h")
	set(LOVE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/..")
else()
	set(LOVE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../love")
endif()

add_subdirectory("${LOVE_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/love_core_build")

# Node-API headers directly from project-local node_modules (zero ~/.node-gyp cache)
set(WORKSPACE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
if(EXISTS "${WORKSPACE_ROOT}/node_modules/node-api-headers/include/node_api.h")
	set(NODE_MODULES_DIR "${WORKSPACE_ROOT}/node_modules")
elseif(EXISTS "${WORKSPACE_ROOT}/../node_modules/node-api-headers/include/node_api.h")
	set(NODE_MODULES_DIR "${WORKSPACE_ROOT}/../node_modules")
else()
	set(NODE_MODULES_DIR "${WORKSPACE_ROOT}/node_modules")
endif()
set(NODE_API_HEADERS_ROOT "${NODE_MODULES_DIR}/node-api-headers")
set(NODE_API_HEADERS_DIR "${NODE_API_HEADERS_ROOT}/include")
set(NODE_ADDON_API_DIR "${NODE_MODULES_DIR}/node-addon-api")

if(NOT EXISTS "${NODE_API_HEADERS_DIR}/node_api.h")
	message(FATAL_ERROR "Missing node-api-headers at ${NODE_API_HEADERS_DIR}. Run 'npm install' first.")
endif()
if(NOT EXISTS "${NODE_ADDON_API_DIR}/napi.h")
	message(FATAL_ERROR "Missing node-addon-api at ${NODE_ADDON_API_DIR}. Run 'npm install' first.")
endif()

set(LOVE_NODE_SRC
	src/addon.cpp
	src/js_runtime.cpp
	src/js_reference.cpp
	src/js_variant.cpp
	src/data_pack.cpp
	src/modules/mod_data.cpp
	src/modules/mod_math.cpp
	src/modules/mod_image.cpp
	src/modules/mod_font.cpp
	src/modules/mod_filesystem.cpp
	src/modules/mod_timer.cpp
	src/modules/mod_system.cpp
	src/modules/mod_event.cpp
	src/modules/mod_window.cpp
	src/modules/mod_keyboard.cpp
	src/modules/mod_mouse.cpp
	src/modules/mod_joystick.cpp
	src/modules/mod_touch.cpp
	src/modules/mod_sound.cpp
	src/modules/mod_audio.cpp
	src/modules/mod_video.cpp
	src/modules/mod_physics.cpp
	src/modules/physics_core.cpp
	src/modules/physics_shapes.cpp
	src/modules/physics_joints.cpp
	src/modules/mod_thread.cpp
	src/modules/mod_enet.cpp
	src/modules/mod_d3_model.cpp
	src/modules/mod_d3_physics.cpp
	src/modules/mod_graphics.cpp
	src/modules/graphics_factories_a.cpp
	src/modules/graphics_factories_b.cpp
	src/modules/graphics_factories_c.cpp
	src/modules/graphics_video.cpp
	src/modules/graphics_state.cpp
	src/modules/graphics_texture.cpp
	src/modules/graphics_shader.cpp
	src/modules/graphics_font_text.cpp
	src/modules/graphics_spritebatch.cpp
	src/modules/graphics_mesh.cpp
	src/modules/graphics_particles.cpp
)

add_library(liblove_node MODULE ${LOVE_NODE_SRC})
set_target_properties(liblove_node PROPERTIES
	PREFIX ""
	SUFFIX ".node"
	OUTPUT_NAME "liblove_node"
	LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
	RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
	ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)
# Multi-config generators (e.g. Visual Studio) otherwise append a config
# subdirectory and put liblove_node.node under build/<Config>/.
foreach(LOVEJS_CONFIG IN ITEMS DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
	set_target_properties(liblove_node PROPERTIES
		"LIBRARY_OUTPUT_DIRECTORY_${LOVEJS_CONFIG}" "${CMAKE_BINARY_DIR}"
		"RUNTIME_OUTPUT_DIRECTORY_${LOVEJS_CONFIG}" "${CMAKE_BINARY_DIR}"
		"ARCHIVE_OUTPUT_DIRECTORY_${LOVEJS_CONFIG}" "${CMAKE_BINARY_DIR}"
	)
endforeach()

target_compile_definitions(liblove_node PRIVATE
	NAPI_VERSION=9
	NAPI_CPP_EXCEPTIONS
	LOVE_NO_LUA
)

target_include_directories(liblove_node PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/src"
	"${NODE_API_HEADERS_DIR}"
	"${NODE_ADDON_API_DIR}"
)

# Fetch & build JoltPhysics (MIT, zero external dependencies) for love.d3.physics
include(FetchContent)
set(OVERRIDE_CXX_FLAGS OFF CACHE BOOL "" FORCE)
set(INTERPROCEDURAL_OPTIMIZATION OFF CACHE BOOL "" FORCE)
set(ENABLE_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
set(GENERATE_DEBUG_SYMBOLS OFF CACHE BOOL "" FORCE)
set(USE_STATIC_MSVC_RUNTIME_LIBRARY OFF CACHE BOOL "" FORCE)
set(CPP_EXCEPTIONS_ENABLED ON CACHE BOOL "" FORCE)
set(CPP_RTTI_ENABLED ON CACHE BOOL "" FORCE)
set(DEBUG_RENDERER_IN_DEBUG_AND_RELEASE OFF CACHE BOOL "" FORCE)
set(PROFILER_IN_DEBUG_AND_RELEASE OFF CACHE BOOL "" FORCE)
set(ENABLE_OBJECT_STREAM OFF CACHE BOOL "" FORCE)
set(ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(FLOATING_POINT_EXCEPTIONS_ENABLED OFF CACHE BOOL "" FORCE)
set(USE_AVX512 OFF CACHE BOOL "" FORCE)
set(USE_AVX2 OFF CACHE BOOL "" FORCE)
set(USE_AVX OFF CACHE BOOL "" FORCE)
set(USE_SSE4_1 OFF CACHE BOOL "" FORCE)
set(USE_SSE4_2 OFF CACHE BOOL "" FORCE)
set(USE_LZCNT OFF CACHE BOOL "" FORCE)
set(USE_TZCNT OFF CACHE BOOL "" FORCE)
set(USE_F16C OFF CACHE BOOL "" FORCE)
set(USE_FMADD OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
	JoltPhysics
	URL "https://github.com/jrouwe/JoltPhysics/archive/refs/tags/v5.2.0.tar.gz"
	SOURCE_SUBDIR "Build"
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(JoltPhysics)

target_link_libraries(liblove_node PRIVATE love_core Jolt)

if(APPLE)
	target_link_options(liblove_node PRIVATE "-undefined" "dynamic_lookup")
endif()

if(WIN32)
	target_compile_definitions(liblove_node PRIVATE WIN32_LEAN_AND_MEAN)
	# Generate the Node-API import library from the bundled node-api-headers
	# .def file with MSVC's lib.exe, avoiding node-gyp's ~/.node-gyp download.
	set(NODE_API_DEF "${NODE_API_HEADERS_ROOT}/def/node_api.def")
	if(NOT EXISTS "${NODE_API_DEF}")
		message(FATAL_ERROR "Missing Node-API .def file at ${NODE_API_DEF}. Run 'npm install' first.")
	endif()

	if(MSVC)
		set(LOVEJS_LIB_HINTS)
		foreach(LOVEJS_TOOL_VAR CMAKE_AR CMAKE_LINKER CMAKE_CXX_COMPILER)
			if(${LOVEJS_TOOL_VAR})
				get_filename_component(LOVEJS_TOOL_DIR "${${LOVEJS_TOOL_VAR}}" DIRECTORY)
				list(APPEND LOVEJS_LIB_HINTS "${LOVEJS_TOOL_DIR}")
			endif()
		endforeach()
		file(GLOB LOVEJS_VS_LIB_CANDIDATES
			"C:/Program Files/Microsoft Visual Studio/*/*/VC/Tools/MSVC/*/bin/Hostx64/x64/lib.exe"
			"C:/Program Files/Microsoft Visual Studio/*/*/VC/Tools/MSVC/*/bin/Hostarm64/arm64/lib.exe"
			"C:/Program Files/Microsoft Visual Studio/*/*/VC/Tools/MSVC/*/bin/Hostx64/arm64/lib.exe"
			"C:/Program Files (x86)/Microsoft Visual Studio/*/*/VC/Tools/MSVC/*/bin/Hostx64/x64/lib.exe"
			"C:/Program Files (x86)/Microsoft Visual Studio/*/*/VC/Tools/MSVC/*/bin/Hostarm64/arm64/lib.exe"
			"C:/Program Files (x86)/Microsoft Visual Studio/*/*/VC/Tools/MSVC/*/bin/Hostx64/arm64/lib.exe"
		)
		list(APPEND LOVEJS_LIB_HINTS ${LOVEJS_VS_LIB_CANDIDATES})
		find_program(LOVEJS_LIB_EXE NAMES lib.exe HINTS ${LOVEJS_LIB_HINTS})
		if(NOT LOVEJS_LIB_EXE AND CMAKE_AR)
			set(LOVEJS_LIB_EXE "${CMAKE_AR}")
		endif()
		if(NOT LOVEJS_LIB_EXE)
			message(FATAL_ERROR "Could not find MSVC lib.exe to generate Node-API import library.")
		endif()

		if(CMAKE_SIZEOF_VOID_P EQUAL 8)
			if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64|aarch64)$" OR CMAKE_GENERATOR_PLATFORM MATCHES "^(ARM64|arm64|aarch64)$")
				set(NODE_API_MACHINE ARM64)
			else()
				set(NODE_API_MACHINE X64)
			endif()
		else()
			if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM|arm)")
				set(NODE_API_MACHINE ARM)
			else()
				set(NODE_API_MACHINE X86)
			endif()
		endif()

		set(NODE_API_IMPORT_LIB "${CMAKE_CURRENT_BINARY_DIR}/node_api.lib")
		add_custom_command(
			OUTPUT "${NODE_API_IMPORT_LIB}"
			COMMAND "${LOVEJS_LIB_EXE}"
				/NOLOGO
				"/MACHINE:${NODE_API_MACHINE}"
				"/DEF:${NODE_API_DEF}"
				"/OUT:${NODE_API_IMPORT_LIB}"
			DEPENDS "${NODE_API_DEF}"
			COMMENT "Generating Node-API import library from node_api.def"
			VERBATIM
		)
		add_custom_target(love_node_api_import_lib DEPENDS "${NODE_API_IMPORT_LIB}")
		add_dependencies(liblove_node love_node_api_import_lib)
		target_link_libraries(liblove_node PRIVATE "${NODE_API_IMPORT_LIB}")
	endif()

	# The upstream core's Windows system libraries aren't added while MSVC was
	# shadowed during configure, so link them explicitly on the final module.
	target_link_libraries(liblove_node PRIVATE opengl32 winmm ws2_32 dwmapi)
endif()
