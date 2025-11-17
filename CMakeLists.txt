cmake_minimum_required(VERSION 3.10)
project(gst-dolby-parse VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required packages
find_package(PkgConfig REQUIRED)
pkg_check_modules(GST REQUIRED gstreamer-1.0>=1.16)
pkg_check_modules(GST_BASE REQUIRED gstreamer-base-1.0>=1.16)
pkg_check_modules(GST_PBUTILS REQUIRED gstreamer-pbutils-1.0>=1.16)

# Include directories - now pointing to libFramer subdirectory
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/libFramer/include)
include_directories(${GST_INCLUDE_DIRS})
include_directories(${GST_BASE_INCLUDE_DIRS})
include_directories(${GST_PBUTILS_INCLUDE_DIRS})

# libFramer sources (third-party code in libFramer/ subdirectory)
set(LIBFRAMER_SOURCES
    libFramer/src/libFramer/AC3Framer.cpp
    libFramer/src/libFramer/AC4Framer.cpp
    libFramer/src/libFramer/AdtsFramer.cpp
    libFramer/src/libFramer/LatmFramer.cpp
    libFramer/src/libFramer/LoasFramer.cpp
    libFramer/src/libFramer/MATFramer.cpp
    libFramer/src/libFramer/PcmFramer.cpp
    libFramer/src/libFramer/TransferFramer.cpp
    libFramer/src/libFramer/FramerFactory.cpp
    libFramer/src/libFramer/ParsingHelpers.cpp
)

# Plugin sources (our code)
set(PLUGIN_SOURCES
    src/gstdolbyparse.cpp
)

# Create the plugin library
add_library(gstdolbyparse SHARED
    ${PLUGIN_SOURCES}
    ${LIBFRAMER_SOURCES}
)

# Link libraries
target_link_libraries(gstdolbyparse
    ${GST_LIBRARIES}
    ${GST_BASE_LIBRARIES}
    ${GST_PBUTILS_LIBRARIES}
)

# Compiler flags
target_compile_definitions(gstdolbyparse PRIVATE
    -DHAVE_CONFIG_H
    -DGST_USE_UNSTABLE_API
)

target_compile_options(gstdolbyparse PRIVATE
    ${GST_CFLAGS}
    ${GST_BASE_CFLAGS}
    ${GST_PBUTILS_CFLAGS}
)

# Install the plugin
install(TARGETS gstdolbyparse
    LIBRARY DESTINATION lib/gstreamer-1.0
)

# Generate config.h
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/config.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/config.h
)
