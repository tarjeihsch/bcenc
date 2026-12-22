cmake_minimum_required(VERSION 3.24)

# Standalone BC5/BC7 texture compressor wrapping the minimal portable files of
# richgel999/bc7enc_rdo at b9438627eef73a1157e84201b6fa6eb2ffd6d9f0.
project(bcenc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
endif()

add_executable(bcenc main.cpp bc7enc.cpp rgbcx.cpp)

# No floating point contraction, so a texture encodes to the same blocks on Windows and Linux.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        target_compile_options(bcenc PRIVATE "/clang:-ffp-contract=off")
    else()
        target_compile_options(bcenc PRIVATE "-ffp-contract=off" "-ffunction-sections" "-fdata-sections")
    endif()
endif()

if(NOT MSVC)
    target_link_options(bcenc PRIVATE -static-libstdc++ -static-libgcc -Wl,--gc-sections -s)
endif()
