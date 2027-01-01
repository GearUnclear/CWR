# TRIDENT_DATA_DIR may be empty: a suite whose tests all pin a data_dir runs without it.
foreach(_var TRIDENT_TEST_PATH TRIDENT_GAME_DIR TRIDENT_DATA_DIR TRIDENT_EXECUTABLES)
    if(NOT DEFINED ${_var})
        message(FATAL_ERROR "${_var} is required")
    endif()
endforeach()

include("${CMAKE_CURRENT_LIST_DIR}/TridentSuites.cmake")

# Name the missing data and skip, instead of reporting a spawn failure per test.
# tri resolves a pinned data_dir against its working directory, which CTest sets
# to the source root. TridentCTest.cmake matches the TRIDENT_SUITE_SKIPPED text.
trident_scan_suite("${TRIDENT_TEST_PATH}" _count _needed _unpinned)
set(_missing "")
foreach(_pin IN LISTS _needed)
    get_filename_component(_pin_dir "${_pin}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
    if(NOT IS_DIRECTORY "${_pin_dir}")
        list(APPEND _missing "${_pin}")
    endif()
endforeach()
if(_unpinned)
    if(TRIDENT_DATA_DIR STREQUAL "")
        list(APPEND _missing "a default data dir (OFPR_TEST_DATA_DIR, UD_DATA_DIR or packages/RemasterUD)")
    elseif(NOT IS_DIRECTORY "${TRIDENT_DATA_DIR}")
        list(APPEND _missing "${TRIDENT_DATA_DIR}")
    endif()
endif()
if(_missing)
    string(REPLACE ";" ", " _missing "${_missing}")
    message(STATUS "TRIDENT_SUITE_SKIPPED: ${TRIDENT_TEST_PATH} needs game data that was not found: ${_missing}")
    return()
endif()

trident_find_tri(_tri ${TRIDENT_EXECUTABLES})

set(_data_args)
if(NOT TRIDENT_DATA_DIR STREQUAL "")
    set(_data_args --data-dir "${TRIDENT_DATA_DIR}")
endif()

execute_process(
    COMMAND
        "${_tri}" test "${TRIDENT_TEST_PATH}"
        -j3
        --game-dir "${TRIDENT_GAME_DIR}"
        ${_data_args}
    RESULT_VARIABLE _result
)

if(NOT _result EQUAL 0)
    message(FATAL_ERROR "Trident integration CTest failed: ${TRIDENT_TEST_PATH}")
endif()
