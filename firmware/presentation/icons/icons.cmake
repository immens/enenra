# Shared target/simulator host generation. Each build tree owns its renderer install and output.
function(enenra_add_icons target)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    find_program(ENENRA_ICON_NPM npm REQUIRED)
    set(icon_root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    set(icon_generator "${icon_root}/../../../tools/generate-icons.py")
    set(icon_output "${CMAKE_CURRENT_BINARY_DIR}/build-icons")
    set(icon_tools "${icon_output}/tools")
    set(icon_wasm "${icon_tools}/node_modules/@resvg/resvg-wasm/index_bg.wasm")
    set(icon_header "${icon_output}/include/enenra/ui/icons.h")
    file(GLOB_RECURSE icon_sources CONFIGURE_DEPENDS
        "${icon_root}/sources/*.svg" "${icon_root}/licenses/*.txt")
    add_custom_command(
        OUTPUT "${icon_wasm}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${icon_tools}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${icon_root}/package.json" "${icon_root}/package-lock.json" "${icon_root}/render.mjs"
            "${icon_tools}"
        COMMAND "${ENENRA_ICON_NPM}" ci --prefix "${icon_tools}"
            --ignore-scripts --no-audit --no-fund --prefer-offline
        DEPENDS "${icon_root}/package.json" "${icon_root}/package-lock.json" "${icon_root}/render.mjs"
        COMMENT "Preparing pinned host icon renderer"
        VERBATIM
    )
    add_custom_command(
        OUTPUT "${icon_header}"
        COMMAND "${Python3_EXECUTABLE}" "${icon_generator}" --output "${icon_output}" --display
            --renderer "${icon_tools}/render.mjs"
        DEPENDS "${icon_root}/catalog.json" ${icon_sources} "${icon_generator}" "${icon_wasm}"
        COMMENT "Generating shared LVGL icon masks"
        VERBATIM
    )
    target_sources(${target} PRIVATE "${icon_header}")
    add_custom_target(enenra_display_icons DEPENDS "${icon_header}")
    add_dependencies(${target} enenra_display_icons)
    target_include_directories(${target} PRIVATE "${icon_output}/include")
endfunction()
