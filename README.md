# Mapamora

*For the love of ideas.*

[![Build Mapamora](https://github.com/leifo/mapamora/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/leifo/mapamora/actions/workflows/build.yml?query=branch%3Amain)

Mapamora is a lightweight desktop mind map application built with C++20 and Qt 6 Widgets.
It works directly with **FreeMind 1.0.1** `.mm` files. No Java installation or file
conversion is required. The interface is currently in German.

## Viewer · 0.1 / 0.2

This branch contains the original read-only viewer (build 0.1.0).
Open a map with **Ctrl+O** or drag it onto the window. Try
[samples/Ideen.mm](samples/Ideen.mm) for a two-sided map with icons, long text
and a folded branch. Display changes last until the map is closed.

For editing and saving, see the [0.3 editor branch](https://github.com/leifo/mapamora/tree/m0.3-editor).

| Action | Shortcut |
| --- | --- |
| Fit the map to the window | Ctrl+0, 0, F or double-click the background |
| Actual size | Ctrl+1 or 1 |
| Move between nodes, return to the root | Arrow keys, Home |
| Fold or unfold a branch | Space or double-click a node |
| Zoom or pan | Mouse wheel or drag the background |
| Copy a node label | Ctrl+C |
| Help or fullscreen | F1 or F11 |

## Portable Windows build

1. Open [Actions for this branch](https://github.com/leifo/mapamora/actions/workflows/build.yml?query=branch%3Amain).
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
and warning symbols. Rich labels are displayed as plain text. Formatting,
notes, plugin data and manually positioned branches may look different or
be hidden. The application rejects other map versions, DTDs and external
entities. It does not execute embedded scripts.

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
