# tools/import/tests/ — the import pipeline's suites. M5 task 5.1.
#
# Declared with cy_add_test(), which tests/CMakeLists.txt defines — and the top-level CMakeLists.txt
# adds tests/ *after* tools/, so that function does not exist while this file is read. The
# declaration is therefore deferred to the end of the top-level directory's processing, and the
# taxonomy is read back out of tests/ rather than restated. Every module with its own suites does
# the same, for the same reason.
#
# THREE SUITES, SPLIT BY COST RATHER THAN BY SUBJECT.
#
#   `import` is unit: options, the JSON reader and texture import. All of it is in memory, none of it
#   opens a file, and every case fits a millisecond in every profile.
#
#   `import_mesh` and `import_gltf` are integration, and they are there rather than in `import` for a
#   reason worth writing down. Welding, cache ordering and quadric-error simplification over a mesh
#   large enough to assert anything cost 1.3 to 1.8 ms of CPU in the **Debug** profile, and a glTF
#   imported twice to prove its output is byte-identical costs about 1.2 ms — against the unit
#   taxonomy's one-millisecond budget. All of them fit in dev, in profile and in release, and a suite
#   that passes in three configurations and fails in the fourth is exactly the shape this project has
#   paid for before. `testing-and-quality` says where such a test goes — "the next suite up" — so
#   they went there, rather than being shrunk until the assertions stopped being worth making.
#
#   `import_pipeline` is integration: it writes a project to a scratch directory, cooks it, reads the
#   cache back, changes a dependency and cooks it again. Every case touches a real filesystem, which
#   is exactly what makes them worth having and what puts them over a millisecond.

