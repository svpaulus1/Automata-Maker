cmake_minimum_required(VERSION 3.21)
# The version of the app: Help > About and the name of the package use it too.
project(AutomataMaker VERSION 0.3.0 LANGUAGES CXX)
if(WIN32)
    enable_language(RC)                         # for the icon
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(MSVC)
    # The sources (and the library) contain ε, → and friends in UTF-8.
    add_compile_options(/utf-8 /permissive- /bigobj /W3)
else()
    add_compile_options(-Wall -Wextra)
endif()

#------------------------------------------------------------------------------
# The automata library (header-only), a git submodule
#------------------------------------------------------------------------------
set(AUTOMATA_LIBRARY_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/Automata-Library")
if(NOT EXISTS "${AUTOMATA_LIBRARY_DIR}/include/automata.h")
    message(FATAL_ERROR
        "The automata library is missing from ${AUTOMATA_LIBRARY_DIR}.\n"
        "Run:  git submodule update --init")
endif()
add_library(automata INTERFACE)
target_include_directories(automata SYSTEM INTERFACE "${AUTOMATA_LIBRARY_DIR}/include")

#------------------------------------------------------------------------------
# Core: machines, runs and conversions.  No Qt.
#------------------------------------------------------------------------------
add_library(core STATIC
    src/core/bridge.cpp     src/core/bridge.h
    src/core/examples.cpp   src/core/examples.h
    src/core/grammar.cpp    src/core/grammar.h
    src/core/latex.cpp      src/core/latex.h
    src/core/layout.cpp     src/core/layout.h
    src/core/model.cpp      src/core/model.h
    src/core/shorthand.cpp  src/core/shorthand.h)
target_include_directories(core PUBLIC src/core)
target_link_libraries(core PRIVATE automata)

#------------------------------------------------------------------------------
# GUI
#------------------------------------------------------------------------------
find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)
set(CMAKE_AUTOMOC ON)

add_library(gui STATIC
    src/gui/canvas.cpp      src/gui/canvas.h
    src/gui/documenttab.cpp src/gui/documenttab.h
    src/gui/grammartab.cpp  src/gui/grammartab.h
    src/gui/help.cpp        src/gui/help.h
    src/gui/machinetab.cpp  src/gui/machinetab.h
    src/gui/mainwindow.cpp  src/gui/mainwindow.h
    src/gui/regextab.cpp    src/gui/regextab.h
    src/gui/runbar.cpp      src/gui/runbar.h
    src/gui/steptable.cpp   src/gui/steptable.h
    src/gui/storage.cpp     src/gui/storage.h
    src/gui/tape.cpp        src/gui/tape.h
    src/gui/theme.cpp       src/gui/theme.h
    src/gui/treeview.cpp    src/gui/treeview.h)
target_include_directories(gui PUBLIC src/gui)
target_link_libraries(gui PUBLIC core Qt6::Widgets)
target_compile_definitions(gui PUBLIC APP_VERSION="${PROJECT_VERSION}")
qt_add_resources(gui icon PREFIX "/" BASE windows FILES windows/automata-maker.ico)

# On Windows, copy the Qt DLLs next to an executable so that it starts from
# Visual Studio or Explorer.
if(WIN32)
    find_program(WINDEPLOYQT windeployqt HINTS "${Qt6_DIR}/../../../bin")
endif()
function(deploy_qt target)
    if(WIN32 AND WINDEPLOYQT)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${WINDEPLOYQT}" --no-translations "$<TARGET_FILE:${target}>" VERBATIM)
    endif()
endfunction()

add_executable(AutomataMaker WIN32 MACOSX_BUNDLE src/main.cpp)
if(WIN32)
    target_sources(AutomataMaker PRIVATE windows/automata-maker.rc)
endif()
target_link_libraries(AutomataMaker PRIVATE gui)
deploy_qt(AutomataMaker)
include(cmake/Package.cmake)

#------------------------------------------------------------------------------
# Tests: GoogleTest, run by CTest
#------------------------------------------------------------------------------
option(AUTOMATA_BUILD_TESTS "Build the tests" ON)
if(AUTOMATA_BUILD_TESTS)
    enable_testing()
    # Use an installed GoogleTest if there is one, otherwise download it.
    find_package(GTest QUIET)
    if(NOT GTest_FOUND)
        include(FetchContent)
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)      # match Qt on MSVC
        set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG        v1.14.0)
        FetchContent_MakeAvailable(googletest)
    endif()
    include(GoogleTest)

    add_executable(test_core tests/test_core.cpp)
    target_link_libraries(test_core PRIVATE core automata GTest::gtest_main)
    gtest_discover_tests(test_core)

    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(test_gui tests/test_gui.cpp)
    target_link_libraries(test_gui PRIVATE gui GTest::gtest Qt6::Test)
    deploy_qt(test_gui)
    if(WIN32)                                   # a test looks for the icon in it
        add_dependencies(test_gui AutomataMaker)
        target_compile_definitions(test_gui PRIVATE APP_FILE="$<TARGET_FILE:AutomataMaker>")
    endif()
    gtest_discover_tests(test_gui PROPERTIES TIMEOUT 60)
endif()
