cmake_minimum_required(VERSION 3.20)
project(PullbackThrow LANGUAGES C)

# Path to the ModernGekko checkout (for include/moderngekko/mod_abi.h).
set(MODERNGEKKO_SOURCE_DIR "" CACHE PATH "ModernGekko source directory")
if(NOT IS_DIRECTORY "${MODERNGEKKO_SOURCE_DIR}/include/moderngekko")
    message(FATAL_ERROR "Set MODERNGEKKO_SOURCE_DIR to the ModernGekko checkout")
endif()

add_library(mod SHARED mod.c meter.c label.c bbfont.c)
target_include_directories(mod PRIVATE "${MODERNGEKKO_SOURCE_DIR}/include")
if(APPLE)
    target_link_libraries(mod PRIVATE "-framework ApplicationServices")
endif()
# The runner loads <id>.mgm/mod.{dylib,so,dll}.
set_target_properties(mod PROPERTIES
    PREFIX ""
    OUTPUT_NAME "mod"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pullback_throw.mgm"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pullback_throw.mgm"
)
