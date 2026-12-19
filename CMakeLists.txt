cmake_minimum_required(VERSION 3.24)
project(x3gps VERSION 0.3.0 LANGUAGES CXX) # the release workflow checks a release branch against this

# VISE's plugin header (one file); pinned to a commit.
include(FetchContent)
FetchContent_Declare(vise GIT_REPOSITORY https://github.com/letilav0/VISE.git GIT_TAG c0696fc GIT_SHALLOW FALSE
    SOURCE_SUBDIR none) # only downloaded: its own build is not wanted
FetchContent_MakeAvailable(vise)

add_library(x3gps SHARED x3gps.cpp menu.cpp)
target_compile_features(x3gps PRIVATE cxx_std_20)
target_include_directories(x3gps PRIVATE "${vise_SOURCE_DIR}/sdk/include")
target_compile_options(x3gps PRIVATE /W4 /permissive- /utf-8)
target_compile_definitions(x3gps PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE X3GPS_VERSION="${PROJECT_VERSION}")
# Static runtime: the .asi goes into VISE's plugins folder on its own.
set_target_properties(x3gps PROPERTIES PREFIX "" OUTPUT_NAME "x3GPS" SUFFIX ".asi"
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
