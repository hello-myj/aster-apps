# Development-only IDF test rig. Pass as CMAKE_PROJECT_aster_osptek_p4_bringup_INCLUDE.
# Defer until ESP-IDF has populated its component targets.
function(nes_lab_attach)
    if(NOT CONFIG_ASTER_BOARD_OSPTEK_P4 OR CONFIG_ASTER_P4_BENCHMARK_ROWS)
        message(FATAL_ERROR "The NES lab requires P4C5 and an unused graphics lab slot")
    endif()
    idf_component_get_property(runtime aster_runtime COMPONENT_LIB)
    idf_component_get_property(runtime_dir aster_runtime COMPONENT_DIR)
    set(lab "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    set(src "${lab}/../../src")
    target_sources(${runtime} PRIVATE "${lab}/native.c" "${src}/nes.c" "${src}/demo.c")
    set_property(SOURCE "${src}/nes.c" TARGET_DIRECTORY ${runtime} APPEND PROPERTY COMPILE_OPTIONS -O3)
    set_property(SOURCE "${runtime_dir}/runtime.c" TARGET_DIRECTORY ${runtime}
        APPEND PROPERTY COMPILE_OPTIONS "-include${lab}/hook.h")
    target_link_options(${runtime} INTERFACE "-Wl,--wrap=aster_idf_run_installed")
    message(STATUS "Aster P4C5: NES comparison lab enabled (not a distribution image)")
endfunction()
cmake_language(DEFER CALL nes_lab_attach)
