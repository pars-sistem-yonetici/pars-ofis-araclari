cmake_minimum_required(VERSION 3.21)
project(ParsOfisAraclari VERSION 1.5.6 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 6.5 is the floor: QStyleHints::colorScheme() arrived there.
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Svg Concurrent Network Test)
qt_standard_project_setup()   # AUTOMOC/AUTOUIC, GNUInstallDirs, sane RPATH
enable_testing()

# One source for the version number: the C++ code reads the generated header,
# the Windows resource gets it through app.rc.in.
configure_file(src/version.h.in ${CMAKE_CURRENT_BINARY_DIR}/src/version.h @ONLY)

qt_add_executable(ParsOfisAraclari WIN32 MACOSX_BUNDLE
    src/main.cpp
    src/MainWindow.h          src/MainWindow.cpp
    src/Theme.h               src/Theme.cpp
    src/Icons.h               src/Icons.cpp
    src/Program.h
    src/ProgramModel.h        src/ProgramModel.cpp
    src/ProfileRunner.h       src/ProfileRunner.cpp
    src/InstalledApps.h       src/InstalledApps.cpp
    src/Leftovers.h           src/Leftovers.cpp
    src/ProgramDelegate.h     src/ProgramDelegate.cpp
    src/DownloadRow.h         src/DownloadRow.cpp
    src/DownloadManager.h     src/DownloadManager.cpp
    src/FileVerify.h          src/FileVerify.cpp
    src/InstallerArgs.h       src/InstallerArgs.cpp
    src/DetailPane.h          src/DetailPane.cpp
    src/DeployPage.h          src/DeployPage.cpp
    src/IsoPage.h             src/IsoPage.cpp
    src/OfficeProducts.h      src/OfficeProducts.cpp
    src/OfficeUtils.h         src/OfficeUtils.cpp
    src/OfficeSetup.h         src/OfficeSetup.cpp
    src/LicensePage.h         src/LicensePage.cpp
    src/ToolsPage.h           src/ToolsPage.cpp
    src/DownloadsPage.h       src/DownloadsPage.cpp
    src/SettingsPage.h        src/SettingsPage.cpp
    src/TitleBar.h            src/TitleBar.cpp
    src/Translations.h        src/Translations.cpp
    src/UpdateChecker.h       src/UpdateChecker.cpp
    src/Ui.h
    src/Snapshot.h            src/Snapshot.cpp
)

# Everything the UI needs travels inside the binary: no loose files to lose.
qt_add_resources(ParsOfisAraclari "assets"
    PREFIX "/"
    BASE resources
    FILES
        resources/theme.qss
        resources/i18n/en_01.txt
        resources/i18n/en_02.txt
        resources/i18n/en_03.txt
        resources/i18n/en_04.txt
        resources/i18n/en_05.txt
        resources/icons/app.png
        resources/icons/check.svg
        resources/icons/check-ink.svg
        resources/icons/check-white.svg
        resources/icons/chevron-down.svg
        resources/icons/chevron-muted.svg
        resources/icons/chevron-pale.svg
        resources/icons/chevron-up.svg
        resources/icons/close.svg
        resources/icons/disc.svg
        resources/icons/download.svg
        resources/icons/drive.svg
        resources/icons/external.svg
        resources/icons/file.svg
        resources/icons/folder.svg
        resources/icons/globe.svg
        resources/icons/grid.svg
        resources/icons/key.svg
        resources/icons/refresh.svg
        resources/icons/maximize.svg
        resources/icons/microsoft.svg
        resources/icons/minimize.svg
        resources/icons/moon.svg
        resources/icons/package.svg
        resources/icons/pause.svg
        resources/icons/play.svg
        resources/icons/plus.svg
        resources/icons/restore.svg
        resources/icons/search.svg
        resources/icons/settings.svg
        resources/icons/sliders.svg
        resources/icons/sun.svg
        resources/icons/trash.svg
        resources/icons/wrench.svg
        resources/appicons/acrobat.png
        resources/appicons/appflowy.png
        resources/appicons/calibre.png
        resources/appicons/drawio.png
        resources/appicons/foxit.png
        resources/appicons/freeoffice.png
        resources/appicons/joplin.png
        resources/appicons/libreoffice.png
        resources/appicons/m365.png
        resources/appicons/marktext.png
        resources/appicons/notepadpp.png
        resources/appicons/office2016.png
        resources/appicons/office2019.png
        resources/appicons/office2019std.png
        resources/appicons/office2021.png
        resources/appicons/office2021std.png
        resources/appicons/office2024.png
        resources/appicons/office2024std.png
        resources/appicons/onlyoffice.png
        resources/appicons/openoffice.png
        resources/appicons/pdf24.png
        resources/appicons/powertoys.png
        resources/appicons/project2024.png
        resources/appicons/sharex.png
        resources/appicons/siyuan.png
        resources/appicons/sumatra.png
        resources/appicons/syncthing.png
        resources/appicons/visio2024.png
        resources/appicons/wps.png
)

