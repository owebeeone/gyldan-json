cmake_minimum_required(VERSION 3.25)

project(gyldan-json
    VERSION 0.1.0
    DESCRIPTION "A strict RFC 8259 JSON parser into an owned flat-tape document"
    LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(GYLDAN_JSON_BUILD_TESTS "Build the gyldan-json tests" ${PROJECT_IS_TOP_LEVEL})
option(GYLDAN_JSON_INSTALL "Generate the gyldan-json install rules" ${PROJECT_IS_TOP_LEVEL})

# C++23 with compiler extensions disabled, for everything this project
# compiles when it is the top-level project. A consumer's own settings are
# left alone.
if(PROJECT_IS_TOP_LEVEL)
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()

# A first-party dependency: an existing target, an installed package, or the
# sibling source tree under GYLDAN_DEPENDENCY_ROOT (by default this
# repository's parent, the workspace).
function(json_dependency name target option_prefix)
    if(TARGET ${target})
        return()
    endif()
    if(NOT GYLDAN_DEPENDENCY_ROOT)
        find_package(${name} CONFIG QUIET)
        if(TARGET ${target})
            return()
        endif()
        get_filename_component(dependency_root "${PROJECT_SOURCE_DIR}/.." ABSOLUTE)
    else()
        set(dependency_root "${GYLDAN_DEPENDENCY_ROOT}")
    endif()
    if(NOT EXISTS "${dependency_root}/${name}/CMakeLists.txt")
        message(FATAL_ERROR "Install ${name} or supply GYLDAN_DEPENDENCY_ROOT containing it")
    endif()
    set(${option_prefix}_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(${option_prefix}_INSTALL ${GYLDAN_JSON_INSTALL} CACHE BOOL "" FORCE)
    add_subdirectory("${dependency_root}/${name}" "${PROJECT_BINARY_DIR}/${name}")
endfunction()

json_dependency(gyldan-base gyldan::base GYLDAN_BASE)
json_dependency(gyldan-bigint gyldan::bigint GYLDAN_BIGINT)

# The library: header-only, over the standard library, gyldan-base and
# gyldan-bigint (JSON-18).
add_library(gyldan_json INTERFACE)
add_library(gyldan::json ALIAS gyldan_json)
set_target_properties(gyldan_json PROPERTIES EXPORT_NAME json)
target_include_directories(gyldan_json INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(gyldan_json INTERFACE cxx_std_23)
target_link_libraries(gyldan_json INTERFACE gyldan::base gyldan::bigint)

if(GYLDAN_JSON_INSTALL)
    install(TARGETS gyldan_json EXPORT gyldan-json-targets)
    install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

    set(config_dir ${CMAKE_INSTALL_DATADIR}/cmake/gyldan-json)
    install(EXPORT gyldan-json-targets
        NAMESPACE gyldan::
        DESTINATION ${config_dir})
    configure_package_config_file(cmake/gyldan-json-config.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/gyldan-json-config.cmake
        INSTALL_DESTINATION ${config_dir})
    write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/gyldan-json-config-version.cmake
        COMPATIBILITY SameMinorVersion
        ARCH_INDEPENDENT)
    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/gyldan-json-config.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/gyldan-json-config-version.cmake
        DESTINATION ${config_dir})
endif()

# Tests use gyldan-testing, which brings GoogleTest; neither becomes a usage
# requirement of gyldan::json.
if(GYLDAN_JSON_BUILD_TESTS)
    enable_testing()
    if(NOT GYLDAN_DEPENDENCY_ROOT)
        get_filename_component(GYLDAN_DEPENDENCY_ROOT "${PROJECT_SOURCE_DIR}/.." ABSOLUTE)
    endif()
    if(NOT TARGET gyldan::testing)
        find_package(gyldan-testing CONFIG QUIET)
        if(NOT TARGET gyldan::testing)
            if(NOT EXISTS "${GYLDAN_DEPENDENCY_ROOT}/gyldan-testing/CMakeLists.txt")
                message(FATAL_ERROR "Install gyldan-testing or supply it under GYLDAN_DEPENDENCY_ROOT")
            endif()
            set(GYLDAN_TESTING_BUILD_TESTS OFF CACHE BOOL "" FORCE)
            set(GYLDAN_TESTING_INSTALL OFF CACHE BOOL "" FORCE)
            add_subdirectory("${GYLDAN_DEPENDENCY_ROOT}/gyldan-testing" "${PROJECT_BINARY_DIR}/testing")
        endif()
    endif()
    add_subdirectory(tests)
endif()
