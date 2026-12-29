# Run on a clean Windows x64 Release build, after CTest.
[CmdletBinding()]
param([string]$Build = 'build/windows-msvc-release')
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$buildDir = (Resolve-Path $Build).Path
$out = Join-Path (Get-Location) 'dist/Mapamora'
if (Test-Path $out) { throw 'Package directory already exists. Use a clean staging area.' }
New-Item -ItemType Directory -Force -Path "$out/plugins/platforms","$out/plugins/styles","$out/samples" | Out-Null
Copy-Item "$buildDir/mapamora.exe" "$out/Mapamora.exe"
foreach ($file in 'Qt6Core.dll','Qt6Gui.dll','Qt6Widgets.dll','qt.conf','plugins/platforms/qwindows.dll') {
    Copy-Item -LiteralPath "$buildDir/$file" -Destination "$out/$file"
}
if (Test-Path "$buildDir/plugins/styles/qmodernwindowsstyle.dll") {
    Copy-Item "$buildDir/plugins/styles/qmodernwindowsstyle.dll" "$out/plugins/styles"
}

# Use Microsoft's app-local redistributable DLLs, never the redistributable installer.
$vswhere = Join-Path ([Environment]::GetEnvironmentVariable('ProgramFiles(x86)')) 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ installation not found.' }
$crt = Get-ChildItem "$vs/VC/Redist/MSVC/*/x64/Microsoft.VC*.CRT" -Directory |
    Where-Object { $_.FullName -notmatch 'onecore|spectre' } |
    Sort-Object FullName -Descending | Select-Object -First 1
if (!$crt) { throw 'No x64 MSVC runtime directory found.' }
Copy-Item "$($crt.FullName)/*.dll" $out
foreach ($file in 'vcruntime140.dll','vcruntime140_1.dll','msvcp140.dll') {
    if (!(Test-Path "$out/$file")) { throw "Missing $file" }
}

Copy-Item 'samples/Ideen.mm' "$out/samples"
Copy-Item 'README.md' $out
Copy-Item 'third-party/qt' "$out/Qt-notices" -Recurse
"Source: https://github.com/$env:GITHUB_REPOSITORY/commit/$env:GITHUB_SHA" | Set-Content "$out/BUILD.txt"

# Open the public example using the packaged GUI without the Qt SDK on PATH.
$env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
Remove-Item Env:QT_PLUGIN_PATH,Env:QT_QPA_PLATFORM_PLUGIN_PATH,Env:QT_QPA_PLATFORM -ErrorAction SilentlyContinue
$process = Start-Process -FilePath "$out/Mapamora.exe" -WorkingDirectory $out -ArgumentList 'samples/Ideen.mm' -PassThru
try {
    for ($i=0; $i -lt 100; ++$i) {
        Start-Sleep -Milliseconds 200
        $process.Refresh()
        if ($process.HasExited) { throw "Startup failed with code $($process.ExitCode)." }
        if ($process.MainWindowTitle -like '*Ideen.mm*Mapamora*') { break }
    }
    if ($process.MainWindowTitle -notlike '*Ideen.mm*Mapamora*') { throw 'The packaged GUI did not load Ideen.mm.' }
    Write-Host "Verified $($process.MainWindowTitle)"
    [void]$process.CloseMainWindow()
    if (!$process.WaitForExit(10000) -or $process.ExitCode -ne 0) { throw 'Unexpected GUI shutdown.' }
} finally {
    if (!$process.HasExited) { $process.Kill() }
}
$hashes = Get-ChildItem $out -File -Recurse | ForEach-Object {
    $relative = [IO.Path]::GetRelativePath($out, $_.FullName)
    "$((Get-FileHash $_.FullName -Algorithm SHA256).Hash)  $relative"
}
$hashes | Set-Content "$out/SHA256.txt"
