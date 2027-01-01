# Fails when `tri test --list` finds a test outside the suites registered with
# CTest, or finds none in a registered suite. Launches no game.
foreach(_var TRIDENT_INTEGRATION_DIR TRIDENT_SUITES TRIDENT_GAME_DIR TRIDENT_OUTPUT_DIR TRIDENT_EXECUTABLES)
    if(NOT DEFINED ${_var})
        message(FATAL_ERROR "${_var} is required")
    endif()
endforeach()

include("${CMAKE_CURRENT_LIST_DIR}/TridentSuites.cmake")
trident_find_tri(_tri ${TRIDENT_EXECUTABLES})

execute_process(
    COMMAND
        "${_tri}" test "${TRIDENT_INTEGRATION_DIR}"
        --list
        --game-dir "${TRIDENT_GAME_DIR}"
        --output-dir "${TRIDENT_OUTPUT_DIR}"
    OUTPUT_VARIABLE _output
    RESULT_VARIABLE _result
)
if(NOT _result EQUAL 0)
    message(FATAL_ERROR "tri test --list failed (${_result}):\n${_output}")
endif()

# tri logs to stdout too. Log lines contain spaces, test names do not. Square
# brackets (ANSI colours) would stop CMake from splitting the list.
string(REGEX REPLACE "[][\r]" "" _output "${_output}")
string(REPLACE ";" " " _output "${_output}")
string(REPLACE "\n" ";" _lines "${_output}")

set(_total 0)
set(_listed "")
set(_unregistered "")
foreach(_line IN LISTS _lines)
    if(_line STREQUAL "" OR _line MATCHES "[ \t]")
        continue()
    endif()
    math(EXPR _total "${_total} + 1")
    string(REGEX REPLACE "/.*$" "" _suite "${_line}")
    if(_line MATCHES "/" AND _suite IN_LIST TRIDENT_SUITES)
        list(APPEND _listed "${_suite}")
    else()
        list(APPEND _unregistered "${_line}")
    endif()
endforeach()

set(_empty ${TRIDENT_SUITES})
if(_listed)
    list(REMOVE_ITEM _empty ${_listed})
endif()

if(_unregistered)
    string(REPLACE ";" "\n  " _unregistered "${_unregistered}")
    message(SEND_ERROR "No CTest suite runs these tests (re-run CMake if the folder is new):\n  ${_unregistered}")
endif()
if(_empty)
    string(REPLACE ";" ", " _empty "${_empty}")
    message(SEND_ERROR "tri lists no tests for these registered suites: ${_empty}")
endif()
if(NOT _unregistered AND NOT _empty)
    message(STATUS "All ${_total} tests that tri lists belong to a registered suite")
endif()
