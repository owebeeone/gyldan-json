add_executable(gyldan_json_tests
    allocation_test.cpp
    conformance_test.cpp
    document_test.cpp
    error_test.cpp
    number_test.cpp
    string_test.cpp
    utf8_test.cpp
    translation_unit_a.cpp
    translation_unit_b.cpp)
target_include_directories(gyldan_json_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gyldan_json_tests PRIVATE gyldan::json gyldan::testing GTest::gtest_main)
set_target_properties(gyldan_json_tests PROPERTIES CXX_EXTENSIONS OFF)
if(MSVC)
    target_compile_options(gyldan_json_tests PRIVATE /W4 /WX /permissive- /utf-8 /Zc:__cplusplus /Zc:preprocessor /bigobj)
else()
    target_compile_options(gyldan_json_tests PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror)
endif()

include(GoogleTest)
gtest_discover_tests(gyldan_json_tests DISCOVERY_MODE PRE_TEST)

# Braced control flow and no preprocessor conditionals; every public and
# detail header compiles on its own; consumers build from source and from the
# installed package without test dependencies.
gyldan_check_sources(SourceRules ${PROJECT_SOURCE_DIR})
gyldan_check_headers(gyldan_json_tests ${PROJECT_SOURCE_DIR})
if(GYLDAN_JSON_INSTALL)
    gyldan_check_consumers(${PROJECT_SOURCE_DIR} ${PROJECT_BINARY_DIR})
endif()
