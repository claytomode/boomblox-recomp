cmake_minimum_required(VERSION 3.20)
project(PullbackThrow LANGUAGES C)

# Path to the ModernGekko checkout (for include/moderngekko/mod_abi.h).
set(MODERNGEKKO_SOURCE_DIR "" CACHE PATH "ModernGekko source directory")
if(NOT IS_DIRECTORY "${MODERNGEKKO_SOURCE_DIR}/include/moderngekko")
    message(FATAL_ERROR "Set MODERNGEKKO_SOURCE_DIR to the ModernGekko checkout")
endif()

if(APPLE)
    set(CURSOR_SOURCE cursor_macos.c)
elseif(WIN32)
    set(CURSOR_SOURCE cursor_windows.c)
else()
    set(CURSOR_SOURCE cursor_x11.c) # libX11 is loaded at run time
endif()
add_library(mod SHARED mod.c meter.c label.c bbfont.c ${CURSOR_SOURCE})
target_include_directories(mod PRIVATE "${MODERNGEKKO_SOURCE_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/../sdk")
if(APPLE)
    target_link_libraries(mod PRIVATE "-framework ApplicationServices")
elseif(WIN32)
    target_link_libraries(mod PRIVATE user32)
else()
    target_link_libraries(mod PRIVATE ${CMAKE_DL_LIBS})
    find_path(X11_XLIB_INCLUDE X11/Xlib.h)
    if(X11_XLIB_INCLUDE)
        target_include_directories(mod PRIVATE "${X11_XLIB_INCLUDE}")
    endif()
endif()
# The runner loads <id>.mgm/mod.{dylib,so,dll}.
set_target_properties(mod PROPERTIES
    PREFIX ""
    OUTPUT_NAME "mod"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pullback_throw.mgm"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pullback_throw.mgm"
)
