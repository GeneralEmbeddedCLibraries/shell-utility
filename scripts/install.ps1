<#
.SYNOPSIS
    Installs (or uninstalls) Shell utility for the current user.

.DESCRIPTION
    Shipped in the release zip next to bin\ and plugins\; started by
    install.cmd. No administrator rights needed.

    Install:
      - copies the tool to %LOCALAPPDATA%\Programs\Shell utility
        (an older installed version is replaced)
      - creates Desktop and Start menu shortcuts (icon: app_icon.ico)
      - registers it in Settings > Apps, where it can be uninstalled

    Uninstall (-Uninstall, used by Settings > Apps):
      - removes the shortcuts, the registration and the installed files
#>
param(
    [switch]$Uninstall
)

$ErrorActionPreference = "Stop"

$appName     = "Shell utility"
$exeName     = "Shell_Utility.exe"

$uninstallRoot = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall"
$installDir  = Join-Path $env:LOCALAPPDATA "Programs\$appName"
$installExe  = Join-Path $installDir "bin\$exeName"
$installIcon = Join-Path $installDir "app_icon.ico"
$regKey      = "$uninstallRoot\Shell_Utility"
$shortcuts   = @(
    (Join-Path ([Environment]::GetFolderPath("Desktop"))  "$appName.lnk"),
    (Join-Path ([Environment]::GetFolderPath("Programs")) "$appName.lnk")
)

function Stop-IfRunning
{
    $running = Get-Process -Name ([IO.Path]::GetFileNameWithoutExtension($exeName)) -ErrorAction SilentlyContinue |
               Where-Object { $_.Path -and $_.Path.StartsWith($installDir, [StringComparison]::OrdinalIgnoreCase) }

    if ($running) { throw "$appName is running. Close it and run this again." }
}

# ---------------------------------------------------------------- uninstall
if ($Uninstall)
{
    # Started from Settings > Apps: the console closes right away, so the
    # result is shown in a message box
    $popup = New-Object -ComObject WScript.Shell

    try
    {
        Stop-IfRunning

        foreach ($lnk in $shortcuts) { if (Test-Path $lnk) { Remove-Item $lnk -Force } }
        if (Test-Path $regKey) { Remove-Item $regKey -Recurse -Force }

        # This script runs from the install folder; leave it before deleting.
        # Not $env:TEMP: it can be a short 8.3 path (C:\Users\RAZVOJ~1.USE\...)
        # that Set-Location rejects
        Set-Location -LiteralPath $env:LOCALAPPDATA
        if (Test-Path $installDir) { Remove-Item $installDir -Recurse -Force }
    }
    catch
    {
        $popup.Popup("Uninstall failed: $($_.Exception.Message)", 0, $appName, 0x10) | Out-Null
        exit 1
    }

    $popup.Popup("$appName was uninstalled.", 0, $appName, 0x40) | Out-Null
    return
}

# ---------------------------------------------------------------- install
$sourceDir = $PSScriptRoot
$sourceExe = Join-Path $sourceDir "bin\$exeName"

if (-not (Test-Path $sourceExe)) { throw "bin\$exeName not found next to this script. Unzip the whole release first." }

if ($sourceDir.TrimEnd('\') -ieq $installDir.TrimEnd('\')) { throw "Run install from the unzipped release folder, not from the installed one." }

$version = (Get-Item $sourceExe).VersionInfo.ProductVersion
Write-Host "Installing $appName $version to $installDir"

Stop-IfRunning

# Replace an older version completely (no stale DLLs or plugins)
if (Test-Path $installDir) { Remove-Item $installDir -Recurse -Force }
New-Item -ItemType Directory -Path $installDir | Out-Null

foreach ($item in @("bin", "plugins", "translations", "README.txt", "LICENSE", "THIRD_PARTY.md", "GPL-3.0.txt", "Tabler-Icons-MIT.txt", "install.ps1", "app_icon.ico"))
{
    $path = Join-Path $sourceDir $item
    if (Test-Path $path) { Copy-Item $path -Destination $installDir -Recurse -Force }
}

# Files from a downloaded zip carry the "from the internet" mark, which makes
# Windows warn on every start
Get-ChildItem $installDir -Recurse -File | Unblock-File

# Shortcuts. Their icon is the .ico file, not the exe: Explorer caches icons
# per path
$icon  = if (Test-Path $installIcon) { "$installIcon,0" } else { "$installExe,0" }
$shell = New-Object -ComObject WScript.Shell
foreach ($lnk in $shortcuts)
{
    $shortcut                  = $shell.CreateShortcut($lnk)
    $shortcut.TargetPath       = $installExe
    $shortcut.WorkingDirectory = Split-Path $installExe
    $shortcut.IconLocation     = $icon
    $shortcut.Description      = $appName
    $shortcut.Save()
}

# Explorer caches icons per path, so a replaced exe keeps showing the old
# icon; refresh the cache
try { & "$env:SystemRoot\System32\ie4uinit.exe" -show } catch { }

# Settings > Apps entry
$installedScript = Join-Path $installDir "install.ps1"
$sizeKb = [int]((Get-ChildItem $installDir -Recurse -File | Measure-Object Length -Sum).Sum / 1KB)

if (-not (Test-Path $regKey)) { New-Item -Path $regKey -Force | Out-Null }
Set-ItemProperty $regKey -Name DisplayName     -Value $appName
Set-ItemProperty $regKey -Name DisplayVersion  -Value $version
Set-ItemProperty $regKey -Name DisplayIcon     -Value $icon
Set-ItemProperty $regKey -Name Publisher       -Value "Ziga Miklosic"
Set-ItemProperty $regKey -Name InstallLocation -Value $installDir
Set-ItemProperty $regKey -Name EstimatedSize   -Value $sizeKb -Type DWord
Set-ItemProperty $regKey -Name NoModify        -Value 1 -Type DWord
Set-ItemProperty $regKey -Name NoRepair        -Value 1 -Type DWord
Set-ItemProperty $regKey -Name UninstallString -Value "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$installedScript`" -Uninstall"

Write-Host "$appName $version installed. Start it from the Desktop or Start menu shortcut." -ForegroundColor Green
