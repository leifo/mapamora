# Create machine-local CMake presets without modifying global environment or PATH.
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$QtRoot)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $QtRoot).Path
if (!(Test-Path -LiteralPath (Join-Path $root 'lib/cmake/Qt6/Qt6Config.cmake')) -or
    !(Test-Path -LiteralPath (Join-Path $root 'bin/Qt6Core.dll')) -or
    !(Test-Path -LiteralPath (Join-Path $root 'bin/qmake.exe'))) {
    throw 'Select the Qt shared Windows MSVC x64 desktop kit, not its parent directory.'
}
$spec = & (Join-Path $root 'bin/qmake.exe') -query QMAKE_XSPEC
if ($LASTEXITCODE -ne 0 -or $spec -notmatch '^win32-msvc') {
    throw 'Qt kit is not MSVC. Select the x64 MSVC desktop kit.'
}
$project = Split-Path -Parent $PSScriptRoot
$file = Join-Path $project 'CMakeUserPresets.json'
if (Test-Path -LiteralPath $file) {
    throw "Local presets already exist: $file. They were not changed. Edit or back them up before recreating."
}
$configure = @()
$build = @()
$test = @()
foreach ($config in @('debug','release')) {
    $base = "windows-msvc-$config"
    $name = "windows-local-$config"
    $configure += @{
        name = $name
        displayName = "Windows x64 MSVC (local Qt) - $config"
        inherits = $base
        cacheVariables = @{ Qt6_ROOT = $root; Qt6_DIR = (Join-Path $root 'lib/cmake/Qt6') }
    }
    $build += @{ name = $name; inherits = $base; configurePreset = $name }
    $test += @{ name = $name; inherits = $base; configurePreset = $name }
}
$presets = @{ version = 3; configurePresets = $configure; buildPresets = $build; testPresets = $test }
# UTF-8 without BOM, including Windows PowerShell 5.1.
[System.IO.File]::WriteAllText($file, (($presets | ConvertTo-Json -Depth 10) + [Environment]::NewLine), [System.Text.UTF8Encoding]::new($false))
Write-Host "Created ignored local presets: $file"
Write-Host 'Open mapamora.code-workspace or the repository folder in VS Code.'
Write-Host 'Select windows-local-debug in CMake Tools; configure, build all, then F5.'
