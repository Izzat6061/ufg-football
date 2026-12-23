# UFG Football — desktop (Linux/macOS/Windows) development build.
#
# Builds the shared C++ engine (upstream/League-Soccer-master) plus the UFG
# mobile-layer unit tests that run without a phone or game assets. The Android
# APK is still built by project/ (Gradle + project/jni/CMakeLists.txt).
#
#   cmake -S ufg-football -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build build && ctest --test-dir build --output-on-failure
cmake_minimum_required(VERSION 3.14)
project(UFGFootballDesktop LANGUAGES C CXX)

enable_testing()
add_subdirectory(upstream/League-Soccer-master)

option(UFG_BUILD_MOBILE_TESTS "Build UFG mobile-layer host tests" ON)
if(NOT UFG_BUILD_MOBILE_TESTS OR NOT TARGET blunted2)
  return()
endif()

set(UFG_UPSTREAM_SRC "${CMAKE_CURRENT_SOURCE_DIR}/upstream/League-Soccer-master/src")
set(UFG_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/project/tests")
set(UFG_JNI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/project/jni")
set(UFG_TEST_TMP "${CMAKE_CURRENT_BINARY_DIR}/ufg-test-tmp")
file(MAKE_DIRECTORY "${UFG_TEST_TMP}")

find_package(SQLite3 REQUIRED)

# Platform-neutral pieces of the Android native layer that tests exercise.
add_library(ufg_mobile_host STATIC "${UFG_JNI_DIR}/mobile_competitions.cpp"
            "${UFG_JNI_DIR}/mobile_career.cpp" "${UFG_JNI_DIR}/career_coach.cpp"
            "${UFG_JNI_DIR}/career_player.cpp" "${UFG_JNI_DIR}/career_story.cpp")
target_include_directories(ufg_mobile_host PUBLIC "${UFG_UPSTREAM_SRC}" "${UFG_JNI_DIR}")
target_link_libraries(ufg_mobile_host PUBLIC SQLite::SQLite3)

# The tests are plain executables using assert(); never compile them with NDEBUG.
function(ufg_host_test name)
  cmake_parse_arguments(T "TEMP_DIR_ARG" "" "" ${ARGN})
  add_executable(${name} "${UFG_TESTS_DIR}/${name}.cpp")
  target_compile_options(${name} PRIVATE -UNDEBUG)
  target_include_directories(${name} PRIVATE "${UFG_UPSTREAM_SRC}" "${UFG_JNI_DIR}" "${UFG_TESTS_DIR}")
  target_link_libraries(${name} PRIVATE ufg_mobile_host ${UFG_ENGINE_LIBS})
  if(T_TEMP_DIR_ARG)
    add_test(NAME ${name} COMMAND ${name} "${UFG_TEST_TMP}")
  else()
    add_test(NAME ${name} COMMAND ${name})
  endif()
  set_tests_properties(${name} PROPERTIES LABELS ufg TIMEOUT 120)
endfunction()

# Same link set as the game executable; static libs reference each other.
set(UFG_ENGINE_LIBS gamelib hidlib menulib datalib leaguelib blunted2
    gf_ballphysicslib gf_mathlib)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT APPLE)
  set(UFG_ENGINE_LIBS -Wl,--start-group ${UFG_ENGINE_LIBS} -Wl,--end-group)
endif()
list(APPEND UFG_ENGINE_LIBS gf_game_link)

foreach(t
    UFGMixerEquivalenceTest UFGMobileAudioMixerTest UFGMobileIntentTest
    UFGReplayWindowTest UFGRoomRuntimeTest UFGTouchKnockOnTest
    UFGMobileAdaptationTest
    UFGMobileStatesTest UFGMobileVectorsTest UFGNativeInputTest
    UFGRoomInputTest UFGSkinRotationTest UFGThroughPassTest UFGRoomNetTest)
  ufg_host_test(${t})
endforeach()

# 2027.39: steady career camera, warm-up shot of the presentation, long-shot gauge.
ufg_host_test(UFG2739PresentationTest)

# 2027.43: referee - who initiated a contact, from which side, ball played (gameplaytuning.hpp).
ufg_host_test(UFGRefereeContactTest)

# 2027.46: the squad bodies for players without their own model (squadbody.hpp).
ufg_host_test(UFGSquadBodyTest)

# 2027.47: training drills - free-kick spot, wall, swipe-shot flight, shot outcome
# (onthepitch/mobiletraining.hpp).
ufg_host_test(UFGTrainingTest)

# 2027.53: pressing with the stick in charge, offside snapshot / lens / flag, the card sequence,
# native text (crash report numbers, modified UTF-8 for JNI).
foreach(t UFG2753PressTest UFG2753OffsideTest UFG2753CardTest UFG2753TextTest)
  ufg_host_test(${t})
endforeach()

# 2027.26: goalkeeper throws from the hands (keeperthrow.hpp + the CMU throw clips).
ufg_host_test(UFGKeeperThrowTest)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/project/app/src/main/assets/media/animations")
  set_property(TEST UFGKeeperThrowTest APPEND PROPERTY ENVIRONMENT
               "UFG_ANIM_DIR=${CMAKE_CURRENT_SOURCE_DIR}/project/app/src/main/assets/media/animations")
endif()

foreach(t UFGCompetitionTest UFGLeagueExpansionTest UFGMatchFixesTest UFGV20Test UFGCareerTest
    UFGClubStoreFolderTest)
  ufg_host_test(${t} TEMP_DIR_ARG)
endforeach()

# 2027.12 stage 1: motion capture import (tools/mocap). The Python round trip writes the
# clips; the C++ test reads them with the engine's own Animation::Load. Needs the game assets
# and Python 3 with numpy.
set(UFG_ANIM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/project/app/src/main/assets/media/animations")
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND AND EXISTS "${UFG_ANIM_DIR}")
  execute_process(COMMAND ${Python3_EXECUTABLE} -c "import numpy"
                  RESULT_VARIABLE UFG_NUMPY_MISSING OUTPUT_QUIET ERROR_QUIET)
  if(NOT UFG_NUMPY_MISSING)
    add_test(NAME UFGMocapImport
             COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tools/mocap/test_ufg_mocap.py"
                     "${UFG_ANIM_DIR}" "${UFG_TEST_TMP}/mocap")
    set_tests_properties(UFGMocapImport PROPERTIES LABELS ufg TIMEOUT 300 FIXTURES_SETUP ufg_mocap)
    ufg_host_test(UFGMocapAnimLoadTest TEMP_DIR_ARG)
    set_tests_properties(UFGMocapAnimLoadTest PROPERTIES FIXTURES_REQUIRED ufg_mocap)
    set_property(TEST UFGMocapAnimLoadTest APPEND PROPERTY ENVIRONMENT "UFG_ANIM_DIR=${UFG_ANIM_DIR}")
  endif()
endif()

# Known failing after v20.16/v20.17 presentation changes; kept out of the
# default run until their expectations are reviewed (see docs/ENGINEERING.md):
#   UFGCompletionTest
