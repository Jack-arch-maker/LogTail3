# LogTail - Smart GUI "tail" for log files (OOAD class project)

C++17 / Qt 6 desktop application for watching log files live while debugging.

## Features (project requirements)
| Requirement | How to use it | Implemented in |
|---|---|---|
| File Selection | File > Open File (Ctrl+O), toolbar "Open File", or drag-and-drop | MainWindow, LogSourceFactory, FileLogSource |
| Auto-Load | File > Open Directory (Ctrl+Shift+O), toolbar "Auto-Load Dir". Follows the most recently modified file and switches when a newer one appears | DirectoryLogSource |
| Tailing | Automatic polling (default 500 ms), auto-scroll to bottom, file opened read-only and closed after every poll (never locked) | LogSource, FileLogSource, LogView |
| Regular Expressions | Tools > Edit Rules (Ctrl+R): add / edit / enable / reorder / remove highlight, include and exclude rules. Toolbar quick filter (Ctrl+K) | LineRule, RegexRule, RuleSet, RuleEditorDialog |
| Capture | Select text, then toolbar "Capture" (Ctrl+Shift+C) or right-click > Capture. With no selection, all visible lines are captured. The pop-out window can be searched, copied, edited and saved | CaptureWindow |

Extras: pause/resume, find bar (Ctrl+F, plain or regex), clear display, recent files, rule import/export (JSON), settings (poll interval, max lines, initial tail size, Auto-Load name filter), rules auto-saved between sessions, log rotation/truncation detection.

## User interface
LogTail opens on a start screen: choose **Single file** or **Auto-load folder**, type or browse to a path
and press **Start tailing** (recent paths are listed underneath; you can also drag a file or folder onto
the window). File > Close Log (Ctrl+W) returns to the start screen. The look and feel lives in
`src/Theme.cpp` (palette, style sheet, logo) and uses the bundled Inter and JetBrains Mono fonts in
`resources/fonts` (SIL Open Font License), so it looks the same on every platform.

## Every file type
Any file can be opened. Plain-text files are tailed directly. Other formats are shown as
readable text by a `TextExtractor` strategy (chosen by `TextExtractorFactory`) inside a
`DocumentLogSource`, which re-reads the file whenever it changes:

| Format | What is shown |
|---|---|
| PDF | Text of every page, with "--- Page N of M ---" separators (Qt PDF module) |
| Word .docx, OpenDocument .odt | Paragraph text |
| Excel .xlsx, OpenDocument .ods | Each sheet's rows, cells separated by tabs |
| PowerPoint .pptx, .odp | Slide text with "--- Slide N of M ---" separators |
| RTF | Plain text without formatting codes |
| HTML / XHTML | Page text without tags, scripts or styles |
| UTF-16 text (e.g. PowerShell logs) | Decoded text |
| Zip archives (.zip, .jar, ...) | List of entries with sizes |
| Images | Format and pixel size |
| Other binaries (.exe, .dll, ...) | File type, size and any readable strings inside |

## Build
Requires Qt 6 (Widgets and the Core private headers, e.g. qt6-base-private-dev; Test and Pdf are optional) and CMake >= 3.16.

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ./build/LogTail [file-or-directory]

Windows: open the folder in Qt Creator (or `cmake -B build -DCMAKE_PREFIX_PATH=C:/Qt/6.x.x/msvc2019_64`), build, then run `windeployqt build/LogTail.exe` to make it runnable outside Qt Creator.
macOS: `cmake -B build -DCMAKE_PREFIX_PATH=$(brew --prefix qt)`.

## Tests
    ./build/test_core     # 37 backend unit tests
    ./build/test_gui      # 9 GUI integration tests (needs a display, or QT_QPA_PLATFORM=offscreen)

## Demo
    python3 tools/demo_log_generator.py /tmp/demo-logs --rotate 20
Then open /tmp/demo-logs with "Auto-Load Dir": LogTail follows each new app-N.log as it is created.

## Layout
    src/        headers (.h: declarations) and sources (.cpp: implementation)
    tests/      QtTest unit and GUI tests
    docs/uml/   PlantUML sources and rendered UML diagrams
    tools/      demo log generator

## Design patterns
| Pattern | Type | Where |
|---|---|---|
| Factory | Creational | LogSourceFactory::create (also RuleSerializer::fromJson) |
| Singleton | Creational | AppSettings |
| Composite | Structural | RuleSet is a LineRule that contains LineRules |
| Observer | Behavioral | LogSource (subject) -> LogObserver (LogView, DirectoryLogSource) |
| Strategy | Behavioral | LineRule interface, RegexRule concrete strategy |
