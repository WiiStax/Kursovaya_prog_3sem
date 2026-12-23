cmake_minimum_required(VERSION 3.16)

set(CMAKE_CXX_COMPILER "C:/winlibs/mingw64/bin/g++.exe")

project(SpaceInvaders LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SFML_DIR
    "${CMAKE_SOURCE_DIR}/dependencies/64/SFML-3.1.0/lib/cmake/SFML"
)

find_package(SFML 3.1 COMPONENTS Graphics Window System REQUIRED)

add_executable(SpaceInvaders
    src/SpaceInvaders.cpp
)

target_link_libraries(SpaceInvaders PRIVATE
    SFML::Graphics
    SFML::Window
    SFML::System
)

set_target_properties(SpaceInvaders PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/exe_dll"
)

add_custom_command(TARGET SpaceInvaders POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/dependencies/64/SFML-3.1.0/bin"
    "${CMAKE_SOURCE_DIR}/exe_dll"
)