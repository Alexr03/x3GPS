cmake_minimum_required(VERSION 3.24)
project(x3gps VERSION 0.3.3 LANGUAGES CXX) # the release workflow checks a release branch against this

add_library(x3gps SHARED src/x3gps.cpp src/menu.cpp)
target_include_directories(x3gps PRIVATE vendor)
target_compile_features(x3gps PRIVATE cxx_std_20)
target_compile_options(x3gps PRIVATE /W4 /permissive- /utf-8)
target_compile_definitions(x3gps PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE X3GPS_VERSION="${PROJECT_VERSION}")
target_link_libraries(x3gps PRIVATE psapi user32 gdi32 gdiplus)
# Static runtime: the DLL is dropped into larp's mods folder on its own.
set_target_properties(x3gps PROPERTIES PREFIX "" OUTPUT_NAME "x3GPS" SUFFIX ".dll"
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The arrows' line geometry, checked without the game: ctest -C Release in the build folder.
enable_testing()
add_executable(arrows_test tests/arrows_test.cpp)
target_include_directories(arrows_test PRIVATE src)
target_compile_features(arrows_test PRIVATE cxx_std_20)
target_compile_options(arrows_test PRIVATE /W4 /permissive- /utf-8 /wd4505) # 4505: the parts of arrows.inc it does not call
target_compile_definitions(arrows_test PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE)
add_test(NAME arrows COMMAND arrows_test)

# The menu, without the game: every option steps within its range. "menu_test <folder>" also draws
# each tab there as x3gps-menu-<tab>.png, for the README.
add_executable(menu_test tests/menu_test.cpp)
target_include_directories(menu_test PRIVATE src vendor)
target_compile_features(menu_test PRIVATE cxx_std_20)
target_compile_options(menu_test PRIVATE /W4 /permissive- /utf-8 /wd4505)
target_compile_definitions(menu_test PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE X3GPS_VERSION="${PROJECT_VERSION}")
target_link_libraries(menu_test PRIVATE user32 gdi32 gdiplus)
add_test(NAME menu COMMAND menu_test)

# Finding a converted, larger title, tried on a program that is that large itself.
add_executable(title_test tests/title_test.cpp)
target_include_directories(title_test PRIVATE vendor)
target_compile_features(title_test PRIVATE cxx_std_20)
target_compile_options(title_test PRIVATE /W4 /permissive- /utf-8)
target_link_libraries(title_test PRIVATE psapi)
add_test(NAME title COMMAND title_test)
