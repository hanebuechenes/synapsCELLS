cmake_minimum_required(VERSION 3.20)
project(synapsCELLS LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(SDL2 REQUIRED)
find_package(OpenGL REQUIRED)

add_executable(synapsCELLS
    src/platform/linux_sdl_main.cpp
)

target_include_directories(synapsCELLS PRIVATE
    src
    ${SDL2_INCLUDE_DIRS}
)

target_link_libraries(synapsCELLS PRIVATE
    ${SDL2_LIBRARIES}
    OpenGL::GL
    m
)

if(MSVC)
    target_compile_options(synapsCELLS PRIVATE /W4)
else()
    target_compile_options(synapsCELLS PRIVATE -O2 -Wall -Wextra -Wpedantic)
endif()
