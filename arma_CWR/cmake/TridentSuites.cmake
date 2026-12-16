# Helpers shared by TridentCTest.cmake (configure time) and the two scripts CTest
# runs, RunTridentCTest.cmake and CheckTridentDiscovery.cmake.

# Scan one folder for Trident tests, by the same rules as `tri test` discovery
# (engine/Trident/src/scenarios/integration.rs).
#
#   <count_var>    number of tests found (each phase of a .seq folder counts)
#   <pins_var>     the distinct `data_dir` values the tests pin
#   <unpinned_var> TRUE when at least one test pins none, so it needs --data-dir
function(trident_scan_suite path count_var pins_var unpinned_var)
    file(GLOB_RECURSE _files LIST_DIRECTORIES FALSE RELATIVE "${path}"
        "${path}/*.test.sqf" "${path}/test.toml" "${path}/mission.sqm")

    set(_count 0)
    set(_pins "")
    set(_unpinned FALSE)
    foreach(_file IN LISTS _files)
        get_filename_component(_dir "${_file}" DIRECTORY)
        if(_file MATCHES "\\.test\\.sqf$" AND NOT _dir MATCHES "\\.test(/|$)")
            string(REGEX REPLACE "\\.sqf$" ".toml" _meta "${_file}")
        elseif(_file MATCHES "\\.test/test\\.toml$")
            set(_meta "${_file}")
        elseif(_file MATCHES "\\.test\\.[^/]+/mission\\.sqm$")
            set(_meta "${_dir}/test.toml")
            if(NOT EXISTS "${path}/${_meta}")
                set(_meta "${_dir}.toml")
            endif()
        else()
            continue()
        endif()

        math(EXPR _count "${_count} + 1")
        set(_pin "")
        if(EXISTS "${path}/${_meta}")
            file(STRINGS "${path}/${_meta}" _lines REGEX "^[ \t]*data_dir[ \t]*=")
            if("${_lines}" MATCHES "=[ \t]*[\"']([^\"']+)[\"']")
                set(_pin "${CMAKE_MATCH_1}")
            endif()
        endif()
        if(_pin STREQUAL "")
            set(_unpinned TRUE)
        else()
            list(APPEND _pins "${_pin}")
        endif()
    endforeach()

    list(REMOVE_DUPLICATES _pins)
    list(SORT _pins)
    set(${count_var} "${_count}" PARENT_SCOPE)
    set(${pins_var} "${_pins}" PARENT_SCOPE)
    set(${unpinned_var} "${_unpinned}" PARENT_SCOPE)
endfunction()

# First existing file of the candidate list, or a fatal error naming them all.
function(trident_find_tri tri_var)
    foreach(_candidate IN LISTS ARGN)
        if(EXISTS "${_candidate}")
            set(${tri_var} "${_candidate}" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    string(REPLACE ";" "\n  " _candidates "${ARGN}")
    message(FATAL_ERROR "tri executable not found. Checked:\n  ${_candidates}")
endfunction()
