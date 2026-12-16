set_property(GLOBAL PROPERTY CY_SKY_GPU_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_sky_gpu_declare_tests)
    get_property(tests_dir GLOBAL PROPERTY CY_SKY_GPU_TESTS_DIR)
    get_directory_property(CY_TEST_BUDGET_render DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_BUDGET_render)
    get_directory_property(CY_TEST_TIMEOUT_render DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                           DEFINITION CY_TEST_TIMEOUT_render)
    set(test_backends)
    if(CY_RENDERER_VULKAN)
        list(APPEND test_backends cy::rhi-vulkan)
    endif()
    if(CY_RENDERER_METAL)
        list(APPEND test_backends cy::rhi-metal)
    endif()
    cy_add_test(NAME cloud_density_pass KIND render
        SOURCES "${tests_dir}/test_cloud_density_pass.cpp"
        DEPENDENCIES cy::rendering-sky-gpu ${test_backends})
    set_tests_properties(render.cloud_density_pass PROPERTIES
        SKIP_REGULAR_EXPRESSION "no requested graphics device on this machine")
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_sky_gpu_declare_tests)
