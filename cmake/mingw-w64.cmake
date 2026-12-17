# Cross build for Windows x86-64: cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++) # for building SDL
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)
# FFmpeg for the videos comes from "tools/build-ffmpeg.sh windows", or the system. Without one, no videos.
get_filename_component(FFMPEG_WINDOWS "${CMAKE_CURRENT_LIST_DIR}/../third_party/ffmpeg-windows" ABSOLUTE)
set(CMAKE_FIND_ROOT_PATH /usr/x86_64-w64-mingw32 "${FFMPEG_WINDOWS}")
set(ENV{PKG_CONFIG_LIBDIR} "${FFMPEG_WINDOWS}/lib/pkgconfig:/usr/x86_64-w64-mingw32/lib/pkgconfig")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
