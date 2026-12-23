<#
.SYNOPSIS
    Builds the Windows release zip of Shell utility.

.DESCRIPTION
    Builds the "release" CMake preset, deploys it with the Qt and MinGW DLLs
    and writes release\Shell_Utility-v<version>-win64.zip. The zip holds one
    folder with bin\, plugins\ and the per-user installer (install.cmd).

    The GitHub workflow (.github/workflows/release.yml) runs this script for a
    version tag, adds the Linux AppImage and latest.json and drafts the release.

.PARAMETER QtInstallDir
    Root of the Qt installation (same as QT_INSTALL_DIR in CMakePresets.json).
    Empty: Qt, CMake, Ninja and MinGW are already on PATH (GitHub workflow).
#>
param(
    [string]$QtInstallDir = "C:/Qt"
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot

if ($QtInstallDir)
{
    $env:PATH = "$QtInstallDir/6.10.1/mingw_64/bin;$QtInstallDir/Tools/mingw1310_64/bin;$QtInstallDir/Tools/Ninja;$QtInstallDir/Tools/CMake_64/bin;$env:PATH"
}

function Invoke-Step([string]$name, [scriptblock]$command)
{
    Write-Host "==> $name" -ForegroundColor Cyan
    & $command
    if ($LASTEXITCODE -ne 0) { throw "$name failed (exit code $LASTEXITCODE)" }
}

$cmakeLists = Get-Content (Join-Path $root "CMakeLists.txt") -Raw
if ($cmakeLists -notmatch 'project\(Shell_Utility VERSION ([0-9.]+)') { throw "Version not found in CMakeLists.txt" }
$version  = $Matches[1]
$name     = "Shell_Utility-v$version"
$outDir   = Join-Path $root "release"
$stageDir = Join-Path $outDir "staging/$name"
$zipPath  = Join-Path $outDir "$name-win64.zip"

Push-Location $root
try
{
    if ($QtInstallDir) { Invoke-Step "Configure" { cmake --preset release } }
    else { Invoke-Step "Configure" { cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ } }
    Invoke-Step "Build" { cmake --build build/release }

    if (Test-Path (Join-Path $outDir "staging")) { Remove-Item (Join-Path $outDir "staging") -Recurse -Force }
    New-Item -ItemType Directory -Force $stageDir | Out-Null

    # Qt deploy step requires an absolute prefix
    Invoke-Step "Deploy" { cmake --install build/release --prefix $stageDir }
    if (-not (Test-Path (Join-Path $stageDir "bin/Shell_Utility.exe"))) { throw "Deploy did not produce bin/Shell_Utility.exe" }

    Copy-Item scripts/install.ps1, scripts/install.cmd, resources/icons/app_icon.ico, LICENSE, THIRD_PARTY.md, licenses/GPL-3.0.txt, licenses/Tabler-Icons-MIT.txt $stageDir

    @"
Shell utility v$version

Install: double-click install.cmd
  Installs the tool for your Windows user (no administrator rights needed)
  and adds Desktop and Start menu shortcuts. Installing a newer version
  replaces the old one. Uninstall it in Settings > Apps.

Without installing: start bin\Shell_Utility.exe
  Keep the folder structure as it is (bin and plugins belong together).

On first start Windows may show "Windows protected your PC", because the
tool is not code-signed. Click "More info" and then "Run anyway".
"@ | Set-Content -Path (Join-Path $stageDir "README.txt") -Encoding UTF8

    Compress-Archive -Path $stageDir -DestinationPath $zipPath -Force
    Remove-Item (Join-Path $outDir "staging") -Recurse -Force

    Write-Host "Done: $zipPath" -ForegroundColor Green
}
finally
{
    Pop-Location
}
