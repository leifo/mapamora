# Mapamora

*For the love of ideas.*

[![Build Mapamora](https://github.com/leifo/mapamora/actions/workflows/build.yml/badge.svg?branch=m0.8-deployment)](https://github.com/leifo/mapamora/actions/workflows/build.yml?query=branch%3Am0.8-deployment)

Mapamora is a lightweight desktop mind map application built with C++20 and Qt 6 Widgets.
It works directly with **FreeMind 1.0.1** `.mm` files. No Java installation or file
conversion is required. The interface is currently in German.

## Portable desktop packages · 0.8.0

**Windows** ships with an application icon, file and build version, a German quick start and a separate unsigned MSIX for IT. The About dialog identifies the build, Git commit and settings location.

Open several maps together from the file picker, command line or by dropping them on the window. Each tab retains its own zoom, selection and undo history. Reopening an existing path selects its tab and keeps unsaved changes. Settings control the initial zoom, wheel behaviour, leaf deletion prompts and window geometry.

Drag a branch onto a node to move it. Drop near its upper or lower edge to place a sibling. Hold Ctrl to copy. Use Alt+I followed by ! or 0–9 to mark nodes. Search includes folded branches and hyperlink targets without changing saved folding. **Aa** opens the formatting menu for one or more selected nodes.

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
| Internal hyperlink to the second selected node | Alt+L |
| Set a file link using the file picker | Ctrl+Shift+K |
| Remove all icons while the icon menu is open | Delete |
| Bold, italic | Ctrl+B, Ctrl+I |
| Custom text colour | Alt+Shift+F |
| Switch tabs | Ctrl+Page Up / Page Down or Ctrl+Shift+Tab / Ctrl+Tab |
| Close tab, preferences | Ctrl+W, Ctrl+Comma |
| Preferences file and build information | Menu → Über Mapamora |
| Help or fullscreen | F1 or F11 |

## Portable Windows build

1. Open [Actions for this branch](https://github.com/leifo/mapamora/actions/workflows/build.yml?query=branch%3Am0.8-deployment).
2. Sign in to GitHub and select a successful run. Under **Artifacts**, download
   the **Mapamora-…-Windows-x64-Portable-…** ZIP.
3. Extract the complete folder and run **Mapamora.exe**. Leave the DLLs and
   the plugins folder next to the executable. These builds are unsigned.

Every branch push builds and tests the Windows x64 app. The runner also opens
the sample with the packaged executable. A newer push on the same branch
supersedes a pending build. Artifacts expire after 30 days.
macOS (Apple Silicon) and Linux (x64) packages are enabled only on
`main` starting with project version 0.3.0.

### Taking settings with you

Settings use Mapamora.ini in the per-user app config directory. For a USB drive,
create an empty `portable.flag` file next to the executable before starting.
Preferences are then saved to `settings/Mapamora.ini` in that writable folder.
The environment variable `MAPAMORA_SETTINGS_DIR` takes precedence over both.

The `IT` folder is optional. Its unsigned MSIX declares a file association for
`.mm`. It is a packaging input for administrators. Use the regular portable
executable to run without installation.

## Scope

Mapamora focuses on plain text, both branch directions, folding, priority icons
and warning symbols. Rich labels are displayed as plain text. Rich formatting,
notes, plugin data and manually positioned branches may look different or
be hidden. The application rejects other map versions, DTDs and external
entities. It does not execute embedded scripts.

The editor changes selected XML ranges and preserves untouched elements.
Only plain labels can be edited. Arrow geometry is computed for display.
Internal `#ID` links navigate within the map. Web and email addresses
open externally only after confirmation. A link to another local .mm file
opens in Mapamora after confirmation. Other file links remain stored without
launching an external application.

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

To stage the portable folder run the following in PowerShell 7 from the
project root after the Release build. Use a clean dist directory.

```powershell
.\scripts\package-windows.ps1 -SkipMsix
```

Omit `-SkipMsix` to also create and unpack a test MSIX with the Windows SDK.
The version uses the project version and GitHub run number (0 for local builds).
The default publisher is `CN=Mapamora Preview`. Set `-MsixPublisher` to the
certificate subject for your own signing pipeline. CI signs nothing, stores
no signing keys and compares the unpacked content against the portable files.
This is a packaging test. No MSIX installation is performed.

### Linux and macOS

Use GCC on Linux or Xcode Command Line Tools on macOS. Set `Qt6_ROOT` to
the Qt kit directory when using a non-system installation.

```sh
preset=linux-gcc-release  # macos-arm64-release on Apple Silicon
cmake --preset "$preset"
cmake --build --preset "$preset"
ctest --preset "$preset" --output-on-failure
```

Pass `-DMAPAMORA_PACKAGE=ON` when configuring and run
`cmake --install "build/$preset" --prefix "$PWD/stage/Mapamora"` after building.
The Linux folder includes a relocatable `Mapamora` launcher and Qt runtime.
The macOS bundle declares the .mm extension as an alternate editor. The main
branch workflow applies an ad hoc signature and checks it before archiving.
Neither desktop job runs on development branches.

The example is the only map included in the repository and CI packages.
For local test maps use the ignored `samples/private/` directory.

[Qt notices](third-party/qt/README.txt) cover the bundled third-party runtime.
