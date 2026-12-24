#------------------------------------------------------------------------------
# Packaging: "cpack" makes a zip of the app.  On Windows the zip also has the
# Qt and Visual C++ DLLs, so it runs on a PC without Qt or a compiler.
#------------------------------------------------------------------------------
install(TARGETS AutomataMaker RUNTIME DESTINATION . BUNDLE DESTINATION .)
install(FILES LICENSE DESTINATION . RENAME LICENSE.txt)
install(DIRECTORY licenses DESTINATION .)

if(WIN32)
    # The debug DLLs of Visual C++ only exist on PCs with Visual Studio.
    install(CODE [[
        if("$<CONFIG>" STREQUAL "Debug")
            message(FATAL_ERROR "A Debug build does not run on other PCs. Package a Release build.")
        endif()]])

    if(MSVC)
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
        include(InstallRequiredSystemLibraries)
        install(CODE [[
            if(NOT EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/vcruntime140.dll")
                message(FATAL_ERROR "CMake did not find the Visual C++ DLLs. Use the CMake that comes with Visual Studio.")
            endif()]])
    endif()

    install(CODE "set(WINDEPLOYQT \"${WINDEPLOYQT}\")")
    install(CODE [[
        execute_process(
            COMMAND "${WINDEPLOYQT}" --no-translations --no-compiler-runtime
                    "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/$<TARGET_FILE_NAME:AutomataMaker>"
            RESULT_VARIABLE result OUTPUT_QUIET)
        if(NOT result EQUAL 0)
            message(FATAL_ERROR "windeployqt (${WINDEPLOYQT}) failed: ${result}")
        endif()]])
endif()

string(TOLOWER "${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}" platform)
string(REPLACE "amd64" "x64" platform "${platform}")
set(CPACK_PACKAGE_FILE_NAME "AutomataMaker-${PROJECT_VERSION}-${platform}")
set(CPACK_PACKAGE_DIRECTORY "${PROJECT_BINARY_DIR}/package")
if(WIN32)
    set(CPACK_GENERATOR ZIP)
else()
    set(CPACK_GENERATOR TGZ)
endif()
include(CPack)