set_property(GLOBAL PROPERTY CY_IMPORT_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(cy_import_declare_tests)
    get_property(tests_dir GLOBAL PROPERTY CY_IMPORT_TESTS_DIR)

    foreach(kind IN ITEMS unit integration)
        get_directory_property(budget DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_BUDGET_${kind})
        get_directory_property(timeout DIRECTORY "${CMAKE_SOURCE_DIR}/tests"
                               DEFINITION CY_TEST_TIMEOUT_${kind})
        if(NOT budget OR NOT timeout)
            message(FATAL_ERROR
                "tools/import/tests: the '${kind}' entry of the test taxonomy could not be read "
                "from tests/CMakeLists.txt. If the budget variables were renamed, this lookup and "
                "the deferral around it should go away — declare the suites from tests/ instead.")
        endif()
        set(CY_TEST_BUDGET_${kind} "${budget}")
        set(CY_TEST_TIMEOUT_${kind} "${timeout}")
    endforeach()

    cy_add_test(
        NAME import
        KIND unit
        SOURCES
            "${tests_dir}/test_image_codecs.cpp"
            "${tests_dir}/test_importer_key.cpp"
            "${tests_dir}/test_heightfield.cpp"
            "${tests_dir}/test_json.cpp"
            "${tests_dir}/test_options.cpp"
            "${tests_dir}/test_texture.cpp"
        DEPENDENCIES cy::import)

    cy_add_test(
        NAME import_mesh
        KIND integration
        SOURCES "${tests_dir}/test_mesh.cpp"
        DEPENDENCIES cy::import)

    cy_add_test(
        NAME import_gltf
        KIND integration
        SOURCES "${tests_dir}/test_gltf.cpp"
        DEPENDENCIES cy::import)

    # `import_gltf_textures`: where a glTF's images come from, what each map cooks to, and what is
    # refused. Integration because its last cases import a project on disk, twice.
    cy_add_test(
        NAME import_gltf_textures
        KIND integration
        SOURCES "${tests_dir}/test_gltf_textures.cpp"
        DEPENDENCIES cy::import cy::core-assets)

    # `asset_import_gltf` is the suite for glTF's steps 7 and 8 — skins, skeletons and animation
    # clips — which this importer refused by name until M11.b. It is separate from `import_gltf`
    # rather than folded into it because it links `cy::animation`: the clip half can only be
    # asserted where the codec that compressed it exists, and `import_gltf` must keep building in a
    # `-D CY_ANIMATION=OFF` configuration. Integration for the reasons above — the documents are
    # parsed, welded, optimised, compressed and read back, and one case imports the same file twice
    # to compare every byte. M11.b task 6.1.
    cy_add_test(
        NAME asset_import_gltf
        KIND integration
        SOURCES "${tests_dir}/test_gltf_rig.cpp"
        DEPENDENCIES cy::import)

    # `import_fbx` is integration for the same reason `import_gltf` is: ufbx parses a real document
    # and the mesh is then welded, tangent-generated and optimised, and the determinism case imports
    # the same file twice to compare every byte. That is over the unit taxonomy's millisecond in the
    # Debug profile.
    cy_add_test(
        NAME import_fbx
        KIND integration
        SOURCES "${tests_dir}/test_fbx.cpp"
        DEPENDENCIES cy::import)

    # `import_fbx_skeleton` is the suite for step 7, and it is the ONLY suite in tools/ that links
    # cy::animation. It does so because it is the case that proves a cooked skeleton record loads
    # into `cy::animation::Skeleton` — the runtime's own refusals are the assertion, so a suite that
    # only read the record back would be checking its own writer.
    #
    # BEHIND CY_ANIMATION, because `-D CY_ANIMATION=OFF` removes src/animation/ from the build and a
    # suite naming it there would not configure. `cy_import` itself does NOT link it in any
    # configuration, which is what keeps the importer's output the same in both — see
    # cy/import/fbx_skeleton.h for that argument at length. M8.d.
    if(CY_ANIMATION)
        cy_add_test(
            NAME import_fbx_skeleton
            KIND integration
            SOURCES "${tests_dir}/test_fbx_skeleton.cpp"
            DEPENDENCIES cy::import cy::animation)

        # `animation_cook` holds the cook-to-runtime seam (issue #76 stage 2): the skeleton and clip
        # records the importer writes decode with the RUNTIME's `cy/animation/cooked.h` and encode
        # back to the same bytes, and `cook_locomotion_set` turns imported sources into the three
        # records a game loads. Here rather than in src/animation/tests/ because it needs both the
        # importer and the runtime, and the runtime may not link the importer.
        cy_add_test(
            NAME animation_cook
            KIND integration
            SOURCES "${tests_dir}/test_animation_cook.cpp"
            DEPENDENCIES cy::import cy::animation cy::animation-assets cy::graph)
    endif()

    # `import_fbx_clip` is the suite for step 8: the animation-only document whose silent drop this
    # milestone closed, the clip codec's tolerances, the sub-asset naming rule and determinism over a
    # payload that passed through a third-party baker. Integration for the reasons above — ufbx
    # parses several real documents and each one is baked, fitted and quantised.
    #
    # It does NOT link cy::animation: every assertion is on the cooked record and the import report,
    # which is what a consumer of this importer actually sees. The cases that need the runtime are
    # compiled out with `CY_IMPORT_ANIMATION`, so the suite still builds — and still asserts that
    # nothing is dropped in silence — in a build configured with `-D CY_ANIMATION=OFF`. M8.d.
    cy_add_test(
        NAME import_fbx_clip
        KIND integration
        SOURCES "${tests_dir}/test_fbx_clip.cpp"
        DEPENDENCIES cy::import)

    # `import_unwrap` covers the xatlas-backed lightmap unwrap, the overdraw reorder and the convex
    # decomposition — the three mesh-processing steps M6 added. Integration because an unwrap of a
    # mesh large enough to produce more than one chart is milliseconds of work by construction.
    cy_add_test(
        NAME import_unwrap
        KIND integration
        SOURCES "${tests_dir}/test_unwrap.cpp"
        DEPENDENCIES cy::import)

    # `import_font` cooks real fonts from deps/fonts/ — reading them is I/O, and rasterising a
    # Latin range is milliseconds — and lays text out from the cooked font through the complete
    # backend. With CY_TEXT off it builds the one case that still means something: a font is refused
    # naming the option. Issue #86.
    set(cy_import_font_dependencies cy::import)
    if(CY_TEXT)
        list(APPEND cy_import_font_dependencies cy::text-complete)
    endif()
    cy_add_test(
        NAME import_font
        KIND integration
        SOURCES "${tests_dir}/test_font.cpp"
        DEPENDENCIES ${cy_import_font_dependencies})
    target_compile_definitions(cy_test_integration_import_font PRIVATE
        CY_TEXT_FONTS_DIR="${CMAKE_SOURCE_DIR}/deps/fonts")

    # `import_audio` cooks WAVs it writes and the encoded fixtures in content/audio/ through the
    # miniaudio backend's decoders, resampling and measuring loudness over seconds of audio. With
    # CY_AUDIO off it builds the one case that still means something: a source is refused naming the
    # option. Issue #87.
    cy_add_test(
        NAME import_audio
        KIND integration
        SOURCES "${tests_dir}/test_audio.cpp"
        DEPENDENCIES cy::import)
    target_compile_definitions(cy_test_integration_import_audio PRIVATE
        CY_AUDIO_CONTENT_DIR="${CMAKE_SOURCE_DIR}/content/audio")

    # `import_primitive` is integration for the reasons above and one more: its last case writes a
    # project to a scratch directory and cooks it three times, to prove a generated mesh is cached
    # and invalidated by the one key every other source uses. M8.a task 2.1.
    cy_add_test(
        NAME import_primitive
        KIND integration
        SOURCES "${tests_dir}/test_primitive.cpp"
        DEPENDENCIES cy::import cy::core-assets)

    # `import_obj` is integration for the reasons above: a quad is welded, tangent-generated and run
    # through three optimisers, and the determinism case imports the same file twice to compare
    # every byte. M8.a tasks 3.2, 3.3 and 3.4.
    cy_add_test(
        NAME import_obj
        KIND integration
        SOURCES "${tests_dir}/test_obj.cpp"
        DEPENDENCIES cy::import cy::core-assets)

    # `import_input`: input maps cooked against their identity manifests, installed into an input
    # server and played, and cached by the one key — M11.e, `input-and-actions`' "Input assets and
    # cooking". Integration because its last case cooks a project on disk four times.
    cy_add_test(
        NAME import_input
        KIND integration
        SOURCES "${tests_dir}/test_input_map.cpp"
        DEPENDENCIES cy::import cy::core-assets cy::servers-input
        DEFINITIONS "CY_INPUT_MAP_CASES=\"${tests_dir}/data/input_map_cases.txt\"")

    cy_add_test(
        NAME import_pipeline
        KIND integration
        SOURCES "${tests_dir}/test_pipeline.cpp" "${tests_dir}/test_live_texture.cpp"
        # `test_live_texture.cpp` follows an edited source through to the material instances that
        # sample it, so it reaches the renderer's texture reloader on the null device.
        DEPENDENCIES cy::import cy::core-assets cy::core-jobs cy::rendering-pipeline cy::rhi-null)
endfunction()

cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL cy_import_declare_tests)
