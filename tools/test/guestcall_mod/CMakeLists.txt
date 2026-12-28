cmake_minimum_required(VERSION 3.20)
project(GuestCallTest LANGUAGES C)
set(MODERNGEKKO_SOURCE_DIR "" CACHE PATH "ModernGekko source directory")
if(NOT IS_DIRECTORY "${MODERNGEKKO_SOURCE_DIR}/include/moderngekko")
    message(FATAL_ERROR "Set MODERNGEKKO_SOURCE_DIR to the ModernGekko checkout")
endif()
add_library(mod SHARED mod.c)
target_include_directories(mod PRIVATE "${MODERNGEKKO_SOURCE_DIR}/include"
                           "${CMAKE_CURRENT_SOURCE_DIR}/../../../mods/sdk")
if(NOT WIN32)
    target_link_libraries(mod PRIVATE m)
endif()
set_target_properties(mod PROPERTIES PREFIX "" OUTPUT_NAME "mod"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/guestcall_test.mgm"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/guestcall_test.mgm")
