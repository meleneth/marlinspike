cmake_minimum_required(VERSION 3.24)
project(marlinspike VERSION 0.1.0 LANGUAGES CXX)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(marlinspike_core INTERFACE)
add_library(marlinspike::core ALIAS marlinspike_core)
target_include_directories(marlinspike_core INTERFACE
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(marlinspike_core INTERFACE cxx_std_20)
option(MARLINSPIKE_DIAGNOSTICS "Enable operation counters" OFF)
if(MARLINSPIKE_DIAGNOSTICS)
  target_compile_definitions(marlinspike_core INTERFACE MARLINSPIKE_DIAGNOSTICS=1)
endif()
set_target_properties(marlinspike_core PROPERTIES EXPORT_NAME core)
set_property(TARGET marlinspike_core PROPERTY MARLINSPIKE_COMPONENT_COMPILER
  "${CMAKE_CURRENT_SOURCE_DIR}/tools/spikec.py")

if(EMSCRIPTEN)
  add_library(marlinspike_dom STATIC src/dom.cpp)
  add_library(marlinspike::dom ALIAS marlinspike_dom)
  target_link_libraries(marlinspike_dom PUBLIC marlinspike_core)
  set_target_properties(marlinspike_dom PROPERTIES EXPORT_NAME dom)
endif()

include(cmake/MarlinspikeComponents.cmake)

install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES tools/spikec.py DESTINATION ${CMAKE_INSTALL_DATADIR}/marlinspike)
install(FILES cmake/MarlinspikeComponents.cmake DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/marlinspike)
install(TARGETS marlinspike_core EXPORT marlinspikeTargets)
if(EMSCRIPTEN)
  install(TARGETS marlinspike_dom EXPORT marlinspikeTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
endif()
install(EXPORT marlinspikeTargets NAMESPACE marlinspike::
  FILE marlinspikeTargets.cmake DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/marlinspike)
configure_package_config_file(cmake/marlinspikeConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/marlinspikeConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/marlinspike
  PATH_VARS CMAKE_INSTALL_DATADIR)
write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/marlinspikeConfigVersion.cmake
  VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/marlinspikeConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/marlinspikeConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/marlinspike)

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
  if(EMSCRIPTEN)
    add_executable(marlinspike_demo examples/counter.cpp)
    target_link_libraries(marlinspike_demo PRIVATE marlinspike::dom)
    set_target_properties(marlinspike_demo PROPERTIES
      OUTPUT_NAME "marlinspike" SUFFIX ".js"
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/web")
    target_link_options(marlinspike_demo PRIVATE
      "-sMODULARIZE=1" "-sEXPORT_NAME=createMarlinspike"
      "-sALLOW_MEMORY_GROWTH=1" "-sENVIRONMENT=web"
      "-sDISABLE_EXCEPTION_CATCHING=0")
    configure_file(web/index.html "${CMAKE_BINARY_DIR}/web/index.html" COPYONLY)

    option(MARLINSPIKE_BROWSER_BENCHMARKS "Build coarse browser DOM benchmarks" ON)
    if(MARLINSPIKE_BROWSER_BENCHMARKS)
      add_executable(marlinspike_browser_bench benchmarks/browser/bench.cpp)
      target_link_libraries(marlinspike_browser_bench PRIVATE marlinspike::dom)
      # Diagnostics must be enabled in both the benchmark and DOM bridge.
      target_compile_definitions(marlinspike_dom PUBLIC MARLINSPIKE_DIAGNOSTICS=1)
      set_target_properties(marlinspike_browser_bench PROPERTIES
        OUTPUT_NAME "bench" SUFFIX ".js"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/browser-bench")
      target_link_options(marlinspike_browser_bench PRIVATE
        "-sMODULARIZE=1" "-sEXPORT_NAME=createMarlinspikeBench"
        "-sALLOW_MEMORY_GROWTH=1" "-sENVIRONMENT=web"
        "-sDISABLE_EXCEPTION_CATCHING=0"
        "-sEXPORTED_FUNCTIONS=['_main','_marlinspike_bench_run','_marlinspike_bench_dom_writes','_marlinspike_bench_schedules','_marlinspike_bench_flushes','_marlinspike_bench_coalesced']")
      configure_file(benchmarks/browser/index.html "${CMAKE_BINARY_DIR}/browser-bench/index.html" COPYONLY)
    endif()
  endif()
  if(BUILD_TESTING AND NOT EMSCRIPTEN)
    include(FetchContent)
    find_package(Catch2 3 QUIET)
    if(NOT Catch2_FOUND)
      FetchContent_Declare(Catch2
        URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.8.1.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
      FetchContent_MakeAvailable(Catch2)
    endif()
    add_executable(marlinspike_tests tests/signal_test.cpp tests/reactive_test.cpp tests/ownership_test.cpp tests/keyed_test.cpp tests/update_queue_test.cpp)
    target_link_libraries(marlinspike_tests PRIVATE marlinspike::core Catch2::Catch2WithMain)
    add_test(NAME marlinspike_tests COMMAND marlinspike_tests)
  endif()
endif()

option(MARLINSPIKE_BUILD_BENCHMARKS "Build native Google Benchmark workloads" OFF)
if(MARLINSPIKE_BUILD_BENCHMARKS AND NOT EMSCRIPTEN)
  find_package(benchmark CONFIG QUIET)
  if(NOT benchmark_FOUND)
    include(FetchContent)
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(googlebenchmark
      GIT_REPOSITORY https://github.com/google/benchmark.git
      GIT_TAG v1.9.1)
    FetchContent_MakeAvailable(googlebenchmark)
  endif()
  add_executable(marlinspike_reactive_bench benchmarks/native/reactive.cpp)
  target_link_libraries(marlinspike_reactive_bench PRIVATE marlinspike::core benchmark::benchmark)
endif()

if(PROJECT_IS_TOP_LEVEL AND EMSCRIPTEN)
  add_executable(marlinspike_shootout benchmarks/shootout/shootout.cpp)
  target_link_libraries(marlinspike_shootout PRIVATE marlinspike::dom)
  set_target_properties(marlinspike_shootout PROPERTIES
    OUTPUT_NAME "shootout" SUFFIX ".js"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/shootout")
  target_link_options(marlinspike_shootout PRIVATE
    "-sMODULARIZE=1" "-sEXPORT_NAME=createShootout"
    "-sALLOW_MEMORY_GROWTH=1" "-sENVIRONMENT=web"
    "-sDISABLE_EXCEPTION_CATCHING=0")
endif()
