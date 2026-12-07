cmake_minimum_required(VERSION 3.16)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
  message(FATAL_ERROR
    "Please build in the build folder rather than the source folder:\n"
    "  cmake -S . -B build\n"
    "Delete the CMakeCache.txt file and CMakeFiles folder this attempt left behind.")
endif()

project(Headway VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_library(headway_warnings INTERFACE)
if(MSVC)
  target_compile_options(headway_warnings INTERFACE /W4)
else()
  target_compile_options(headway_warnings INTERFACE -Wall -Wextra -Wpedantic)
endif()

add_library(headway_core STATIC
  src/timetable.cpp
  src/clashes.cpp
  src/turnrounds.cpp
  src/platforms.cpp
  src/crossings.cpp
  src/checks.cpp
  src/table.cpp
  src/render.cpp
  src/pdf.cpp
  src/print.cpp)
target_include_directories(headway_core PUBLIC src)
target_link_libraries(headway_core PRIVATE headway_warnings)

add_executable(headway src/main.cpp)
target_link_libraries(headway PRIVATE headway_core headway_warnings)

enable_testing()

add_executable(headway_tests tests/tests.cpp)
target_link_libraries(headway_tests PRIVATE headway_core headway_warnings)
target_compile_definitions(headway_tests PRIVATE
  HEADWAY_EXAMPLES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/examples")

add_test(NAME unit COMMAND headway_tests)
add_test(NAME sample_day COMMAND headway ${CMAKE_CURRENT_SOURCE_DIR}/examples/sample-day.txt)
add_test(NAME sample_day_pdf
  COMMAND headway --pdf ${CMAKE_CURRENT_BINARY_DIR}/sample-day.pdf ${CMAKE_CURRENT_SOURCE_DIR}/examples/sample-day.txt)

set(clean_day ${CMAKE_CURRENT_SOURCE_DIR}/examples/sample-day.txt)
set(clashing_day ${CMAKE_CURRENT_SOURCE_DIR}/tests/clashing-day.txt)
add_test(NAME check_clean COMMAND headway --check ${clean_day})
set_tests_properties(check_clean PROPERTIES PASS_REGULAR_EXPRESSION "^[^\n]*sample-day.txt: no problems found\n$")
add_test(NAME check_several COMMAND headway --check ${clashing_day} ${clean_day})
set_tests_properties(check_several PROPERTIES PASS_REGULAR_EXPRESSION
  "clashing-day.txt: 2T02 and 2T01 are both between Millford and Kings Barton from 10:16 to 10:18\n[^\n]*clashing-day.txt: 1 problem found\n[^\n]*sample-day.txt: no problems found\nChecked 2 files: 1 with no problems and 1 with problems\n$")
add_test(NAME check_fails_with_problems COMMAND headway --check ${clashing_day} ${clean_day})
set_tests_properties(check_fails_with_problems PROPERTIES WILL_FAIL TRUE)
