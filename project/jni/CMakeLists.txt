# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
cmake_minimum_required(VERSION 3.14)
project(UFGFootball2027 LANGUAGES C CXX)
if(ANDROID)
  # Required for Android devices using 16 KB pages, including newer Android releases.
  add_link_options("-Wl,-z,max-page-size=16384")
endif()

# Diagnostic APK: frame timings drawn on screen (see mobile_metrics.hpp).
option(UFG_PERF_OVERLAY "Show performance overlay in game" OFF)
if(UFG_PERF_OVERLAY)
  add_compile_definitions(UFG_PERF_OVERLAY=1)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# A phone debug APK still needs an optimized simulation/renderer. Retain symbols
# and assertions; only the machine-code optimization changes (never fast-math).
if(ANDROID)
  add_compile_options("$<$<CONFIG:Debug>:-O2>")
endif()

# Suppress noisy legacy conversion warnings
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-unused-parameter -Wno-unused-variable -Wno-deprecated-declarations")

# Paths
set(ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(DEPS_DIR "${ROOT_DIR}/deps")
set(UPSTREAM_DIR "${ROOT_DIR}/upstream/League-Soccer-master")

# Include directories
include_directories(SYSTEM
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${DEPS_DIR}/boost"
    "${DEPS_DIR}/include"
    "${DEPS_DIR}/include/SDL2"
    "${DEPS_DIR}/SDL2/include"
    "${DEPS_DIR}/SDL2_image/include"
    "${DEPS_DIR}/SDL2_ttf"
    "${DEPS_DIR}/SDL2_gfx"
    "${DEPS_DIR}/sqlite3"
    "${UPSTREAM_DIR}/src"
)

# 1. SDL2 shared library
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory("${DEPS_DIR}/SDL2" deps_sdl2 EXCLUDE_FROM_ALL)
target_sources(SDL2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/mobile_sdl_lifecycle.c")

# 2. SDL2_image static library
file(GLOB SDL2_IMAGE_SOURCES "${DEPS_DIR}/SDL2_image/src/IMG*.c")
add_library(SDL2_image STATIC ${SDL2_IMAGE_SOURCES})
target_include_directories(SDL2_image PUBLIC
    "${DEPS_DIR}/SDL2_image/include"
    "${DEPS_DIR}/SDL2_image/src"
    "${DEPS_DIR}/SDL2/include"
)
target_compile_definitions(SDL2_image PRIVATE
    LOAD_BMP=1 LOAD_GIF=1 LOAD_JPG=1 LOAD_PNG=1 LOAD_TGA=1
    USE_STBIMAGE=1 SDL_IMAGE_SAVE_PNG=1
)
target_link_libraries(SDL2_image PUBLIC SDL2)

# 3. FreeType + SDL2_ttf
set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
add_subdirectory("${DEPS_DIR}/SDL2_ttf/external/freetype" deps_freetype EXCLUDE_FROM_ALL)

add_library(SDL2_ttf STATIC "${DEPS_DIR}/SDL2_ttf/SDL_ttf.c")
target_include_directories(SDL2_ttf PUBLIC
    "${DEPS_DIR}/SDL2_ttf"
    "${DEPS_DIR}/SDL2/include"
    "${DEPS_DIR}/SDL2_ttf/external/freetype/include"
)
target_link_libraries(SDL2_ttf PUBLIC freetype SDL2)

# 4. SDL2_gfx
set(SDL2_GFX_SOURCES
    "${DEPS_DIR}/SDL2_gfx/SDL2_framerate.c"
    "${DEPS_DIR}/SDL2_gfx/SDL2_gfxPrimitives.c"
    "${DEPS_DIR}/SDL2_gfx/SDL2_imageFilter.c"
    "${DEPS_DIR}/SDL2_gfx/SDL2_rotozoom.c"
)
add_library(SDL2_gfx STATIC ${SDL2_GFX_SOURCES})
target_include_directories(SDL2_gfx PUBLIC "${DEPS_DIR}/SDL2_gfx")
target_link_libraries(SDL2_gfx PUBLIC SDL2)

# 5. SQLite3
add_library(sqlite3 STATIC "${DEPS_DIR}/sqlite3/sqlite3.c")
target_include_directories(sqlite3 PUBLIC "${DEPS_DIR}/sqlite3")
target_compile_definitions(sqlite3 PRIVATE SQLITE_THREADSAFE=1 SQLITE_OMIT_LOAD_EXTENSION=1)

# Helper function to prefix file lists with upstream dir
function(prefix_sources out_var)
  set(result "")
  foreach(src IN LISTS ARGN)
    list(APPEND result "${UPSTREAM_DIR}/${src}")
  endforeach()
  set(${out_var} "${result}" PARENT_SCOPE)
endfunction()

# Include upstream sources.cmake
include("${UPSTREAM_DIR}/sources.cmake")

# Prefix all source groups
prefix_sources(P_BASE_SOURCES ${BASE_SOURCES})
prefix_sources(P_BASE_MATH_SOURCES ${BASE_MATH_SOURCES})
prefix_sources(P_SYSTEMS_COMMON_SOURCES ${SYSTEMS_COMMON_SOURCES})
prefix_sources(P_SYSTEMS_GRAPHICS_SOURCES ${SYSTEMS_GRAPHICS_SOURCES})
prefix_sources(P_SYSTEMS_AUDIO_SOURCES ${SYSTEMS_AUDIO_SOURCES})
prefix_sources(P_LOADERS_SOURCES ${LOADERS_SOURCES})
prefix_sources(P_TYPES_SOURCES ${TYPES_SOURCES})
prefix_sources(P_FRAMEWORK_SOURCES ${FRAMEWORK_SOURCES})
prefix_sources(P_SCENE_SOURCES ${SCENE_SOURCES})
prefix_sources(P_MANAGERS_SOURCES ${MANAGERS_SOURCES})
prefix_sources(P_UTILS_SOURCES ${UTILS_SOURCES})
prefix_sources(P_UTILS_GUI2_SOURCES ${UTILS_GUI2_SOURCES})
prefix_sources(P_BLUNTED_CORE_SOURCES ${BLUNTED_CORE_SOURCES})
prefix_sources(P_LEAGUE_SOURCES ${LEAGUE_SOURCES})
prefix_sources(P_GAME_SOURCES ${GAME_SOURCES})
prefix_sources(P_HID_SOURCES ${HID_SOURCES})
prefix_sources(P_MENU_SOURCES ${MENU_SOURCES})
prefix_sources(P_DATA_SOURCES ${DATA_SOURCES})
prefix_sources(P_CORE_SOURCES ${CORE_SOURCES})

# Build math & ballphysics libraries
add_library(gf_mathlib STATIC
    "${UPSTREAM_DIR}/src/base/log.cpp"
    ${P_BASE_MATH_SOURCES}
)

add_library(gf_ballphysicslib STATIC
    "${UPSTREAM_DIR}/src/onthepitch/ballphysics.cpp"
)
target_link_libraries(gf_ballphysicslib PUBLIC gf_mathlib)

# Build OBJECT libraries for the blunted engine
add_library(baselib OBJECT ${P_BASE_SOURCES})
add_library(systemscommonlib OBJECT ${P_SYSTEMS_COMMON_SOURCES})
add_library(systemsgraphicslib OBJECT ${P_SYSTEMS_GRAPHICS_SOURCES})
add_library(systemsaudiolib OBJECT ${P_SYSTEMS_AUDIO_SOURCES})
target_sources(systemsaudiolib PRIVATE
    "${UPSTREAM_DIR}/src/systems/audio/rendering/sdl_audio_renderer.cpp")
target_compile_definitions(systemsaudiolib PRIVATE GF_USE_SDL_AUDIO=1)
add_library(loaderslib OBJECT ${P_LOADERS_SOURCES})
add_library(typeslib OBJECT ${P_TYPES_SOURCES})
add_library(frameworklib OBJECT ${P_FRAMEWORK_SOURCES})
add_library(scenelib OBJECT ${P_SCENE_SOURCES})
add_library(managerslib OBJECT ${P_MANAGERS_SOURCES})
add_library(utilslib OBJECT ${P_UTILS_SOURCES})
add_library(gui2lib OBJECT ${P_UTILS_GUI2_SOURCES})

set(OWN_OBJECTS
    $<TARGET_OBJECTS:baselib>
    $<TARGET_OBJECTS:systemscommonlib>
    $<TARGET_OBJECTS:systemsgraphicslib>
    $<TARGET_OBJECTS:systemsaudiolib>
    $<TARGET_OBJECTS:loaderslib>
    $<TARGET_OBJECTS:typeslib>
    $<TARGET_OBJECTS:frameworklib>
    $<TARGET_OBJECTS:scenelib>
    $<TARGET_OBJECTS:managerslib>
    $<TARGET_OBJECTS:utilslib>
    $<TARGET_OBJECTS:gui2lib>
)

add_library(blunted2 STATIC ${P_BLUNTED_CORE_SOURCES} ${OWN_OBJECTS})
target_link_libraries(blunted2 PUBLIC gf_ballphysicslib gf_mathlib)

add_library(leaguelib STATIC ${P_LEAGUE_SOURCES})
add_library(gamelib STATIC ${P_GAME_SOURCES})
target_link_libraries(gamelib PRIVATE gf_ballphysicslib)

add_library(hidlib STATIC ${P_HID_SOURCES})
add_library(menulib STATIC ${P_MENU_SOURCES})
target_link_libraries(menulib PRIVATE sqlite3)

add_library(datalib STATIC ${P_DATA_SOURCES})

# 6. Main shared library loaded by SDLActivity
# Swappy ships arm builds only; x86_64 (emulator) builds fall back to SDL swap pacing.
set(SWAPPY_ROOT "${DEPS_DIR}/swappy-2.1.3/prefab/modules/swappy_static")
if(EXISTS "${SWAPPY_ROOT}/libs/android.${ANDROID_ABI}/libswappy_static.a")
add_library(swappy_static STATIC IMPORTED)
set_target_properties(swappy_static PROPERTIES IMPORTED_LOCATION "${SWAPPY_ROOT}/libs/android.${ANDROID_ABI}/libswappy_static.a" INTERFACE_INCLUDE_DIRECTORIES "${SWAPPY_ROOT}/include")
target_include_directories(systemsgraphicslib PRIVATE "${SWAPPY_ROOT}/include")
  set(UFG_SWAPPY_LIB swappy_static)
else()
  add_definitions(-DUFG_NO_SWAPPY=1)
  set(UFG_SWAPPY_LIB "")
endif()
add_library(main SHARED ${P_CORE_SOURCES} mobile_bridge.cpp mobile_crash.cpp mobile_studio.cpp mobile_room.cpp mobile_ui.cpp mobile_canvas.cpp mobile_competitions.cpp mobile_career.cpp mobile_skinning.cpp mobile_shadows.cpp mobile_sky.cpp mobile_atmosphere.cpp mobile_pacing.cpp)
target_link_libraries(main PRIVATE
    gamelib
    hidlib
    menulib
    datalib
    leaguelib
    blunted2
    gf_ballphysicslib
    gf_mathlib
    sqlite3
    SDL2_gfx
    SDL2_ttf
    SDL2_image
    SDL2
    GLESv3
    EGL
    android
    log
    m
    dl
    ${UFG_SWAPPY_LIB}
)
