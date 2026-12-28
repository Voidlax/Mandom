cmake_minimum_required(VERSION 3.21)
project(Mandom C CXX RC)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "ViceHook plugins are x64 only")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # no VC++ redist needed

# The SDK folder of a ViceHook release zip. Point this at a newer one to build against it.
set(VICEHOOK_SDK "${CMAKE_SOURCE_DIR}/SDK" CACHE PATH "ViceHook SDK folder (inc/ and lib/)")

# Hooks for where the loader's say no (src/wayin.h).
add_library(minhook STATIC third/minhook/src/buffer.c third/minhook/src/hook.c third/minhook/src/trampoline.c third/minhook/src/hde/hde64.c)

add_library(Mandom SHARED src/plugin.cpp src/particles.cpp src/poses.cpp src/world.cpp src/explosions.cpp src/audio.cpp src/voices.cpp src/mandom.cpp src/words.cpp src/lines.cpp src/pad.cpp src/stats.cpp src/tasks.cpp src/police.cpp src/clothes.cpp src/watch.cpp src/effect.cpp src/wayin.cpp src/stand.cpp src/assets.cpp assets/assets.rc)
set_target_properties(Mandom PROPERTIES SUFFIX ".asi")
target_include_directories(Mandom PRIVATE "${VICEHOOK_SDK}/inc")
target_link_libraries(Mandom PRIVATE "${VICEHOOK_SDK}/lib/ViceHook.lib" Cabinet minhook)
target_compile_definitions(Mandom PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(Mandom PRIVATE /W4 /WX /utf-8)

# vhsim, the plugin simulator, in build/vhsim: it runs the plugin with no game (SDK/sim/README.md).
option(VICEHOOK_SIM "Build vhsim, the plugin simulator" ON)
if(VICEHOOK_SIM AND EXISTS "${VICEHOOK_SDK}/sim/CMakeLists.txt")
  add_subdirectory("${VICEHOOK_SDK}/sim" vhsim-build)
endif()

enable_testing()
add_executable(timeline_test src/test.cpp)
target_include_directories(timeline_test PRIVATE "${VICEHOOK_SDK}/inc")
add_test(NAME timeline COMMAND timeline_test)
# The whole plugin in a small fake world (SDK/sim/vhsim.cpp): a ped dies and a car is wrecked at 1.5 s, then Page Down.
# Twice: as it comes, where one press turns the watch and it stops by itself, and held as long as the key is.
set(WORLD --result PLAYER_PED_ID=7 --result DOES_ENTITY_EXIST=1
  --result GET_ENTITY_HEALTH=150 --result GET_VEHICLE_ENGINE_HEALTH=1000.0 --result IS_VEHICLE_WINDOW_INTACT=1 --ticks 60 --key 0x22)
set(MENDED --expect "revived 1 (still dead 0), fixed 1 (still wrecked 0)" --expect "native ENTITY::FREEZE_ENTITY_POSITION(21, 0, 1)"
  --expect "native ENTITY::FREEZE_ENTITY_POSITION(21, 0, 0)" --expect "native ENTITY::FREEZE_ENTITY_POSITION(31, 0, 0)"
  --expect "native ENTITY::SET_ENTITY_INVINCIBLE(7, 0, 0)" --expect-not "RESURRECT_PED(7")
set(mandom "style = mandom\nneeds_watch = off\n")
set(without "style = mandom\n")
set(hold "style = hold\n")
set(controls "needs_watch = off\nkey = F7\n")
set(forget "style = mandom\nneeds_watch = off\nmemory = off\n")
foreach(style mandom hold forget without controls)
  file(WRITE "${CMAKE_BINARY_DIR}/${style}/Mandom.ini" "${${style}}")
  add_custom_command(TARGET Mandom POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:Mandom> "${CMAKE_BINARY_DIR}/${style}/Mandom.asi")
endforeach()
add_test(NAME rewind_world COMMAND vhsim "${CMAKE_BINARY_DIR}/mandom/Mandom.asi" ${WORLD} --ticks 100 ${MENDED})
# Without Ringo's watch on the wrist the button does nothing at all.
add_test(NAME rewind_without COMMAND vhsim "${CMAKE_BINARY_DIR}/without/Mandom.asi" ${WORLD} --ticks 100 --expect "Mandom: loaded" --expect-not "Mandom: end" --expect-not "FREEZE_ENTITY_POSITION")
# Another key: Page Down is the game's then.
add_test(NAME rewind_other_key COMMAND vhsim "${CMAKE_BINARY_DIR}/controls/Mandom.asi" ${WORLD} --ticks 100 --expect "Mandom: loaded" --expect-not "Mandom: end")
add_test(NAME rewind_held COMMAND vhsim "${CMAKE_BINARY_DIR}/hold/Mandom.asi" ${WORLD} --ticks 5 ${MENDED})
# Killed by the player: back on their feet they run from him, or shoot when they carry something. Not when they forget.
set(KILLED ${WORLD} --result IS_PED_HUMAN=1 --result GET_PED_SOURCE_OF_DEATH=7 --ticks 100 ${MENDED})
add_test(NAME rewind_flees COMMAND vhsim "${CMAKE_BINARY_DIR}/mandom/Mandom.asi" ${KILLED} --expect "native TASK::TASK_FLEE_PED(21, 0, 7, 0, 0, 0)" --expect-not "TASK_COMBAT_PED" --expect "1 peds remember")
add_test(NAME rewind_fights COMMAND vhsim "${CMAKE_BINARY_DIR}/mandom/Mandom.asi" ${KILLED} --result IS_PED_ARMED=1 --expect "native TASK::TASK_COMBAT_PED(21, 0, 7, 0, 0, 0, " --expect-not "TASK_FLEE_PED")
add_test(NAME rewind_forgets COMMAND vhsim "${CMAKE_BINARY_DIR}/forget/Mandom.asi" ${KILLED} --expect-not "TASK_FLEE_PED" --expect-not "TASK_COMBAT_PED" --expect-not "peds remember")

# The test bench: it causes things and measures what a rewind gives back. Not for players.
add_library(MandomLab SHARED lab/lab.cpp src/world.cpp src/tasks.cpp src/police.cpp src/clothes.cpp)
set_target_properties(MandomLab PROPERTIES SUFFIX ".asi")
target_include_directories(MandomLab PRIVATE "${VICEHOOK_SDK}/inc")
target_link_libraries(MandomLab PRIVATE "${VICEHOOK_SDK}/lib/ViceHook.lib")
target_compile_definitions(MandomLab PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(MandomLab PRIVATE /W4 /WX /utf-8)
add_executable(particles_test src/particles_test.cpp src/particles.cpp)
target_include_directories(particles_test PRIVATE "${VICEHOOK_SDK}/inc")
target_compile_definitions(particles_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN VICEHOOK_BUILDING)
add_test(NAME particles COMMAND particles_test)
add_executable(poses_test src/poses_test.cpp src/poses.cpp)
target_include_directories(poses_test PRIVATE "${VICEHOOK_SDK}/inc")
target_compile_definitions(poses_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN VICEHOOK_BUILDING)
add_test(NAME poses COMMAND poses_test)
add_executable(explosions_test src/explosions_test.cpp src/explosions.cpp)
target_include_directories(explosions_test PRIVATE "${VICEHOOK_SDK}/inc")
target_compile_definitions(explosions_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN VICEHOOK_BUILDING)
add_test(NAME explosions COMMAND explosions_test)
add_executable(effect_test src/effect_test.cpp src/effect.cpp src/pad.cpp src/wayin.cpp src/stand.cpp src/assets.cpp src/poses.cpp src/world.cpp)
target_include_directories(effect_test PRIVATE "${VICEHOOK_SDK}/inc")
target_link_libraries(effect_test PRIVATE "${VICEHOOK_SDK}/lib/ViceHook.lib" Cabinet minhook)
target_compile_definitions(effect_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_options(effect_test PRIVATE /DELAYLOAD:ViceHook.dll)
target_link_libraries(effect_test PRIVATE delayimp)
add_test(NAME effect COMMAND effect_test)
# The way into the frame under VISE, on a real card: a small stand-in for the game draws and presents, the effect must be on its picture.
add_executable(frame_test src/frame_test.cpp src/effect.cpp src/pad.cpp src/wayin.cpp src/stand.cpp src/assets.cpp src/poses.cpp src/world.cpp assets/assets.rc)
target_include_directories(frame_test PRIVATE "${VICEHOOK_SDK}/inc")
target_link_libraries(frame_test PRIVATE "${VICEHOOK_SDK}/lib/ViceHook.lib" Cabinet minhook d3d12 dxgi delayimp)
target_compile_definitions(frame_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_options(frame_test PRIVATE /DELAYLOAD:ViceHook.dll)
add_test(NAME frame COMMAND frame_test)
add_executable(audio_test src/audio_test.cpp src/audio.cpp src/lines.cpp src/voices.cpp src/assets.cpp)
target_link_libraries(audio_test PRIVATE Cabinet)
target_include_directories(audio_test PRIVATE "${VICEHOOK_SDK}/inc")
target_compile_definitions(audio_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN VICEHOOK_BUILDING)
target_compile_options(audio_test PRIVATE /utf-8)
add_test(NAME audio COMMAND audio_test)
add_executable(mandom_test src/mandom_test.cpp src/mandom.cpp)
target_compile_definitions(mandom_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(mandom_test PRIVATE /utf-8)
add_test(NAME mandom COMMAND mandom_test)
add_executable(lines_test src/lines_test.cpp src/lines.cpp)
target_compile_options(lines_test PRIVATE /utf-8)
add_test(NAME lines COMMAND lines_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/lines")
add_executable(stats_test src/stats_test.cpp src/stats.cpp)
target_include_directories(stats_test PRIVATE "${VICEHOOK_SDK}/inc")
target_compile_definitions(stats_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN VICEHOOK_BUILDING)
add_test(NAME stats COMMAND stats_test)
