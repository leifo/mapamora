cmake_minimum_required(VERSION 3.22)
project(Mapamora VERSION 0.8.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
include(CTest)
option(MAPAMORA_DEPLOY_WINDOWS "Copy the Qt runtime next to the development executable" ON)
# For a standard Qt installer layout, the regular Windows preset is enough.
# Explicit kit choices from CMakeUserPresets.json or the environment take priority.
if(WIN32 AND MSVC AND NOT Qt6_DIR AND NOT Qt6_ROOT AND NOT CMAKE_PREFIX_PATH
        AND NOT DEFINED ENV{Qt6_ROOT} AND NOT DEFINED ENV{Qt6_DIR}
        AND NOT DEFINED ENV{CMAKE_PREFIX_PATH})
    file(GLOB kits LIST_DIRECTORIES true "C:/Qt/6.*/msvc2022_64" "C:/Qt/6.*/6.*/msvc2022_64")
    list(SORT kits COMPARE NATURAL ORDER DESCENDING)
    foreach(kit IN LISTS kits)
        if(EXISTS "${kit}/lib/cmake/Qt6/Qt6Config.cmake" AND EXISTS "${kit}/bin/Qt6Widgets.dll")
            set(Qt6_ROOT "${kit}")
            message(STATUS "Using Qt from ${kit}")
            break()
        endif()
    endforeach()
endif()
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets)
if(WIN32)
    include(cmake/WindowsQtKit.cmake)
    mapamora_check_windows_qt()
endif()

function(mapamora_warnings name)
    if(MSVC)
        target_compile_options(${name} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive-;/utf-8;/Zc:__cplusplus>")
    else()
        target_compile_options(${name} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic>")
    endif()
endfunction()

add_library(mapamora_view STATIC
    src/document.cpp src/document.h
    src/mapview.cpp src/mapview.h
    src/window.cpp src/window.h
    src/symbols.cpp src/symbols.h)
target_include_directories(mapamora_view PUBLIC src)
set(MAPAMORA_BUILD 0)
set(MAPAMORA_COMMIT "")
if("$ENV{GITHUB_RUN_NUMBER}" MATCHES "^[0-9]+$" AND "$ENV{GITHUB_RUN_NUMBER}" LESS 65536)
    set(MAPAMORA_BUILD "$ENV{GITHUB_RUN_NUMBER}")
endif()
if("$ENV{GITHUB_SHA}" MATCHES "^[0-9a-f]+$")
    set(MAPAMORA_COMMIT "$ENV{GITHUB_SHA}")
endif()
string(TIMESTAMP MAPAMORA_DATE "%Y-%m-%d" UTC)
target_compile_definitions(mapamora_view PUBLIC MAPAMORA_VERSION="${PROJECT_VERSION}")
target_compile_definitions(mapamora_view PRIVATE
    MAPAMORA_BUILD="${MAPAMORA_BUILD}"
    MAPAMORA_DATE="${MAPAMORA_DATE}"
    MAPAMORA_COMMIT="${MAPAMORA_COMMIT}")
target_link_libraries(mapamora_view PUBLIC Qt6::Widgets)
mapamora_warnings(mapamora_view)

qt_add_executable(mapamora WIN32 MACOSX_BUNDLE src/main.cpp)
if(WIN32)
    enable_language(RC)
    configure_file(resources/windows.rc.in "${CMAKE_CURRENT_BINARY_DIR}/windows.rc" @ONLY)
    target_sources(mapamora PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/windows.rc")
elseif(APPLE)
    set_source_files_properties(resources/mapamora.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(mapamora PRIVATE resources/mapamora.icns)
    set_target_properties(mapamora PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${PROJECT_SOURCE_DIR}/packaging/Info.plist.in")
endif()
set_target_properties(mapamora PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME "Mapamora"
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.mapamora.viewer"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
target_link_libraries(mapamora PRIVATE mapamora_view)
mapamora_warnings(mapamora)

if(WIN32 AND MAPAMORA_DEPLOY_WINDOWS)
    add_custom_target(mapamora_deploy ALL
        COMMAND "${CMAKE_COMMAND}"
            "-DQT_BIN=${MAPAMORA_QT_BIN}"
            "-DVIEWER=$<TARGET_FILE:mapamora>"
            "-DDEPLOY_CONFIG=$<CONFIG>"
            -P "${PROJECT_SOURCE_DIR}/cmake/DeployWindows.cmake"
        DEPENDS mapamora
        VERBATIM USES_TERMINAL
        COMMENT "Deploying Qt for local development")
endif()

if(BUILD_TESTING)
    add_executable(mapamora_tests tests/smoke.cpp)
    target_link_libraries(mapamora_tests PRIVATE mapamora_view)
    mapamora_warnings(mapamora_tests)
    if(TARGET mapamora_deploy)
        add_dependencies(mapamora_tests mapamora_deploy)
    endif()
    add_test(NAME viewer COMMAND mapamora_tests "${PROJECT_SOURCE_DIR}/samples/Ideen.mm")
    # Prefer the offscreen platform, except on Windows where windeployqt installs qwindows.
    if(NOT WIN32)
        set_tests_properties(viewer PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()

    set_tests_properties(viewer PROPERTIES TIMEOUT 90)
    if(WIN32 AND MAPAMORA_DEPLOY_WINDOWS AND CMAKE_BUILD_TYPE STREQUAL "Release"
       AND EXISTS "${MAPAMORA_QT_BIN}/../plugins/platforms/qoffscreen.dll")
        add_custom_command(TARGET mapamora_tests POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${MAPAMORA_QT_BIN}/../plugins/platforms/qoffscreen.dll"
                "$<TARGET_FILE_DIR:mapamora_tests>/plugins/platforms/qoffscreen.dll"
            VERBATIM)
        set_tests_properties(viewer PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()
endif()

option(MAPAMORA_PACKAGE "Install a self-contained macOS or Linux build" OFF)
if(MAPAMORA_PACKAGE AND (APPLE OR CMAKE_SYSTEM_NAME STREQUAL "Linux"))
    include(GNUInstallDirs)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        install(PROGRAMS packaging/Mapamora.sh DESTINATION . RENAME Mapamora)
        install(FILES resources/mapamora-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME mapamora.png)
        # Include the headless platform plugin for the clean-environment smoke test.
        install(FILES "${Qt6_DIR}/../../../plugins/platforms/libqoffscreen.so" DESTINATION plugins/platforms)
        set_target_properties(mapamora PROPERTIES INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
    endif()
    install(TARGETS mapamora BUNDLE DESTINATION . RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES README.md DESTINATION .)
    install(FILES samples/Ideen.mm DESTINATION samples)
    install(DIRECTORY third-party/qt/ DESTINATION Qt-notices)
    qt_generate_deploy_app_script(TARGET mapamora OUTPUT_SCRIPT deploy_script)
    install(SCRIPT "${deploy_script}")
endif()
