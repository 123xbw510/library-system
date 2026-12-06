# 跨平台构建脚本（Windows / Linux / macOS）
# 用法：
#   cmake -S . -B build
#   cmake --build build
cmake_minimum_required(VERSION 3.13)
project(library-system LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(library-system
    main.cpp
    library.cpp
    reservation.cpp
    resource.cpp
    user.cpp
)

# MSVC：源码与执行字符集统一为 UTF-8（配合 encoding.h 的控制台设置）
if(MSVC)
    target_compile_options(library-system PRIVATE /utf-8)
endif()

# MinGW：静态链接，生成的 exe 不依赖 libstdc++/libgcc DLL
if(MINGW)
    target_link_options(library-system PRIVATE -static)
endif()
