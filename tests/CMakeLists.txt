find_package(Qt6 REQUIRED COMPONENTS Core Test)

function(kmm_add_qt_test test_name)
    cmake_parse_arguments(KMM_TEST "" "" "SOURCES;LIBS" ${ARGN})

    add_executable(${test_name}
        ${KMM_TEST_SOURCES}
    )

    target_include_directories(${test_name} PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_link_libraries(${test_name} PRIVATE
        Qt6::Core
        Qt6::Test
        ${KMM_TEST_LIBS}
    )

    add_test(NAME ${test_name} COMMAND ${test_name})
    set_tests_properties(${test_name} PROPERTIES LABELS "core;persistence")
endfunction()

kmm_add_qt_test(kmm-models-smoke-test
    SOURCES
        models_smoke_test.cpp
)

kmm_add_qt_test(kmm-macro-validator-test
    SOURCES
        macro_validator_test.cpp
        ${CMAKE_SOURCE_DIR}/src/core/MacroValidator.cpp
)

kmm_add_qt_test(kmm-template-library-test
    SOURCES
        template_library_test.cpp
        ${CMAKE_SOURCE_DIR}/src/core/TemplateLibrary.cpp
)

kmm_add_qt_test(kmm-manifest-manager-test
    SOURCES
        manifest_manager_test.cpp
        ${CMAKE_SOURCE_DIR}/src/core/ManifestManager.cpp
        ${CMAKE_SOURCE_DIR}/src/core/MacroText.cpp
)

kmm_add_qt_test(kmm-macro-text-test
    SOURCES
        macro_text_test.cpp
        ${CMAKE_SOURCE_DIR}/src/core/MacroText.cpp
)

kmm_add_qt_test(kmm-import-export-test
    SOURCES
        import_export_test.cpp
        ${CMAKE_SOURCE_DIR}/src/core/ImportExport.cpp
        ${CMAKE_SOURCE_DIR}/src/core/MacroText.cpp
)

kmm_add_qt_test(kmm-database-test
    SOURCES
        database_test.cpp
        ${CMAKE_SOURCE_DIR}/src/persistence/Database.cpp
    LIBS
        ${SQLITE_LINK_LIB}
)

kmm_add_qt_test(kmm-project-manager-test
    SOURCES
        project_manager_test.cpp
        ${CMAKE_SOURCE_DIR}/src/core/ProjectManager.cpp
        ${CMAKE_SOURCE_DIR}/src/persistence/Database.cpp
    LIBS
        ${SQLITE_LINK_LIB}
)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
kmm_add_qt_test(kmm-project-explorer-test
    SOURCES
        project_explorer_test.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/ProjectExplorer.h
        ${CMAKE_SOURCE_DIR}/src/ui/ProjectExplorer.cpp
        ${CMAKE_SOURCE_DIR}/src/core/ProjectManager.cpp
        ${CMAKE_SOURCE_DIR}/src/persistence/Database.cpp
    LIBS
        Qt6::Widgets
        ${SQLITE_LINK_LIB}
)
set_tests_properties(kmm-project-explorer-test PROPERTIES
    LABELS "ui"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
