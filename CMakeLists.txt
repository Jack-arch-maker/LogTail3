cmake_minimum_required(VERSION 3.16)
project(LogTail LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(Qt6 REQUIRED COMPONENTS CorePrivate)   # QZipReader for .docx/.xlsx/.pptx/.odt
find_package(Qt6 QUIET OPTIONAL_COMPONENTS Test Pdf)

# ---- Backend (no windows/dialogs) ----
add_library(logtail_core STATIC
    src/AppSettings.cpp
    src/LogSource.cpp
    src/FileLogSource.cpp
    src/DirectoryLogSource.cpp
    src/LogSourceFactory.cpp
    src/DocumentLogSource.cpp
    src/TextExtractor.cpp
    src/RegexRule.cpp
    src/RuleSet.cpp
    src/RuleSerializer.cpp)
target_include_directories(logtail_core PUBLIC src)
target_link_libraries(logtail_core PUBLIC Qt6::Widgets PRIVATE Qt6::CorePrivate)
# Optional: show the text of PDF files (Qt PDF module). Without it PDFs are
# shown like other binaries (readable text runs only).
if(TARGET Qt6::Pdf)
    target_link_libraries(logtail_core PUBLIC Qt6::Pdf)
    target_compile_definitions(logtail_core PUBLIC LOGTAIL_HAVE_PDF)
    message(STATUS "LogTail: PDF text support enabled")
endif()

# ---- Frontend ----
add_library(logtail_gui STATIC
    src/MainWindow.cpp src/LogView.cpp src/CaptureWindow.cpp
    src/RuleEditorDialog.cpp src/SettingsDialog.cpp
    src/FindBar.cpp src/TextSearch.cpp
    src/Theme.cpp src/WelcomeWidget.cpp)
target_link_libraries(logtail_gui PUBLIC logtail_core)

# WIN32 / MACOSX_BUNDLE: a normal windowed app (no console window on Windows)
add_executable(LogTail WIN32 MACOSX_BUNDLE src/main.cpp resources/resources.qrc)
target_link_libraries(LogTail PRIVATE logtail_gui)

# ---- Backend unit tests ----
if(TARGET Qt6::Test)
    enable_testing()
    add_executable(test_core tests/test_core.cpp)
    target_link_libraries(test_core PRIVATE logtail_core Qt6::Test)
    add_test(NAME core COMMAND test_core)

    # GUI integration tests (need a display; use QT_QPA_PLATFORM=offscreen on CI)
    add_executable(test_gui tests/test_gui.cpp)
    target_link_libraries(test_gui PRIVATE logtail_gui Qt6::Test Qt6::CorePrivate)
    add_test(NAME gui COMMAND test_gui)
endif()
