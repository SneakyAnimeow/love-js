cmake_minimum_required(VERSION 3.15)
project(lovejs_native LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
	enable_language(OBJC OBJCXX)
	list(APPEND CMAKE_PREFIX_PATH
		"/opt/homebrew"
		"/opt/homebrew/opt/openal-soft"
		"/usr/local"
		"/usr/local/opt/openal-soft"
	)
	# Prefer Homebrew openal-soft dylib over Apple's deprecated OpenAL.framework
	if(EXISTS "/opt/homebrew/opt/openal-soft/lib/libopenal.dylib")
		set(OPENAL_INCLUDE_DIR "/opt/homebrew/opt/openal-soft/include" CACHE PATH "" FORCE)
		set(OPENAL_LIBRARY "/opt/homebrew/opt/openal-soft/lib/libopenal.dylib" CACHE FILEPATH "" FORCE)
	elseif(EXISTS "/usr/local/opt/openal-soft/lib/libopenal.dylib")
		set(OPENAL_INCLUDE_DIR "/usr/local/opt/openal-soft/include" CACHE PATH "" FORCE)
		set(OPENAL_LIBRARY "/usr/local/opt/openal-soft/lib/libopenal.dylib" CACHE FILEPATH "" FORCE)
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
set(NODE_API_HEADERS_DIR "${WORKSPACE_ROOT}/node_modules/node-api-headers/include")
set(NODE_ADDON_API_DIR "${WORKSPACE_ROOT}/node_modules/node-addon-api")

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
)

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

target_link_libraries(liblove_node PRIVATE love_core)

if(APPLE)
	target_link_options(liblove_node PRIVATE "-undefined" "dynamic_lookup")
endif()
