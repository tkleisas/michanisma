# Resolve the public version from the nearest v* git tag. VERSION is only a
# fallback for source tarballs without git metadata. Included by both the
# host/VST3 CMake project and the Android externalNativeBuild project.

get_filename_component(MICH_PROJECT_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(MICH_VERSION_SCRIPT "${MICH_PROJECT_ROOT}/scripts/version.sh")
find_program(BASH_PROGRAM bash)
set(MICH_VERSION_FULL "")
set(MICH_VERSION_NUMERIC "")

if(BASH_PROGRAM)
    execute_process(
        COMMAND ${BASH_PROGRAM} ${MICH_VERSION_SCRIPT} --full
        OUTPUT_VARIABLE MICH_VERSION_FULL
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    execute_process(
        COMMAND ${BASH_PROGRAM} ${MICH_VERSION_SCRIPT} --numeric
        OUTPUT_VARIABLE MICH_VERSION_NUMERIC
        OUTPUT_STRIP_TRAILING_WHITESPACE)
endif()

if(NOT MICH_VERSION_NUMERIC MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    file(READ ${MICH_PROJECT_ROOT}/VERSION MICH_VERSION_NUMERIC)
    string(STRIP "${MICH_VERSION_NUMERIC}" MICH_VERSION_NUMERIC)
endif()
if(NOT MICH_VERSION_FULL)
    set(MICH_VERSION_FULL ${MICH_VERSION_NUMERIC})
endif()

set(MICH_GENERATED_DIR ${CMAKE_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${MICH_GENERATED_DIR}/mich)
if(BASH_PROGRAM)
    execute_process(COMMAND ${BASH_PROGRAM} ${MICH_VERSION_SCRIPT}
        --header ${MICH_GENERATED_DIR}/mich/version.hpp)
endif()
if(NOT EXISTS ${MICH_GENERATED_DIR}/mich/version.hpp)
    file(WRITE ${MICH_GENERATED_DIR}/mich/version.hpp
        "#pragma once\n#define MICH_VERSION \"${MICH_VERSION_NUMERIC}\"\n#define MICH_VERSION_FULL \"${MICH_VERSION_FULL}\"\n")
endif()

message(STATUS "Michanisma version ${MICH_VERSION_FULL} (numeric ${MICH_VERSION_NUMERIC})")
