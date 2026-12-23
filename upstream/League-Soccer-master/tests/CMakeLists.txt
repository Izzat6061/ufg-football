include(FetchContent)
include(GoogleTest)

find_package(SQLite3 REQUIRED)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

set(GOOGLETEST_FETCHCONTENT_ARGS
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)

# DOWNLOAD_EXTRACT_TIMESTAMP was added in CMake 3.24. Ubuntu 22.04 ships
# CMake 3.22, where the unknown keyword is interpreted as a second URL and
# makes FetchContent configuration fail.
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.24)
  list(APPEND GOOGLETEST_FETCHCONTENT_ARGS DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
endif()

FetchContent_Declare(googletest ${GOOGLETEST_FETCHCONTENT_ARGS})

FetchContent_MakeAvailable(googletest)

add_executable(gameplayfootball_math_tests
  base/math_test.cpp
  onthepitch/ball_physics_test.cpp
  onthepitch/gameplay_audit_test.cpp
  onthepitch/goal_celebration_test.cpp
  onthepitch/matchday_feel_test.cpp
  onthepitch/shot_and_levels_test.cpp
  onthepitch/pose_carry_test.cpp
  onthepitch/laws_test.cpp
  onthepitch/wetpitch_test.cpp
  onthepitch/slidetackle_test.cpp
  onthepitch/dribbletouch_test.cpp
  onthepitch/trailer_test.cpp
  onthepitch/sent_off_test.cpp
  onthepitch/pitch_sampling_test.cpp
  onthepitch/foot_ik_test.cpp
  graphics/player_detail_test.cpp
  graphics/smooth_picture_test.cpp
)

target_include_directories(gameplayfootball_math_tests PRIVATE
  ${PROJECT_SOURCE_DIR}/src
)

target_link_libraries(gameplayfootball_math_tests PRIVATE
  gf_ballphysicslib
  gf_mathlib
  GTest::gtest_main
)

# 2027.57: the recorded scenes (media/film/*.ufm) are checked as they are shipped.
target_compile_definitions(gameplayfootball_math_tests PRIVATE
  UFG_FILM_DIR="${PROJECT_SOURCE_DIR}/../../project/app/src/main/assets/media/film"
)

gtest_discover_tests(gameplayfootball_math_tests
  WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
)

# Velocity state machine unit tests (task 2.5)
add_executable(gameplayfootball_velocity_tests
  onthepitch/velocity_state_test.cpp
)

target_include_directories(gameplayfootball_velocity_tests PRIVATE
  ${PROJECT_SOURCE_DIR}/src
)

target_link_libraries(gameplayfootball_velocity_tests PRIVATE
  GTest::gtest_main
)

gtest_discover_tests(gameplayfootball_velocity_tests
  WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
)

# Match simulation integration tests (task 2.6)
add_executable(gameplayfootball_integration_tests
  integration/match_simulation_test.cpp
)

target_include_directories(gameplayfootball_integration_tests PRIVATE
  ${PROJECT_SOURCE_DIR}/src
)

target_link_libraries(gameplayfootball_integration_tests PRIVATE
  GTest::gtest_main
)

gtest_discover_tests(gameplayfootball_integration_tests
  WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
)

add_executable(gameplayfootball_league_integration_tests
  integration/league_bootstrap_test.cpp
  ${PROJECT_SOURCE_DIR}/src/league/leaguecode.cpp
  ${PROJECT_SOURCE_DIR}/src/league/leaguesetup.cpp
  ${PROJECT_SOURCE_DIR}/src/utils/database.cpp
  ${PROJECT_SOURCE_DIR}/src/utils/xmlloader.cpp
  ${PROJECT_SOURCE_DIR}/src/base/properties.cpp
  ${PROJECT_SOURCE_DIR}/src/base/utils.cpp
)

target_include_directories(gameplayfootball_league_integration_tests PRIVATE
  ${PROJECT_SOURCE_DIR}/src
)

target_link_libraries(gameplayfootball_league_integration_tests PRIVATE
  gf_mathlib
  GTest::gtest_main
  SQLite::SQLite3
)

gtest_discover_tests(gameplayfootball_league_integration_tests
  WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
)

# Career data unit tests (Phase 6: tasks 6.13, 6.16, 6.17)
# Also covers the stat-based match simulation (career_database.cpp).
add_executable(gameplayfootball_career_tests
  career/career_modules_test.cpp
  career/careerdata_test.cpp
  career/career_simulation_test.cpp
  career/career_saveload_test.cpp
  career/career_fixture_test.cpp
  career/career_longrun_audit_test.cpp
  menu/slider_ux_test.cpp
  menu/grid_layout_test.cpp
  ${PROJECT_SOURCE_DIR}/src/data/careerdata.cpp
  ${PROJECT_SOURCE_DIR}/src/data/draftdata.cpp
  ${PROJECT_SOURCE_DIR}/src/data/scoutingdata.cpp
  ${PROJECT_SOURCE_DIR}/src/menu/career/career_board.cpp
  ${PROJECT_SOURCE_DIR}/src/menu/career/career_common.cpp
  ${PROJECT_SOURCE_DIR}/src/menu/career/career_database.cpp
  ${PROJECT_SOURCE_DIR}/src/menu/career/career_finance.cpp
  ${PROJECT_SOURCE_DIR}/src/menu/career/career_persistence.cpp
  ${PROJECT_SOURCE_DIR}/src/menu/career/career_sim.cpp
  ${PROJECT_SOURCE_DIR}/src/menu/career/career_sponsors.cpp
  ${PROJECT_SOURCE_DIR}/src/menu/career/career_staff.cpp
  ${PROJECT_SOURCE_DIR}/src/menu/career/career_training.cpp
  ${PROJECT_SOURCE_DIR}/src/menu/career/career_transfers.cpp
  ${PROJECT_SOURCE_DIR}/src/utils/localization.cpp
  ${PROJECT_SOURCE_DIR}/src/base/log.cpp
  ${PROJECT_SOURCE_DIR}/src/base/utils.cpp
)

target_include_directories(gameplayfootball_career_tests PRIVATE
  ${PROJECT_SOURCE_DIR}/src
  ${GF_BOOST_INCLUDE_DIRS}
  ${SQLite3_INCLUDE_DIRS}
)

target_link_libraries(gameplayfootball_career_tests PRIVATE
  gf_mathlib
  GTest::gtest_main
  SQLite::SQLite3
)

# Localisation tests read locale/*.ini. Upstream keeps them in data/; the UFG
# Android fork keeps them with the APK assets.
if(EXISTS "${PROJECT_SOURCE_DIR}/data/locale")
  set(GF_LOCALE_TEST_DIR "${PROJECT_SOURCE_DIR}/data")
else()
  set(GF_LOCALE_TEST_DIR "${PROJECT_SOURCE_DIR}/../../project/app/src/main/assets")
endif()
gtest_discover_tests(gameplayfootball_career_tests
  WORKING_DIRECTORY ${GF_LOCALE_TEST_DIR}
)

# base/utils.cpp and utils/localization.cpp read files through SDL_RWops so the
# same code can open packaged Android assets; link SDL wherever they are used.
foreach(gf_sdl_rw_test gameplayfootball_math_tests gameplayfootball_league_integration_tests
        gameplayfootball_career_tests)
  if(GF_SDL2_TARGET)
    target_link_libraries(${gf_sdl_rw_test} PRIVATE ${GF_SDL2_TARGET})
  elseif(SDL2_LIBRARIES)
    target_link_libraries(${gf_sdl_rw_test} PRIVATE ${SDL2_LIBRARIES})
  endif()
endforeach()

# Exercise the production WAV loader when the SDL game is available.
if(TARGET blunted2)
  add_executable(gameplayfootball_audio_tests audio/wav_loader_test.cpp)
  gf_target_includes(gameplayfootball_audio_tests)
  target_link_libraries(gameplayfootball_audio_tests PRIVATE blunted2 GTest::gtest_main)
  if(GF_SDL2_TARGET)
    target_link_libraries(gameplayfootball_audio_tests PRIVATE ${GF_SDL2_TARGET})
  else()
    target_link_libraries(gameplayfootball_audio_tests PRIVATE ${SDL2_LIBRARIES})
  endif()
  # Share the game's runtime DLL directory on Windows.
  set_target_properties(gameplayfootball_audio_tests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
  gtest_discover_tests(gameplayfootball_audio_tests
    DISCOVERY_MODE PRE_TEST WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
endif()
