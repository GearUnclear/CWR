include("${CMAKE_CURRENT_LIST_DIR}/OfprTestData.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/TridentSuites.cmake")
set(_trident_cmake_dir "${CMAKE_CURRENT_LIST_DIR}")

function(register_trident_integration_ctests)
    option(OFPR_REGISTER_TRIDENT_CTESTS "Register Trident integration tests with CTest" OFF)
    if(NOT OFPR_REGISTER_TRIDENT_CTESTS)
        message(STATUS "Trident integration CTests disabled (set OFPR_REGISTER_TRIDENT_CTESTS=ON to enable)")
        return()
    endif()

    ofpr_resolve_test_data_dir(_tri_data_dir _tri_data_found)
    if(_tri_data_found)
        message(STATUS "Trident integration CTests: unpinned tests use ${_tri_data_dir}")
    else()
        message(STATUS "Trident integration CTests: no default data dir (${_tri_data_dir} not found), suites with unpinned tests will be skipped")
        set(_tri_data_dir "")
    endif()

    set(_tri_name "tri${CMAKE_EXECUTABLE_SUFFIX}")
    set(_tri_dist "${DIST_DIR}/${_tri_name}")

    set(_cargo_profile "debug")
    if(PRESET_NAME MATCHES "(^|-)rwdi($|-)" OR PRESET_NAME MATCHES "(^|-)steamrt4($|-)")
        set(_cargo_profile "rwdi")
    elseif(PRESET_NAME MATCHES "(^|-)rel($|-)")
        set(_cargo_profile "rel")
    elseif(PRESET_NAME MATCHES "(^|-)dbg($|-)" OR PRESET_NAME MATCHES "(^|-)clang($|-)")
        set(_cargo_profile "debug")
    endif()
    set(_tri_cargo "${CMAKE_SOURCE_DIR}/target/${_cargo_profile}/${_tri_name}")
    set(_tri_cargo_legacy "${CMAKE_SOURCE_DIR}/engine/Trident/target/${_cargo_profile}/${_tri_name}")
    set(_tri_executables "${_tri_dist};${_tri_cargo};${_tri_cargo_legacy}")

    # Every folder under tests/integration that holds tests is a suite.
    set(_integration_dir "${CMAKE_SOURCE_DIR}/tests/integration")
    file(GLOB _integration_roots LIST_DIRECTORIES TRUE RELATIVE "${_integration_dir}" "${_integration_dir}/*")
    set(_suites "")

    foreach(_root IN LISTS _integration_roots)
        set(_path "${_integration_dir}/${_root}")
        if(NOT IS_DIRECTORY "${_path}")
            continue()
        endif()
        trident_scan_suite("${_path}" _count _pins _unpinned)
        if(_count EQUAL 0)
            continue()
        endif()
        list(APPEND _suites "${_root}")

        set(_test_name "TridentIntegration - ${_root}")
        add_test(
            NAME "${_test_name}"
            COMMAND
                "${CMAKE_COMMAND}"
                -D "TRIDENT_TEST_PATH=${_path}"
                -D "TRIDENT_GAME_DIR=${DIST_DIR}"
                -D "TRIDENT_DATA_DIR=${_tri_data_dir}"
                -D "TRIDENT_EXECUTABLES=${_tri_executables}"
                -P "${_trident_cmake_dir}/RunTridentCTest.cmake"
        )
        set_tests_properties("${_test_name}" PROPERTIES
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            RUN_SERIAL TRUE
            RESOURCE_LOCK "trident-integration"
            LABELS "trident;integration"
            TIMEOUT 1800
            SKIP_REGULAR_EXPRESSION "TRIDENT_SUITE_SKIPPED"
        )
    endforeach()

    add_test(
        NAME "TridentIntegration - discovery"
        COMMAND
            "${CMAKE_COMMAND}"
            -D "TRIDENT_INTEGRATION_DIR=${_integration_dir}"
            -D "TRIDENT_SUITES=${_suites}"
            -D "TRIDENT_GAME_DIR=${DIST_DIR}"
            -D "TRIDENT_OUTPUT_DIR=${CMAKE_BINARY_DIR}/trident-discovery"
            -D "TRIDENT_EXECUTABLES=${_tri_executables}"
            -P "${_trident_cmake_dir}/CheckTridentDiscovery.cmake"
    )
    set_tests_properties("TridentIntegration - discovery" PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        LABELS "trident;integration"
        TIMEOUT 120
    )
endfunction()
