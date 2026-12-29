# Invoked with -P by the normal Windows build; no global PATH changes.
cmake_minimum_required(VERSION 3.22)
foreach(var IN ITEMS QT_BIN VIEWER DEPLOY_CONFIG)
    if(NOT DEFINED ${var} OR "${${var}}" STREQUAL "")
        message(FATAL_ERROR "Deployment parameter ${var} missing")
    endif()
endforeach()
if(NOT EXISTS "${VIEWER}" OR NOT EXISTS "${QT_BIN}/windeployqt.exe")
    message(FATAL_ERROR "Viewer or matching windeployqt.exe missing")
endif()
get_filename_component(output "${VIEWER}" DIRECTORY)
if(DEPLOY_CONFIG STREQUAL "Debug")
    set(mode --debug)
    set(suffix d)
else()
    set(mode --release)
    set(suffix "")
endif()
# Prepend at execution time, not configure time. This also selects the matching
# qmake. The actual deployment tool path is always explicit.
set(ENV{PATH} "${QT_BIN};$ENV{PATH}")
execute_process(COMMAND "${QT_BIN}/windeployqt.exe" ${mode}
    --no-compiler-runtime --no-translations
    --plugindir "${output}/plugins" "${VIEWER}"
    WORKING_DIRECTORY "${output}" RESULT_VARIABLE rc)
if(NOT rc STREQUAL "0")
    message(FATAL_ERROR "windeployqt failed (${rc}); see above. Close Mapamora and retry the build.")
endif()
# A successful exit alone is not sufficient evidence for these key files.
foreach(required IN ITEMS "Qt6Core${suffix}.dll" "Qt6Gui${suffix}.dll"
    "Qt6Widgets${suffix}.dll"
    "plugins/platforms/qwindows${suffix}.dll")
    if(NOT EXISTS "${output}/${required}")
        message(FATAL_ERROR "Qt deployment incomplete: missing ${output}/${required}")
    endif()
endforeach()
# Force local Qt plugin resolution instead of falling back to the SDK.
file(WRITE "${output}/qt.conf" "[Paths]\nPrefix=.\nPlugins=plugins\n")
message(STATUS "Mapamora runtime deployed (${DEPLOY_CONFIG}): ${VIEWER}")
