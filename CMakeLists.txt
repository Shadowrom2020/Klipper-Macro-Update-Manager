cmake_minimum_required(VERSION 3.20)
project(KlipperMacroManager VERSION 1.0.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

include(CTest)

option(KMM_ENABLE_COVERAGE "Enable coverage instrumentation for GCC/Clang builds" OFF)

if(KMM_ENABLE_COVERAGE)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        add_compile_options(-O0 -g --coverage)
        add_link_options(--coverage)
    else()
        message(WARNING "KMM_ENABLE_COVERAGE is ON, but compiler '${CMAKE_CXX_COMPILER_ID}' is not supported for this coverage configuration.")
    endif()
endif()

# ── Dependencies ─────────────────────────────────────────────────────────────
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)
find_package(SQLite3 REQUIRED)
find_package(ZLIB REQUIRED)

set(SQLITE_LINK_LIB "")
if(TARGET SQLite3::SQLite3)
    set(SQLITE_LINK_LIB SQLite3::SQLite3)
elseif(TARGET SQLite::SQLite3)
    set(SQLITE_LINK_LIB SQLite::SQLite3)
elseif(DEFINED SQLite3_LIBRARIES)
    set(SQLITE_LINK_LIB ${SQLite3_LIBRARIES})
else()
    message(FATAL_ERROR "Could not determine a SQLite link target/library after find_package(SQLite3).")
endif()

# libsecret for Linux keyring (optional on other platforms)
if(UNIX AND NOT APPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(LIBSECRET libsecret-1)
    if(LIBSECRET_FOUND)
        add_compile_definitions(HAVE_LIBSECRET)
    endif()
endif()

# ── Sources ───────────────────────────────────────────────────────────────────
set(SOURCES
    src/main.cpp

    # persistence
    src/persistence/Database.cpp

    # core / domain
    src/core/ProjectManager.cpp
    src/core/MacroValidator.cpp
    src/core/ImportExport.cpp
    src/core/MacroText.cpp
    src/core/ManifestManager.cpp
    src/core/TemplateLibrary.cpp

    # platform
    src/platform/Keyring.cpp

    # github
    src/github/GitHubClient.cpp
    src/github/GitHubAuthManager.cpp
    src/github/PRWorkflow.cpp

    # ui
    src/ui/MainWindow.cpp
    src/ui/ProjectExplorer.cpp
    src/ui/MacroEditorWidget.cpp
    src/ui/KlipperHighlighter.cpp
    src/ui/PropertiesPanel.cpp
    src/ui/dialogs/NewProjectDialog.cpp
    src/ui/dialogs/NewMacroDialog.cpp
    src/ui/dialogs/ImportMacroDialog.cpp
    src/ui/dialogs/PublishDialog.cpp
    src/ui/dialogs/GitHubSettingsDialog.cpp
    src/ui/dialogs/TemplateSelectionDialog.cpp
    src/ui/dialogs/AboutDialog.cpp
    src/ui/dialogs/SelectPrintersDialog.cpp
)

set(HEADERS
    src/persistence/Database.h
    src/core/Models.h
    src/core/ProjectManager.h
    src/core/MacroValidator.h
    src/core/ImportExport.h
    src/core/ManifestManager.h
    src/core/TemplateLibrary.h
    src/platform/Keyring.h
    src/github/GitHubClient.h
    src/github/GitHubAuthManager.h
    src/github/PRWorkflow.h
    src/ui/MainWindow.h
    src/ui/ProjectExplorer.h
    src/ui/MacroEditorWidget.h
    src/ui/KlipperHighlighter.h
    src/ui/PropertiesPanel.h
    src/ui/dialogs/NewProjectDialog.h
    src/ui/dialogs/NewMacroDialog.h
    src/ui/dialogs/ImportMacroDialog.h
    src/ui/dialogs/PublishDialog.h
    src/ui/dialogs/GitHubSettingsDialog.h
    src/ui/dialogs/TemplateSelectionDialog.h
    src/ui/dialogs/AboutDialog.h
    src/ui/dialogs/SelectPrintersDialog.h
)

qt_add_resources(RESOURCES resources/resources.qrc)

# ── Executable ────────────────────────────────────────────────────────────────
qt_add_executable(klipper-macro-manager
    ${SOURCES}
    ${HEADERS}
    ${RESOURCES}
)

target_include_directories(klipper-macro-manager PRIVATE src)

target_link_libraries(klipper-macro-manager PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    ZLIB::ZLIB
    ${SQLITE_LINK_LIB}
)

if(LIBSECRET_FOUND)
    target_include_directories(klipper-macro-manager PRIVATE ${LIBSECRET_INCLUDE_DIRS})
    target_link_libraries(klipper-macro-manager PRIVATE ${LIBSECRET_LIBRARIES})
endif()

# Windows: link to Credential Manager
if(WIN32)
    set_target_properties(klipper-macro-manager PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_libraries(klipper-macro-manager PRIVATE crypt32 advapi32)
endif()

# ── Tests ─────────────────────────────────────────────────────────────────────
if(BUILD_TESTING)
    add_subdirectory(tests)

    if(KMM_ENABLE_COVERAGE)
        find_program(GCOVR_EXECUTABLE gcovr)
        if(GCOVR_EXECUTABLE)
            add_custom_target(coverage-core-persistence
                COMMAND ${CMAKE_CTEST_COMMAND} --test-dir ${CMAKE_BINARY_DIR} --output-on-failure
                COMMAND ${GCOVR_EXECUTABLE}
                    --root ${CMAKE_SOURCE_DIR}
                    --object-directory ${CMAKE_BINARY_DIR}
                    --filter ${CMAKE_SOURCE_DIR}/src/core
                    --filter ${CMAKE_SOURCE_DIR}/src/persistence
                    --exclude ${CMAKE_SOURCE_DIR}/tests
                    --exclude ${CMAKE_BINARY_DIR}
                    --txt
                    --print-summary
                    --fail-under-line 80
                WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
                COMMENT "Run tests and generate scoped core/persistence coverage report"
            )
        else()
            message(WARNING "gcovr not found. Install gcovr to enable coverage-core-persistence target.")
        endif()
    endif()
endif()

# ── Install ───────────────────────────────────────────────────────────────────
install(TARGETS klipper-macro-manager
    RUNTIME DESTINATION bin
)
install(FILES
    "${CMAKE_SOURCE_DIR}/LICENSE"
    DESTINATION share/doc/klipper-macro-manager
)
install(FILES
    "${CMAKE_SOURCE_DIR}/resources/org.klippervault.MacroUpdateManager.desktop"
    DESTINATION share/applications
)
install(FILES
    "${CMAKE_SOURCE_DIR}/resources/icons/klipper-macro-manager.png"
    DESTINATION share/icons/hicolor/256x256/apps
    RENAME org.klippervault.MacroUpdateManager.png
)

# ── CPack ─────────────────────────────────────────────────────────────────────
set(CPACK_PACKAGE_NAME "klipper-macro-manager")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_VENDOR "Jürgen Herrmann")
set(CPACK_PACKAGE_CONTACT "Jürgen Herrmann")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Jürgen Herrmann")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Klipper Macro Update Manager")
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libqt6core6, libqt6widgets6, libqt6network6, libsqlite3-0, libsecret-1-0")
include(CPack)
