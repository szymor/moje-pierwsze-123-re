cmake_minimum_required(VERSION 3.20)
project(mp123 VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

option(MP123_SANITIZE "Build with AddressSanitizer and UBSan" OFF)
option(MP123_FUZZ "Build the libFuzzer targets (needs Clang)" OFF)

find_package(SDL3 3.4 REQUIRED CONFIG)

add_library(mp123_options INTERFACE)
target_compile_options(mp123_options INTERFACE -Wall -Wextra -Wpedantic -Wshadow)
if(MP123_SANITIZE)
  target_compile_options(mp123_options INTERFACE -fsanitize=address,undefined -fno-sanitize-recover=undefined)
  target_link_options(mp123_options INTERFACE -fsanitize=address,undefined)
endif()
if(MP123_FUZZ)
  target_compile_options(mp123_options INTERFACE -fsanitize=fuzzer-no-link,address,undefined
                         -fno-sanitize-recover=undefined)
  target_link_options(mp123_options INTERFACE -fsanitize=address,undefined)
endif()

# Headless core: no window, no audio device. SDL supplies files and memory only.
add_library(mp123_core STATIC
  src/formats/chunk.c
  src/formats/img.c
  src/formats/pe.c
  src/formats/res.c
  src/formats/sprite.c
  src/vfs/vfs.c)
target_include_directories(mp123_core PUBLIC src)
target_link_libraries(mp123_core PUBLIC SDL3::SDL3 PRIVATE mp123_options)

add_executable(mp123tool src/tool/main.c)
target_link_libraries(mp123tool PRIVATE mp123_core mp123_options)

# The game itself: no window, and nothing in it reads a clock.
add_library(mp123_engine STATIC
  src/engine/anim.c
  src/engine/audio.c
  src/engine/button.c
  src/engine/game.c
  src/screens/credits.c src/screens/map.c src/screens/train.c
  src/screens/task.c
  src/screens/title.c
  src/screens/z01.c src/screens/z02.c src/screens/z03.c src/screens/z04.c src/screens/z05.c src/screens/z06.c src/screens/z07.c src/screens/z08.c
  src/screens/z09.c src/screens/z10.c src/screens/z11.c src/screens/carry.c src/screens/z12.c
  src/screens/z13.c src/screens/z14.c src/screens/z15.c src/screens/z16.c src/screens/z17.c
  src/screens/z18.c src/screens/z19.c src/screens/z20.c src/screens/z21.c
  src/screens/z23.c src/screens/z24.c)
target_link_libraries(mp123_engine PUBLIC mp123_core PRIVATE mp123_options)

add_executable(mp123 WIN32 src/player/main.c src/player/script.c src/player/viewer.c src/player/window.c)
target_link_libraries(mp123 PRIVATE mp123_engine mp123_options)

enable_testing()
add_executable(test_core tests/test_core.c)
target_link_libraries(test_core PRIVATE mp123_core mp123_options)
add_test(NAME core COMMAND test_core)
add_executable(test_engine tests/test_engine.c)
target_link_libraries(test_engine PRIVATE mp123_engine mp123_options)
add_test(NAME engine COMMAND test_engine)

if(MP123_FUZZ)
  add_executable(fuzz_formats tests/fuzz_formats.c)
  target_link_libraries(fuzz_formats PRIVATE mp123_core mp123_options)
  target_link_options(fuzz_formats PRIVATE -fsanitize=fuzzer)
endif()
