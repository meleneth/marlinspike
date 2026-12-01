cmake_minimum_required(VERSION 3.24)
project(__APP_TARGET__ VERSION 0.1.0 LANGUAGES CXX)
include(CTest)
include(FetchContent)

set(MARLINSPIKE_SOURCE_DIR "" CACHE PATH "Path to a local Marlinspike checkout")
set(MARLINSPIKE_GIT_TAG "main" CACHE STRING "Marlinspike Git tag or revision")
if(MARLINSPIKE_SOURCE_DIR)
  if(NOT EXISTS "${MARLINSPIKE_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "MARLINSPIKE_SOURCE_DIR is not a CMake project")
  endif()
  add_subdirectory("${MARLINSPIKE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/_marlinspike")
else()
  FetchContent_Declare(marlinspike
    GIT_REPOSITORY https://github.com/meleneth/marlinspike.git
    GIT_TAG "${MARLINSPIKE_GIT_TAG}"
    GIT_SHALLOW FALSE)
  FetchContent_MakeAvailable(marlinspike)
endif()

if(EMSCRIPTEN)
  add_executable(__APP_TARGET__ src/main.cpp)
  target_link_libraries(__APP_TARGET__ PRIVATE marlinspike::dom)
  set_target_properties(__APP_TARGET__ PROPERTIES
    OUTPUT_NAME "app" SUFFIX ".js"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/web")
  target_link_options(__APP_TARGET__ PRIVATE
    "-sMODULARIZE=1" "-sEXPORT_NAME=createMarlinspikeApp"
    "-sALLOW_MEMORY_GROWTH=1" "-sENVIRONMENT=web"
    "-sDISABLE_EXCEPTION_CATCHING=0")
  configure_file(web/index.html "${CMAKE_BINARY_DIR}/web/index.html" COPYONLY)
endif()

if(BUILD_TESTING AND NOT EMSCRIPTEN)
  find_package(Catch2 3 QUIET)
  if(NOT Catch2_FOUND)
    FetchContent_Declare(Catch2
      URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.8.1.tar.gz
      DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(Catch2)
  endif()
  add_executable(__APP_TARGET___tests tests/counter_test.cpp)
  target_link_libraries(__APP_TARGET___tests PRIVATE marlinspike::core Catch2::Catch2WithMain)
  add_test(NAME __APP_TARGET___tests COMMAND __APP_TARGET___tests)
endif()
