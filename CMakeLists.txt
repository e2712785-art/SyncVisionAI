cmake_minimum_required(VERSION 3.21)

# Project name matches the mod id's readable form.
project(SyncVisionAI VERSION 1.0.0)

# ---------------------------------------------------------------------------
# Geode SDK
# ---------------------------------------------------------------------------
# This expects the GEODE_SDK environment variable to point at a checkout of
# https://github.com/geode-sdk/geode (set up via the `geode` CLI, e.g.
# `geode sdk install` / `geode sdk get-version`). CLion / VS users who used
# `geode new` to scaffold normally already have this configured.
if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR
        "GEODE_SDK environment variable is not defined. Install the Geode CLI "
        "(https://docs.geode-sdk.org/getting-started/install) and run "
        "`geode sdk install`, or set GEODE_SDK to your local Geode SDK path."
    )
else()
    message(STATUS "Found Geode SDK: $ENV{GEODE_SDK}")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

# ---------------------------------------------------------------------------
# Sources
# ---------------------------------------------------------------------------
file(GLOB_RECURSE SYNCVISION_SOURCES
    CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
)

add_library(${PROJECT_NAME} SHARED ${SYNCVISION_SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# C++20 is what Geode itself targets; keep parity so STL types match across
# the mod/loader ABI boundary.
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_20)

if (MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /EHsc /W3)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

setup_geode_mod(${PROJECT_NAME})
