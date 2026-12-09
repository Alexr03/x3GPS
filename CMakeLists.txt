cmake_minimum_required(VERSION 3.24)
project(x3gps VERSION 0.1.0 LANGUAGES CXX) # the release workflow checks a release branch against this

add_library(x3gps SHARED x3gps.cpp menu.cpp)
target_compile_features(x3gps PRIVATE cxx_std_20)
target_compile_options(x3gps PRIVATE /W4 /permissive- /utf-8)
target_compile_definitions(x3gps PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE X3GPS_VERSION="${PROJECT_VERSION}")
target_link_libraries(x3gps PRIVATE psapi user32 gdi32)
# Static runtime: the DLL is dropped into larp's mods folder on its own.
set_target_properties(x3gps PROPERTIES PREFIX "" OUTPUT_NAME "x3GPS" SUFFIX ".dll"
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
