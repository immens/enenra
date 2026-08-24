if(ENENRA_WEB_STATUS_COMPONENT_GRAPH)
    find_program(ENENRA_NPM_EXECUTABLE npm REQUIRED)
    set(web_root "${CMAKE_CURRENT_LIST_DIR}/../../web")
    set(web_generated_root "${CMAKE_CURRENT_LIST_DIR}/../../../build-web-assets")
    set(web_generated_cpp "${web_generated_root}/web_assets.cpp")
    set(web_distribution "${web_generated_root}/dist")
    file(GLOB_RECURSE web_asset_sources CONFIGURE_DEPENDS
        "${web_root}/index.html"
        "${web_root}/.npmrc"
        "${web_root}/package.json"
        "${web_root}/package-lock.json"
        "${web_root}/tsconfig.json"
        "${web_root}/vite.config.ts"
        "${web_root}/scripts/*.mjs"
        "${web_root}/src/*"
    )
    add_custom_command(
        OUTPUT "${web_generated_cpp}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${web_generated_root}"
        COMMAND "${ENENRA_NPM_EXECUTABLE}" ci --ignore-scripts --no-audit --no-fund --prefer-offline
        COMMAND "${ENENRA_NPM_EXECUTABLE}" run check
        COMMAND "${CMAKE_COMMAND}" -E env
            "ENENRA_WEB_DIST=${web_distribution}"
            "ENENRA_WEB_EMBED_CPP=${web_generated_cpp}"
            "${ENENRA_NPM_EXECUTABLE}" run bundle
        WORKING_DIRECTORY "${web_root}"
        DEPENDS ${web_asset_sources}
        COMMENT "Building reproducible Enenra Web assets"
        VERBATIM
    )
    set_source_files_properties("${web_generated_cpp}" PROPERTIES GENERATED TRUE)

    idf_component_register(
        SRC_DIRS "web_status"
        INCLUDE_DIRS "include"
        REQUIRES enenra_core network_service trend_history
    )
    target_sources(${COMPONENT_LIB} PRIVATE "${web_generated_cpp}")
else()
    idf_component_register(
        INCLUDE_DIRS "include"
        REQUIRES enenra_core network_service trend_history
    )
endif()

if(ENENRA_WEB_STATUS_COMPONENT_GRAPH)
    set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD 20)
    set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD_REQUIRED ON)
    set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_EXTENSIONS ON)

    target_compile_options(${COMPONENT_LIB} PRIVATE
        -std=gnu++20
        -Wall
        -Wextra
        -Werror
        -Wvla
        -Wframe-larger-than=1024
        -fno-exceptions
        -fno-rtti
    )
endif()
