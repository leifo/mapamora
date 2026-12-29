# Mapamora

*For the love of ideas.*

[![Build Mapamora](https://github.com/leifo/mapamora/actions/workflows/build.yml/badge.svg?branch=m0.7-tabs)](https://github.com/leifo/mapamora/actions/workflows/build.yml?query=branch%3Am0.7-tabs)

Mapamora is a lightweight desktop mind map application built with C++20 and Qt 6 Widgets.
It works directly with **FreeMind 1.0.1** `.mm` files. No Java installation or file
conversion is required. The interface is currently in German.

## Maps in tabs and preferences · 0.7.0

Open several maps together from the file picker, command line or by dropping them on the window. Each tab retains its own zoom, selection and undo history. Reopening an existing path selects its tab and keeps unsaved changes. Settings control the initial zoom, wheel behaviour, leaf deletion prompts and window geometry. They are stored in Mapamora.ini in the per-user app config directory. Set MAPAMORA_SETTINGS_DIR to override the directory.

Drag a branch to move it, or hold Ctrl to copy it. Use Alt+I followed by ! or 0–9 to mark nodes. Search includes folded branches and hyperlink targets. **Aa** opens the formatting menu for one or more selected nodes.

Try [samples/Ideen.mm](samples/Ideen.mm) or drag a copy of your own map onto the window.
By default each map fits the window once when opened. Editing, folding and resizing keep the zoom level.

| Action | Shortcut |
| --- | --- |
| New, open, save, save as | Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S |
| Edit a plain label or replace it | F2 or start typing |
| Insert a child or sibling | Insert or Enter |
| Insert a sibling before the selected node | Shift+Enter |
| Accept, cancel, add a line break in the editor | Enter, Esc, Shift+Enter |
| Delete a node or branch | Delete |
| Undo or redo | Ctrl+Z or Ctrl+Y |
| Set a hyperlink or clear it by deleting the address | Ctrl+K |
| Follow a hyperlink | Ctrl+Enter |
| Draw a directed arrow | Click the source, Ctrl+click the target, then press Ctrl+L |
| Remove an arrow | Right-click either endpoint and choose **Pfeil entfernen** |
| Fit once or reset to 100% | Ctrl+0 or Ctrl+1 |
| Move between nodes, return to the root | Arrow keys, Home |
| Fold or unfold a branch | Space or double-click a node |
| Zoom or pan | Mouse wheel or drag the background |
| Cut a branch, copy selected branches, paste | Ctrl+X, Ctrl+C, Ctrl+V |
| Copy just the label, paste a text outline | Ctrl+Shift+C, Ctrl+Shift+V |
| Reorder siblings on the same side | Ctrl+Up or Ctrl+Down |
| Choose an icon, remove the last icon | Alt+I, Backspace |
| Search, next match, previous match | Ctrl+F, Ctrl+G or F3, Shift+F3 |
| Internal hyperlink to the second selected node | Ctrl+Shift+K |
| Bold, italic | Ctrl+B, Ctrl+I |
| Custom text colour | Alt+Shift+F |
| Switch tabs | Ctrl+Page Up / Page Down or Ctrl+Shift+Tab / Ctrl+Tab |
| Close tab, preferences | Ctrl+W, Ctrl+Comma |
| Help or fullscreen | F1 or F11 |

## Portable Windows build

1. Open [Actions for this branch](https://github.com/leifo/mapamora/actions/workflows/build.yml?query=branch%3Am0.7-tabs).
2. Sign in to GitHub and select a successful run. Under **Artifacts**, download
   the **Mapamora-…-Windows-x64-Portable-…** ZIP.
3. Extract the complete folder and run **Mapamora.exe**. Leave the DLLs and
   the plugins folder next to the executable. These builds are unsigned.

Every branch push builds and tests the Windows x64 app. The runner also opens
the sample with the packaged executable. A newer push on the same branch
supersedes a pending build. Artifacts expire after 30 days.
macOS (Apple Silicon) and Linux (x64) packages are enabled only on
`main` starting with project version 0.3.0.

## Scope

Mapamora focuses on plain text, both branch directions, folding, priority icons
and warning symbols. Rich labels are displayed as plain text. Rich formatting,
notes, plugin data and manually positioned branches may look different or
be hidden. The application rejects other map versions, DTDs and external
entities. It does not execute embedded scripts.

The editor changes selected XML ranges and preserves untouched elements.
Only plain labels can be edited. Arrow geometry is computed for display.
Internal `#ID` links navigate within the map. Web and email addresses
open externally only after confirmation.

Folding is saved with the map. Saving over an existing file creates a
`.mm.bak` copy of the previous contents. Each changed save replaces that
backup. If another program has changed the file, use **Save as** with a new name.
Keep an independent backup of important maps while testing the editor.

## Build from source

Use Qt 6.5 or later with Widgets, CMake 3.22 or later, Ninja and a C++20 compiler.
For VS Code, open `mapamora.code-workspace` with C/C++ and CMake Tools.
Choose the matching configure and build presets, build all targets and run
the example configuration with F5. The packaged builds use Qt 6.12.1.

### Windows x64

Install Visual Studio 2022 or its Build Tools with Desktop development with C++,
the Windows SDK and the MSVC x64 Qt desktop kit. Adjust the Qt path as needed.

```powershell
.\scripts\build-windows.ps1 -QtRoot 'C:\Qt\6.12.1\msvc2022_64' -Configuration Release
.\build\windows-msvc-release\mapamora.exe .\samples\Ideen.mm
```

### Linux and macOS

Use GCC on Linux or Xcode Command Line Tools on macOS. Set `Qt6_ROOT` to
the Qt kit directory when using a non-system installation.

```sh
preset=linux-gcc-release  # macos-arm64-release on Apple Silicon
cmake --preset "$preset"
cmake --build --preset "$preset"
ctest --preset "$preset" --output-on-failure
```

The example is the only map included in the repository and CI packages.
For local test maps use the ignored `samples/private/` directory.

[Qt notices](third-party/qt/README.txt) cover the bundled third-party runtime.
