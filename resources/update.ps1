<#
.SYNOPSIS
    Installs a downloaded Shell utility release over the installed one.

.DESCRIPTION
    Written to %TEMP%\Shell_Utility_update and started by Shell utility (AppUpdater),
    which quits right after. Waits for it to exit, runs the release's own
    install.ps1 (same as a manual install) and starts the new version.
    Errors are shown in a message box, there is no console window.
#>
param(
    [Parameter(Mandatory)][string]$PackageDir,
    [Parameter(Mandatory)][string]$WorkDir,
    [Parameter(Mandatory)][int]$WaitPid
)

$ErrorActionPreference = "Stop"

$appName = "Shell utility"
$popup   = New-Object -ComObject WScript.Shell

try
{
    # Files of the running version are in use until it has exited
    $process = Get-Process -Id $WaitPid -ErrorAction SilentlyContinue
    if ($process -and -not $process.WaitForExit(30000))
    {
        throw "$appName did not close."
    }

    & (Join-Path $PackageDir "install.ps1")

    Start-Process (Join-Path $env:LOCALAPPDATA "Programs\Shell utility\bin\Shell_Utility.exe")
}
catch
{
    $popup.Popup("Update failed: $($_.Exception.Message)`n`nThe downloaded release is in:`n$PackageDir`n(install it with install.cmd)", 0, $appName, 0x10) | Out-Null
    exit 1
}

# Downloaded files are not needed any more (AppUpdater starts this script
# with the working directory outside WorkDir)
Remove-Item $WorkDir -Recurse -Force -ErrorAction SilentlyContinue
