cmake_minimum_required(VERSION 3.24)
project(x3gps VERSION 0.5.0 LANGUAGES CXX) # the release workflow checks a release branch against this

add_library(x3gps SHARED src/x3gps.cpp src/menu.cpp src/voice.cpp src/x3gps.rc)
set(voices ${CMAKE_SOURCE_DIR}/assets/calm.voice ${CMAKE_SOURCE_DIR}/assets/dry.voice ${CMAKE_SOURCE_DIR}/assets/vice.voice)
set_source_files_properties(src/x3gps.rc PROPERTIES OBJECT_DEPENDS "${voices}")
target_include_directories(x3gps PRIVATE vendor)
target_compile_features(x3gps PRIVATE cxx_std_20)
target_compile_options(x3gps PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /utf-8>)
target_compile_definitions(x3gps PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE X3GPS_VERSION="${PROJECT_VERSION}")
target_link_libraries(x3gps PRIVATE psapi user32 gdi32 gdiplus winmm)
# Static runtime: the DLL is dropped into larp's mods folder on its own.
set_target_properties(x3gps PROPERTIES PREFIX "" OUTPUT_NAME "x3GPS" SUFFIX ".dll"
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The arrows' line geometry, checked without the game: ctest -C Release in the build folder.
enable_testing()
add_executable(arrows_test tests/arrows_test.cpp)
target_include_directories(arrows_test PRIVATE src vendor)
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

# The voices' clips, as the DLL carries them. "voice_test play" also says a few aloud.
add_executable(voice_test tests/voice_test.cpp src/voice.cpp src/x3gps.rc)
target_include_directories(voice_test PRIVATE src)
target_compile_features(voice_test PRIVATE cxx_std_20)
target_compile_options(voice_test PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /utf-8>)
target_compile_definitions(voice_test PRIVATE UNICODE _UNICODE)
target_link_libraries(voice_test PRIVATE winmm)
add_test(NAME voice COMMAND voice_test)

# Finding a converted, larger title, tried on a program that is that large itself.
add_executable(title_test tests/title_test.cpp)
target_include_directories(title_test PRIVATE vendor)
target_compile_features(title_test PRIVATE cxx_std_20)
target_compile_options(title_test PRIVATE /W4 /permissive- /utf-8)
target_link_libraries(title_test PRIVATE psapi)
add_test(NAME title COMMAND title_test)

# Moving and resizing the minimap, on made-up HUD objects.
add_executable(minimap_test tests/minimap_test.cpp)
target_include_directories(minimap_test PRIVATE src vendor)
target_compile_features(minimap_test PRIVATE cxx_std_20)
target_compile_options(minimap_test PRIVATE /W4 /permissive- /utf-8 /wd4505)
target_link_libraries(minimap_test PRIVATE psapi)
add_test(NAME minimap COMMAND minimap_test)
