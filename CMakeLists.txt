cmake_minimum_required(VERSION 3.22)
project(
  roslike
  VERSION 0.1.0
  LANGUAGES CXX
  DESCRIPTION "<roslike program description>"
)

string(
  COMPARE EQUAL
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${CMAKE_SOURCE_DIR}"
  ROSLIKE_STANDALONE
)

option(ROSLIKE_BUILD_EXAMPLES "Build examples" ${ROSLIKE_STANDALONE})
option(ROSLIKE_BUILD_TESTS "Build tests" ${ROSLIKE_STANDALONE})

include(cmake/fetched-libs.cmake)

add_library(roslike INTERFACE)
target_include_directories(roslike INTERFACE include)
target_link_libraries(roslike INTERFACE fetch::circbuf)
target_compile_features(roslike INTERFACE cxx_std_20)
set_target_properties(roslike PROPERTIES CXX_EXTENSIONS OFF)

if(ROSLIKE_BUILD_EXAMPLES)
  add_subdirectory(example)
endif()

if(ROSLIKE_BUILD_TESTS)
  enable_testing()
  add_subdirectory(test)
endif()