# The window icon comes from the Qt resource; the Explorer/taskbar icon of the
# executable is a Windows resource compiled from app.rc.
if(WIN32)
    enable_language(RC)
    configure_file(resources/app.rc.in ${CMAKE_CURRENT_BINARY_DIR}/app.rc @ONLY)
    target_sources(ParsOfisAraclari PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/app.rc)
    # Authenticode verification of Microsoft installers (WinVerifyTrust).
    target_link_libraries(ParsOfisAraclari PRIVATE wintrust crypt32)
endif()

target_include_directories(ParsOfisAraclari PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/src)
target_link_libraries(ParsOfisAraclari PRIVATE Qt6::Widgets Qt6::Svg Qt6::Concurrent Qt6::Network)
target_compile_definitions(ParsOfisAraclari PRIVATE
    QT_NO_CAST_FROM_ASCII          # every user-visible string goes through tr() or u"..."_s
    QT_NO_FOREACH
    QT_DISABLE_DEPRECATED_UP_TO=0x060500
)
if(MSVC)
    target_compile_options(ParsOfisAraclari PRIVATE /W4 /permissive-)
else()
    target_compile_options(ParsOfisAraclari PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Unit tests: each target links only the code it exercises, so a test can run
# without the whole application (and in CI without a display).
qt_add_executable(tst_program tests/tst_program.cpp)
target_include_directories(tst_program PRIVATE src)
target_link_libraries(tst_program PRIVATE Qt6::Test)
add_test(NAME program COMMAND tst_program)

qt_add_executable(tst_updatechecker tests/tst_updatechecker.cpp
    src/UpdateChecker.cpp src/UpdateChecker.h)
target_include_directories(tst_updatechecker PRIVATE src)
target_link_libraries(tst_updatechecker PRIVATE Qt6::Test Qt6::Network)
add_test(NAME updatechecker COMMAND tst_updatechecker)

qt_add_executable(tst_leftovers tests/tst_leftovers.cpp
    src/Leftovers.cpp src/Leftovers.h)
target_include_directories(tst_leftovers PRIVATE src)
target_link_libraries(tst_leftovers PRIVATE Qt6::Test)
add_test(NAME leftovers COMMAND tst_leftovers)

qt_add_executable(tst_installerargs tests/tst_installerargs.cpp
    src/InstallerArgs.cpp src/InstallerArgs.h)
target_include_directories(tst_installerargs PRIVATE src)
target_link_libraries(tst_installerargs PRIVATE Qt6::Test)
add_test(NAME installerargs COMMAND tst_installerargs)

qt_add_executable(tst_fileverify tests/tst_fileverify.cpp
    src/FileVerify.cpp src/FileVerify.h)
target_include_directories(tst_fileverify PRIVATE src)
target_link_libraries(tst_fileverify PRIVATE Qt6::Test)
if(WIN32)
    target_link_libraries(tst_fileverify PRIVATE wintrust crypt32)
endif()
add_test(NAME fileverify COMMAND tst_fileverify)

qt_add_executable(tst_officeutils tests/tst_officeutils.cpp
    src/OfficeUtils.cpp src/OfficeUtils.h)
target_include_directories(tst_officeutils PRIVATE src)
target_link_libraries(tst_officeutils PRIVATE Qt6::Test)
add_test(NAME officeutils COMMAND tst_officeutils)

qt_add_executable(tst_downloadmanager tests/tst_downloadmanager.cpp
    src/DownloadManager.cpp src/DownloadManager.h)
target_include_directories(tst_downloadmanager PRIVATE src)
target_link_libraries(tst_downloadmanager PRIVATE Qt6::Test Qt6::Network Qt6::Gui)
add_test(NAME downloadmanager COMMAND tst_downloadmanager)

qt_add_executable(tst_theme tests/tst_theme.cpp
    src/Theme.cpp src/Theme.h)
target_include_directories(tst_theme PRIVATE src)
target_link_libraries(tst_theme PRIVATE Qt6::Test Qt6::Widgets)
add_test(NAME theme COMMAND tst_theme)

# `cmake --install build --prefix dist` produces a self-contained app:
# windeployqt / macdeployqt / the generic Linux deployer run from this script.
install(TARGETS ParsOfisAraclari
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
qt_generate_deploy_app_script(
    TARGET ParsOfisAraclari
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
