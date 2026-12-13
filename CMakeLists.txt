cmake_minimum_required(VERSION 3.18)
project(gm_toggle LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

file(GLOB SRCS ${CMAKE_SOURCE_DIR}/*.cpp)
set_source_files_properties(${CMAKE_SOURCE_DIR}/And64InlineHook.cpp PROPERTIES COMPILE_FLAGS "-w -std=gnu++14")

add_library(gm_toggle SHARED ${SRCS})
target_link_libraries(gm_toggle log dl)
