cmake_minimum_required(VERSION 3.13)

project(QuickSort LANGUAGES CXX)

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(CPPUNIT QUIET cppunit)
endif()

if(NOT CPPUNIT_FOUND)
    find_path(CPPUNIT_INCLUDE_DIR cppunit/Test.h)
    find_library(CPPUNIT_LIBRARY NAMES cppunit)
    if(NOT CPPUNIT_INCLUDE_DIR OR NOT CPPUNIT_LIBRARY)
        message(FATAL_ERROR "CppUnit was not found. Install libcppunit-dev.")
    endif()
    set(CPPUNIT_INCLUDE_DIRS ${CPPUNIT_INCLUDE_DIR})
    set(CPPUNIT_LIBRARIES ${CPPUNIT_LIBRARY})
endif()

option(SORT_ENABLE_SANITIZERS "Build tests with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_executable(sort_tests
    tests/main.cpp
    tests/test_sort.cpp
)

target_include_directories(sort_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CPPUNIT_INCLUDE_DIRS}
)

target_link_libraries(sort_tests PRIVATE ${CPPUNIT_LIBRARIES})

set_target_properties(sort_tests PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

if(MSVC)
    target_compile_options(sort_tests PRIVATE /W4 /utf-8)
else()
    target_compile_options(sort_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(SORT_ENABLE_SANITIZERS AND NOT MSVC)
    target_compile_options(sort_tests PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(sort_tests PRIVATE -fsanitize=address,undefined)
endif()

enable_testing()
add_test(NAME sort_tests COMMAND sort_tests)

add_executable(threshold_benchmark
    tests/threshold_benchmark.cpp
)

target_include_directories(threshold_benchmark PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

set_target_properties(threshold_benchmark PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

if(MSVC)
    target_compile_options(threshold_benchmark PRIVATE /O2 /DNDEBUG /W4 /utf-8)
else()
    target_compile_options(threshold_benchmark PRIVATE -O2 -DNDEBUG -Wall -Wextra -Wpedantic)
endif()
