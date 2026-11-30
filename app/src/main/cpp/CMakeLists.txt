cmake_minimum_required(VERSION 3.22.1)
project(michanisma LANGUAGES C CXX)

include(${CMAKE_CURRENT_LIST_DIR}/../../../../cmake/MichVersion.cmake)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(oboe REQUIRED CONFIG)

add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../../../../core core_build)

add_library(michanisma SHARED
    mich_jni.cpp
    AudioOut.cpp)

target_link_libraries(michanisma PRIVATE
    mich_core
    oboe::oboe
    android
    log
    jnigraphics)

# Android 15+ can use 16 KB pages.
target_link_options(michanisma PRIVATE
    "-Wl,-z,max-page-size=16384"
    "-Wl,-z,common-page-size=16384")

target_compile_options(michanisma PRIVATE -Wall -Wextra -Wno-unused-parameter)
