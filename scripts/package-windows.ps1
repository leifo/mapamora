# Run on a clean Windows x64 Release build, after CTest.
[CmdletBinding()]
param(
    [string]$Build = 'build/windows-msvc-release',
    [string]$MsixPublisher = 'CN=Mapamora Preview',
    [switch]$SkipMsix
)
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
Copy-Item 'packaging/START-HIER.txt' $out
$version = (Get-Item "$out/Mapamora.exe").VersionInfo.FileVersion
if ($version -notmatch '^\d+\.\d+\.\d+\.\d+$') { throw 'Missing executable version.' }
$source = 'Local build'
if ($env:GITHUB_SHA) { $source = "https://github.com/$env:GITHUB_REPOSITORY/commit/$env:GITHUB_SHA" }
"Source: $source","Version: $version" | Set-Content "$out/BUILD.txt"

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

# Windows SDK packaging is separate from the executable's portable folder.
# No certificate or signing material is consumed by this script.
if (!$SkipMsix) {
    $bin = Join-Path ([Environment]::GetEnvironmentVariable('ProgramFiles(x86)')) 'Windows Kits/10/bin'
    $packer = Get-ChildItem "$bin/10.*/x64/makeappx.exe" -File |
        Sort-Object { [version]$_.Directory.Parent.Name } -Descending | Select-Object -First 1
    if (!$packer) { throw 'MakeAppx not found. Install the Windows SDK or use -SkipMsix.' }
    $it = Join-Path (Get-Location) 'dist/IT'
    if (Test-Path $it) { throw 'Use an empty IT output directory.' }
    New-Item -ItemType Directory -Path $it | Out-Null
    $work = Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString())
    New-Item -ItemType Directory -Path $work | Out-Null
    try {
        $src = Join-Path $work 'input'
        Copy-Item -LiteralPath $out -Destination $src -Recurse
        New-Item -ItemType Directory -Path "$src/Assets" | Out-Null
        foreach ($size in 44,50,150) {
            Copy-Item "resources/mapamora-$size.png" "$src/Assets"
        }
        [xml]$manifest = Get-Content -Raw -Encoding utf8 'packaging/AppxManifest.xml'
        $manifest.Package.Identity.SetAttribute('Version', $version)
        $manifest.Package.Identity.SetAttribute('Publisher', $MsixPublisher)
        $manifest.Save("$src/AppxManifest.xml")
        $name = "Mapamora-$version-x64.unsigned.msix"
        & $packer.FullName pack /d $src /p "$it/$name" /o /h SHA256
        if ($LASTEXITCODE -ne 0) { throw 'MakeAppx pack failed.' }
        & $packer.FullName unpack /p "$it/$name" /d "$work/check" /o
        if ($LASTEXITCODE -ne 0) { throw 'MakeAppx unpack failed.' }
        foreach ($file in (Get-ChildItem $out -File -Recurse)) {
            $rel = [IO.Path]::GetRelativePath($out, $file.FullName)
            if ((Get-FileHash "$work/check/$rel").Hash -ne (Get-FileHash $file.FullName).Hash) {
                throw "MSIX content differs from portable folder: $rel"
            }
        }
        Copy-Item 'packaging/IT.txt' "$it/README.txt"
        "$((Get-FileHash "$it/$name").Hash)  $name" | Set-Content "$it/SHA256.txt"
        Write-Host "Verified unsigned package $name"
    } finally {
        Remove-Item -LiteralPath $work -Recurse -Force
    }
}
