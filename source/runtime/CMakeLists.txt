# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      CMakeLists.txt
#       Purpose :   The PC version : source/shared/runtime, with SDL 3.
#       Date :      11th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       A file in source/ here is used instead of the one with its name there, or as well.
#
cmake_minimum_required(VERSION 3.13)
project(runtime C CXX)
set(WINDOW_TITLE "PICO-8")
if (NOT EXISTS ${ROOTDIR}/shared/environment/parts.cmake)
    execute_process(COMMAND git submodule update --init source/shared WORKING_DIRECTORY ${ROOTDIR}/..)
endif()
include(${ROOTDIR}/shared/runtime/runtime.cmake)
#
#       Lua is C++, as its numbers are a class. It is by others, so its warnings aren't ours.
#
file(GLOB lua_sources "${LIBDIR}/lua/src/*.cpp")
set_source_files_properties(${lua_sources} PROPERTIES COMPILE_OPTIONS "-w")
set_property(TARGET shared PROPERTY CXX_STANDARD 17)
find_package(Threads REQUIRED)
target_link_libraries(shared PUBLIC Threads::Threads)
