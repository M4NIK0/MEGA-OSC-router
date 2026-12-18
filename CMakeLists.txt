cmake_minimum_required(VERSION 3.24)

project(mega-osc-router
    VERSION 0.1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# CPM is downloaded into the build tree so the repository stays self-contained
# without committing a copy of the dependency manager.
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

# EXCLUDE_FROM_ALL keeps the headers and libraries of these dependencies out of
# the install tree, and so out of the packages.
CPMAddPackage(
    NAME oscpp
    GITHUB_REPOSITORY kaoskorobase/oscpp
    GIT_TAG 1.0.0
    EXCLUDE_FROM_ALL YES
)

CPMAddPackage(
    NAME libconfig
    GIT_REPOSITORY https://github.com/hyperrealm/libconfig.git
    GIT_TAG v1.8.3
    EXCLUDE_FROM_ALL YES
    OPTIONS
        "BUILD_SHARED_LIBS OFF"
        "BUILD_EXAMPLES OFF"
        "BUILD_TESTS OFF"
)

# libconfig names its target differently with MSVC.
if(TARGET libconfig++)
    set(LIBCONFIG_TARGET libconfig++)
else()
    set(LIBCONFIG_TARGET config++)
endif()

find_package(Threads REQUIRED)
find_package(Qt6 6.5 CONFIG REQUIRED COMPONENTS Widgets)

# Unlike add_executable, this lets the deployment script find the Qt plugins.
qt_add_executable(mega-osc-router
        src/main.cpp
        src/Config/RouterConfig.cpp
        src/Config/RouterConfig.hpp
        src/plugins/IPlugin.hpp
        src/plugins/PluginManager.cpp
        src/plugins/PluginManager.hpp
        src/plugins/SharedLibrary.cpp
        src/plugins/SharedLibrary.hpp
        src/OSC/Server.cpp
        src/OSC/Server.hpp
        src/Processes/Thread.cpp
        src/Processes/Thread.hpp
        src/Processes/ICallback.hpp
        src/Router/Router.cpp
        src/Router/Router.hpp
        src/UI/MainWindow.cpp
        src/UI/MainWindow.hpp
        src/UI/ParametersPage.cpp
        src/UI/ParametersPage.hpp
        src/UI/PluginsPage.cpp
        src/UI/PluginsPage.hpp
        src/UI/RoutingPage.cpp
        src/UI/RoutingPage.hpp
        src/UI/Theme.cpp
        src/UI/Theme.hpp
        src/VRChat/AvatarConfig.cpp
        src/VRChat/AvatarConfig.hpp
        src/VRChat/VRChatMonitor.cpp
        src/VRChat/VRChatMonitor.hpp
)

target_link_libraries(mega-osc-router PRIVATE
    Qt6::Widgets
    oscpp::oscpp
    ${LIBCONFIG_TARGET}
    Threads::Threads
    ${CMAKE_DL_LIBS}
)

if(WIN32)
    target_link_libraries(mega-osc-router PRIVATE ws2_32)
    target_link_libraries(mega-osc-router PRIVATE winmm)
    target_compile_definitions(mega-osc-router PRIVATE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
    )
endif()

set_target_properties(mega-osc-router PROPERTIES
    OUTPUT_NAME "mega-osc-router"
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
)

include(GNUInstallDirs)

# Makes the installed router use the Qt libraries packaged with it. Windows does
# not need this, and macdeployqt takes care of it on macOS.
if(UNIX AND NOT APPLE)
    set_target_properties(mega-osc-router PROPERTIES
        INSTALL_RPATH "$ORIGIN/../lib"
    )
endif()

# The router looks for "plugins" and "config.cfg" next to its executable, or
# next to the application bundle on macOS.
if(APPLE)
    set(MEGA_OSC_DATA_DIR "$<TARGET_BUNDLE_DIR:mega-osc-router>/..")
    set(MEGA_OSC_INSTALL_DATA_DIR ".")
else()
    set(MEGA_OSC_DATA_DIR "$<TARGET_FILE_DIR:mega-osc-router>")
    set(MEGA_OSC_INSTALL_DATA_DIR "${CMAKE_INSTALL_BINDIR}")
endif()

install(TARGETS mega-osc-router
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    BUNDLE DESTINATION .
)
install(FILES config.cfg.example
    DESTINATION "${MEGA_OSC_INSTALL_DATA_DIR}"
    RENAME config.cfg
)

# Builds <name> as a shared library in the "plugins" directory from which the
# router loads it at startup.
function(mega_osc_add_plugin name)
    add_library(${name} MODULE ${ARGN})
    target_include_directories(${name} PRIVATE
        "${PROJECT_SOURCE_DIR}/src/plugins"
    )
    target_link_libraries(${name} PRIVATE oscpp::oscpp)
    set_target_properties(${name} PROPERTIES
        PREFIX ""
        SUFFIX "${CMAKE_SHARED_LIBRARY_SUFFIX}"
        CXX_VISIBILITY_PRESET hidden
        LIBRARY_OUTPUT_DIRECTORY "${MEGA_OSC_DATA_DIR}/plugins"
    )
    install(TARGETS ${name}
        LIBRARY DESTINATION "${MEGA_OSC_INSTALL_DATA_DIR}/plugins"
    )
endfunction()

mega_osc_add_plugin(example-plugin plugins/example/ExamplePlugin.cpp)

# Qt 6.5+ generates a deployment script that copies Qt and plugin libraries
# into the install tree. CPack then packages the complete runnable tree.
if(COMMAND qt_generate_deploy_app_script)
    qt_generate_deploy_app_script(
        TARGET mega-osc-router
        OUTPUT_SCRIPT QT_DEPLOY_SCRIPT
        NO_TRANSLATIONS
    )
    install(SCRIPT "${QT_DEPLOY_SCRIPT}")
endif()

# Copying Qt into the bundle invalidates its signature, without which Apple
# Silicon refuses to run it. "-" is an ad hoc signature: it needs no certificate.
if(APPLE)
    install(CODE [[
        execute_process(
            COMMAND codesign --force --deep --sign -
                "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/mega-osc-router.app"
            COMMAND_ERROR_IS_FATAL ANY
        )
    ]])
endif()

set(CPACK_PACKAGE_NAME "mega-osc-router")
set(CPACK_PACKAGE_VENDOR "M4NIK0")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "MEGA OSC router")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_CONTACT "M4NIK0")
set(CPACK_GENERATOR "TGZ;ZIP")
include(CPack)
