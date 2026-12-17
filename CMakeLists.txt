cmake_minimum_required(VERSION 3.20)
project(mp123 VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

option(MP123_SANITIZE "Build with AddressSanitizer and UBSan" OFF)
option(MP123_PACKAGE "For tools/package: static SDL if there is one, libraries next to the program" OFF)
option(MP123_FUZZ "Build the libFuzzer targets (needs Clang)" OFF)

find_package(SDL3 3.4 REQUIRED CONFIG)

# Only the three intro videos need FFmpeg. Without it they are left out, and tools/check fails on the disc's videos.
option(MP123_VIDEO "Play the intro videos with FFmpeg" ON)
if(MP123_VIDEO)
  find_package(PkgConfig)
  if(PkgConfig_FOUND)
    pkg_check_modules(FFMPEG IMPORTED_TARGET libavcodec libavutil)
  endif()
  if(NOT FFMPEG_FOUND)
    message(WARNING "FFmpeg not found: the intro videos will be left out")
  endif()
endif()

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
  src/formats/avi.c
  src/formats/chunk.c
  src/formats/img.c
  src/formats/pe.c
  src/formats/res.c
  src/formats/sprite.c
  src/vfs/vfs.c)
target_include_directories(mp123_core PUBLIC src)
if(MP123_PACKAGE AND TARGET SDL3::SDL3-static)
  target_link_libraries(mp123_core PUBLIC SDL3::SDL3-static PRIVATE mp123_options)
else()
  target_link_libraries(mp123_core PUBLIC SDL3::SDL3 PRIVATE mp123_options)
endif()

add_executable(mp123tool src/tool/main.c)
target_link_libraries(mp123tool PRIVATE mp123_core mp123_options)

# The game itself: no window, and nothing in it reads a clock.
add_library(mp123_engine STATIC
  src/engine/anim.c
  src/engine/audio.c
  src/engine/button.c
  src/engine/game.c
  src/engine/video.c
  src/screens/credits.c src/screens/map.c src/screens/train.c
  src/screens/task.c
  src/screens/title.c
  src/screens/z01.c src/screens/z02.c src/screens/z03.c src/screens/z04.c src/screens/z05.c src/screens/z06.c src/screens/z07.c src/screens/z08.c
  src/screens/z09.c src/screens/z10.c src/screens/z11.c src/screens/carry.c src/screens/z12.c
  src/screens/z13.c src/screens/z14.c src/screens/z15.c src/screens/z16.c src/screens/z17.c
  src/screens/z18.c src/screens/z19.c src/screens/z20.c src/screens/z21.c
  src/screens/z23.c src/screens/z24.c)
target_link_libraries(mp123_engine PUBLIC mp123_core PRIVATE mp123_options)
if(FFMPEG_FOUND)
  target_compile_definitions(mp123_engine PRIVATE MP123_VIDEO)
  target_link_libraries(mp123_engine PRIVATE PkgConfig::FFMPEG)
endif()

add_executable(mp123 WIN32 src/player/main.c src/player/disc.c src/player/script.c src/player/viewer.c src/player/window.c)
target_link_libraries(mp123 PRIVATE mp123_engine mp123_options)

if(MP123_PACKAGE)
  # Everything the program needs goes into one folder. tools/package checks what is in it.
  if(NOT FFMPEG_LIBRARY_DIRS MATCHES "third_party/ffmpeg-")
    message(FATAL_ERROR "A package needs FFmpeg: run tools/build-ffmpeg.sh first")
  endif()
  if(WIN32)
    set(libraries .)
    file(GLOB ffmpeg_files "${FFMPEG_LIBRARY_DIRS}/../bin/*.dll")
  else()
    set(libraries lib)
    file(GLOB ffmpeg_files "${FFMPEG_LIBRARY_DIRS}/lib*.so.[0-9][0-9]")
    # The old kind of path, because libavcodec looks for libavutil with it too.
    target_link_options(mp123 PRIVATE -Wl,--disable-new-dtags)
    set_target_properties(mp123 PROPERTIES INSTALL_RPATH "$ORIGIN/lib")
    install(FILES packaging/mp123.desktop packaging/mp123.svg DESTINATION .)
  endif()
  foreach(file ${ffmpeg_files})
    get_filename_component(real "${file}" REALPATH)
    get_filename_component(name "${file}" NAME)
    install(FILES "${real}" DESTINATION ${libraries} RENAME "${name}")
  endforeach()
  if(NOT TARGET SDL3::SDL3-static)
    install(FILES "$<TARGET_FILE:SDL3::SDL3>" DESTINATION ${libraries} RENAME "$<TARGET_SONAME_FILE_NAME:SDL3::SDL3>")
  endif()
  install(TARGETS mp123 RUNTIME DESTINATION .)
  install(FILES packaging/README.txt DESTINATION .)
  install(FILES LICENSE DESTINATION . RENAME LICENSE.txt)
  install(FILES packaging/NOTICES.txt packaging/SDL-LICENSE.txt "${FFMPEG_LIBRARY_DIRS}/../share/ffmpeg.txt"
                "${FFMPEG_LIBRARY_DIRS}/../share/COPYING.LGPLv2.1" DESTINATION licenses)
  if(WIN32)
    set(CPACK_GENERATOR ZIP)
    set(CPACK_SYSTEM_NAME windows-x86_64)
  else()
    set(CPACK_GENERATOR TGZ)
    set(CPACK_SYSTEM_NAME linux-x86_64)
  endif()
  set(CPACK_STRIP_FILES ON)
  include(CPack)
endif()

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
