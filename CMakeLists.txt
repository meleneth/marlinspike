cmake_minimum_required(VERSION 3.24)
project(marlinspike VERSION 0.1.0 LANGUAGES CXX)

include(CTest)
add_library(marlinspike_core INTERFACE)
target_include_directories(marlinspike_core INTERFACE ${PROJECT_SOURCE_DIR}/include)
target_compile_features(marlinspike_core INTERFACE cxx_std_20)

if(EMSCRIPTEN)
  add_library(marlinspike_dom STATIC src/dom.cpp)
  target_link_libraries(marlinspike_dom PUBLIC marlinspike_core)
  add_executable(marlinspike_demo examples/counter.cpp)
  target_link_libraries(marlinspike_demo PRIVATE marlinspike_dom)
  set_target_properties(marlinspike_demo PROPERTIES
    OUTPUT_NAME "marlinspike" SUFFIX ".js"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/web")
  target_link_options(marlinspike_demo PRIVATE
    "-sMODULARIZE=1" "-sEXPORT_NAME=createMarlinspike"
    "-sALLOW_MEMORY_GROWTH=1"
    "-sENVIRONMENT=web"
    "-sNO_DISABLE_EXCEPTION_CATCHING")
  configure_file(web/index.html "${CMAKE_BINARY_DIR}/web/index.html" COPYONLY)
endif()

if(BUILD_TESTING AND NOT EMSCRIPTEN)
  include(FetchContent)
  find_package(Catch2 3 QUIET)
  if(NOT Catch2_FOUND)
    FetchContent_Declare(Catch2
      URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.8.1.tar.gz
      DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
  endif()
  add_executable(marlinspike_tests tests/signal_test.cpp)
  target_link_libraries(marlinspike_tests PRIVATE marlinspike_core Catch2::Catch2WithMain)
  include(Catch)
  catch_discover_tests(marlinspike_tests)
endif()
