include_guard(GLOBAL)

set(OFPR_TEST_DATA_DIR "" CACHE PATH
    "Game data dir for the external-data unit tests and the unpinned Trident tests. Empty: the UD_DATA_DIR environment variable, then packages/RemasterUD")

# Resolve the game data dir the tests read. The order follows
# Get-UDDefaultDataDir (tools/runtime/UDDataDir.psm1):
#   1. the OFPR_TEST_DATA_DIR cache variable
#   2. the UD_DATA_DIR environment variable, read at configure time
#   3. packages/RemasterUD, the junction to a setup-prepared Remaster shadow
#      (guerrilla-mode/FRESH-INSTALL.md, "Development tests")
# An explicit setting that is not a directory is an error, never a fall-through.
# The junction only counts when it holds the Remaster's dtaExt folder.
#
# <found_var> is TRUE or FALSE. <dir_var> is always set: with no data it names
# the junction path that was looked for.
function(ofpr_resolve_test_data_dir dir_var found_var)
    set(_dir "${CMAKE_SOURCE_DIR}/packages/RemasterUD")
    set(_found FALSE)

    if(NOT "${OFPR_TEST_DATA_DIR}" STREQUAL "")
        set(_setting "OFPR_TEST_DATA_DIR")
        set(_explicit "${OFPR_TEST_DATA_DIR}")
    elseif(NOT "$ENV{UD_DATA_DIR}" STREQUAL "")
        set(_setting "UD_DATA_DIR")
        set(_explicit "$ENV{UD_DATA_DIR}")
    endif()

    if(DEFINED _explicit)
        file(TO_CMAKE_PATH "${_explicit}" _dir)
        get_filename_component(_dir "${_dir}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
        if(NOT IS_DIRECTORY "${_dir}")
            message(FATAL_ERROR "${_setting} is set but is not a directory: ${_dir}")
        endif()
        set(_found TRUE)
    elseif(IS_DIRECTORY "${_dir}/dtaExt")
        set(_found TRUE)
    endif()

    set(${dir_var} "${_dir}" PARENT_SCOPE)
    set(${found_var} "${_found}" PARENT_SCOPE)
endfunction()
