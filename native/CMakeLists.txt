cmake_minimum_required(VERSION 3.16)
project(Shellstrike LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE Release)

list(PREPEND CMAKE_PREFIX_PATH "${CMAKE_CURRENT_SOURCE_DIR}/vendor/sdl3")
find_package(SDL3 REQUIRED CONFIG)
find_library(OPENGL_LIBRARY OpenGL REQUIRED)

add_executable(Shellstrike src/main.c)
target_include_directories(Shellstrike PRIVATE src)
target_link_libraries(Shellstrike PRIVATE SDL3::SDL3 ${OPENGL_LIBRARY})

set_target_properties(Shellstrike PROPERTIES
    BUILD_RPATH "@loader_path/../Frameworks"
    INSTALL_RPATH "@loader_path/../Frameworks"
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_NAME "Shellstrike"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.kanzlerphilippe.shellstrike"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "0.2.0"
    MACOSX_BUNDLE_VERSION "2"
)
