include_guard(GLOBAL)
include(CMakeParseArguments)

# marlinspike_add_application(name src/main.cpp COMPONENTS src/Counter.spike ...)
function(marlinspike_add_application target)
  cmake_parse_arguments(ARG "" "" "COMPONENTS" ${ARGN})
  if(NOT ARG_COMPONENTS)
    message(FATAL_ERROR "marlinspike_add_application requires COMPONENTS")
  endif()
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(compiler "${MARLINSPIKE_COMPILER}")
  if(compiler STREQUAL "")
    get_property(compiler TARGET marlinspike::core PROPERTY MARLINSPIKE_COMPONENT_COMPILER)
  endif()
  if(NOT EXISTS "${compiler}" OR IS_DIRECTORY "${compiler}")
    message(FATAL_ERROR "Marlinspike compiler not found: ${compiler}")
  endif()
  set(gen_dir "${CMAKE_CURRENT_BINARY_DIR}/marlinspike/${target}")
  file(MAKE_DIRECTORY "${gen_dir}")
  set(gen_cpp "")
  set(gen_css "")
  set(gen_files "")
  set(seen "")
  foreach(component IN LISTS ARG_COMPONENTS)
    get_filename_component(component_abs "${component}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    if(NOT EXISTS "${component_abs}")
      message(FATAL_ERROR "Missing Marlinspike component: ${component_abs}")
    endif()
    get_filename_component(ext "${component_abs}" EXT)
    if(NOT ext STREQUAL ".spike")
      message(FATAL_ERROR "Component must have .spike extension: ${component}")
    endif()
    get_filename_component(name "${component_abs}" NAME_WE)
    if(name IN_LIST seen)
      message(FATAL_ERROR "Duplicate component basename ${name}; filenames must be unique per target")
    endif()
    list(APPEND seen "${name}")
    set(hpp "${gen_dir}/${name}.gen.hpp")
    set(cpp "${gen_dir}/${name}.gen.cpp")
    set(css "${gen_dir}/${name}.css")
    add_custom_command(
      OUTPUT "${cpp}" "${hpp}" "${css}"
      COMMAND "${Python3_EXECUTABLE}" "${compiler}"
        --input "${component_abs}" --out "${gen_dir}"
      DEPENDS "${component_abs}" "${compiler}"
      COMMENT "Compiling ${name}.spike"
      VERBATIM)
    list(APPEND gen_cpp "${cpp}")
    list(APPEND gen_css "${css}")
    list(APPEND gen_files "${hpp}" "${cpp}" "${css}")
  endforeach()
  set(web_dir "${CMAKE_CURRENT_BINARY_DIR}/web")
  file(MAKE_DIRECTORY "${web_dir}")
  set(bundle "${web_dir}/components.css")
  add_custom_command(
    OUTPUT "${bundle}"
    COMMAND "${Python3_EXECUTABLE}" "${compiler}"
      --bundle ${gen_css} --output "${bundle}"
    DEPENDS ${gen_css} "${compiler}"
    COMMENT "Bundling Marlinspike scoped component styles"
    VERBATIM)
  add_custom_target(${target}_components ALL DEPENDS ${gen_files} "${bundle}")

  if(EMSCRIPTEN)
    add_executable(${target} ${ARG_UNPARSED_ARGUMENTS} ${gen_cpp})
    add_dependencies(${target} ${target}_components)
    target_link_libraries(${target} PRIVATE marlinspike::dom)
    target_include_directories(${target} PRIVATE "${gen_dir}" "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_options(${target} PRIVATE
      "-sMODULARIZE=1" "-sEXPORT_NAME=createMarlinspikeApp"
      "-sALLOW_MEMORY_GROWTH=1" "-sENVIRONMENT=web"
      "-sDISABLE_EXCEPTION_CATCHING=0")
    set_target_properties(${target} PROPERTIES
      OUTPUT_NAME app SUFFIX ".js" RUNTIME_OUTPUT_DIRECTORY "${web_dir}")
  endif()
endfunction()
