# Builds the example plugin on its own, without the router or its Qt, Boost and
# libconfig dependencies. The router's own build does not use this file.
cmake_minimum_required(VERSION 3.24)

project(example-plugin
    VERSION 0.1.0
    LANGUAGES CXX
)

# Keep these in sync with the router: plugins exchange C++ objects with it.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Only needed when this directory is copied out of the router repository.
set(MEGA_OSC_ROUTER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." CACHE PATH
    "Path to the MEGA-OSC-router sources"
)
if(NOT EXISTS "${MEGA_OSC_ROUTER_DIR}/src/plugins/IPlugin.hpp")
    message(FATAL_ERROR
        "IPlugin.hpp not found in ${MEGA_OSC_ROUTER_DIR}/src/plugins. "
        "Set MEGA_OSC_ROUTER_DIR to the MEGA-OSC-router sources."
    )
endif()

set(CPM_DOWNLOAD_VERSION 0.40.2)
set(CPM_DOWNLOAD_LOCATION
    "${CMAKE_BINARY_DIR}/cmake/CPM_${CPM_DOWNLOAD_VERSION}.cmake"
)
if(NOT EXISTS "${CPM_DOWNLOAD_LOCATION}")
    file(DOWNLOAD
        "https://github.com/cpm-cmake/CPM.cmake/releases/download/v${CPM_DOWNLOAD_VERSION}/CPM.cmake"
        "${CPM_DOWNLOAD_LOCATION}"
        TLS_VERIFY ON
        STATUS CPM_DOWNLOAD_STATUS
    )
    list(GET CPM_DOWNLOAD_STATUS 0 CPM_DOWNLOAD_RESULT)
    if(NOT CPM_DOWNLOAD_RESULT EQUAL 0)
        list(GET CPM_DOWNLOAD_STATUS 1 CPM_DOWNLOAD_ERROR)
        message(FATAL_ERROR "Could not download CPM.cmake: ${CPM_DOWNLOAD_ERROR}")
    endif()
endif()
include("${CPM_DOWNLOAD_LOCATION}")

CPMAddPackage(
    NAME oscpp
    GITHUB_REPOSITORY kaoskorobase/oscpp
    GIT_TAG 1.0.0
    EXCLUDE_FROM_ALL YES # do not install its headers along with the plugin
)

add_library(example-plugin MODULE ExamplePlugin.cpp)
target_include_directories(example-plugin PRIVATE
    "${MEGA_OSC_ROUTER_DIR}/src/plugins"
)
target_link_libraries(example-plugin PRIVATE oscpp::oscpp)

# The router looks for the platform's shared library extension, which differs
# from the default MODULE suffix on macOS.
set_target_properties(example-plugin PROPERTIES
    PREFIX ""
    SUFFIX "${CMAKE_SHARED_LIBRARY_SUFFIX}"
    CXX_VISIBILITY_PRESET hidden
)

include(GNUInstallDirs)
install(TARGETS example-plugin
    LIBRARY DESTINATION "${CMAKE_INSTALL_BINDIR}/plugins"
)
