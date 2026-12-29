# Local development helper; use a normal PowerShell. No administrator privileges.
[CmdletBinding()]
param(
    [string]$QtRoot = $env:Qt6_ROOT,
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Debug',
    [switch]$Clean
)
$ErrorActionPreference = 'Stop'
if (-not $QtRoot) { throw 'Specify -QtRoot with the MSVC x64 Qt kit directory (not the Qt parent directory).' }
$QtRoot = (Resolve-Path -LiteralPath $QtRoot).Path
if (-not (Test-Path -LiteralPath (Join-Path $QtRoot 'lib/cmake/Qt6/Qt6Config.cmake'))) {
    throw "Qt6Config.cmake not found in $QtRoot. Select the MSVC x64 Qt desktop kit."
}
$project = Split-Path -Parent $PSScriptRoot
$preset = 'windows-msvc-' + $Configuration.ToLowerInvariant()
Push-Location -LiteralPath $project
try {
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or $env:VSCMD_ARG_TGT_ARCH -notin @('x64','amd64')) {
        $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
        if (-not (Test-Path -LiteralPath $vswhere)) { throw 'Visual Studio Installer/vswhere not found. Open an x64 Developer PowerShell instead.' }
        $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if (-not $vs) { throw 'No Visual Studio installation with x64 C++ tools found.' }
        & (Join-Path $vs 'Common7/Tools/Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64
        Set-Location -LiteralPath $project
    }
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or $env:VSCMD_ARG_TGT_ARCH -notin @('x64','amd64')) {
        throw 'Could not initialize x64 MSVC. Use x64 Developer PowerShell.'
    }
    $env:Qt6_ROOT = $QtRoot
    $env:PATH = "$(Join-Path $QtRoot 'bin');$env:PATH"
    Get-Command cmake, ninja, cl.exe | Select-Object Name, Source | Format-Table
    $build = Join-Path $project "build/$preset"
    if ($Clean -and (Test-Path -LiteralPath $build)) {
        # Only the generated directory of this preset.
        Remove-Item -LiteralPath $build -Recurse -Force
    }
    & cmake --preset $preset "-DQt6_ROOT=$QtRoot" "-DQt6_DIR=$QtRoot/lib/cmake/Qt6"
    if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed; if changing Qt kits, rerun with -Clean.' }
    & cmake --build --preset $preset
    if ($LASTEXITCODE -ne 0) { throw 'Build or Qt deployment failed.' }
    & ctest --preset $preset
    if ($LASTEXITCODE -ne 0) { throw 'CTest failed.' }
    Write-Host "Ready: $(Join-Path $build 'mapamora.exe')"
} finally {
    Pop-Location
}
