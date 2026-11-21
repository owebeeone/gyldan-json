# A minimal consumer of gyldan::json, built by gyldan-testing's consumer check
# through the installed package (MODE=package) or add_subdirectory.
cmake_minimum_required(VERSION 3.25)

project(gyldan-json-consumer LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

if(MODE STREQUAL "package")
    find_package(gyldan-json 0.1 CONFIG REQUIRED)
else()
    set(GYLDAN_JSON_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GYLDAN_JSON_INSTALL OFF CACHE BOOL "" FORCE)
    add_subdirectory(${GYLDAN_SOURCE} gyldan-json)
endif()

# A consumer receives the library and nothing of its tests.
foreach(test_target gtest gtest_main GTest::gtest GTest::gtest_main gyldan::testing gyldan_json_tests)
    if(TARGET ${test_target})
        message(FATAL_ERROR "test target ${test_target} reached the consumer")
    endif()
endforeach()

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE gyldan::json)

enable_testing()
add_test(NAME consumer COMMAND consumer)
