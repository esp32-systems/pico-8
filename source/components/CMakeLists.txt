# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      CMakeLists.txt
#       Purpose :   The library, as an ESP-IDF component. Its parts are in parts.cmake.
#       Date :      11th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
set(LIBDIR ${CMAKE_CURRENT_LIST_DIR})
if (NOT EXISTS ${LIBDIR}/../shared/environment/library.cmake)
    execute_process(COMMAND git submodule update --init source/shared WORKING_DIRECTORY ${LIBDIR}/../..)
endif()
include(${LIBDIR}/../shared/environment/library.cmake)
if (CMAKE_BUILD_EARLY_EXPANSION)
    return()                                                                        # (ESP-IDF was only asking what it needs.)
endif()
#
#       Lua is C++, as its numbers are a class. ESP-IDF has no exceptions, so it uses longjmp for its errors.
#
file(GLOB lua_sources ${CMAKE_CURRENT_LIST_DIR}/lua/src/*.cpp)
file(GLOB p8_sources ${CMAKE_CURRENT_LIST_DIR}/p8/src/*.cpp)
set_source_files_properties(${lua_sources} ${p8_sources} PROPERTIES COMPILE_OPTIONS "-std=gnu++17;-O2;-w;-DLUA_USE_LONGJMP")
set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/lua/src/lvm.cpp PROPERTIES COMPILE_OPTIONS "-std=gnu++17;-O3;-fno-gcse;-fno-crossjumping;-w;-DLUA_USE_LONGJMP")
target_include_directories(${COMPONENT_LIB} PRIVATE p8/src)
