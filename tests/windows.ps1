# Checks that a built CopyCan starts, records copies, saves them and opens its menu on the
# shortcut. It uses the real clipboard and keyboard.
#
#   pwsh tests/windows.ps1 .\copycan.exe
param([Parameter(Mandatory)][string]$Bin)
$ErrorActionPreference = "Stop"
$work = Join-Path ([IO.Path]::GetTempPath()) ([Guid]::NewGuid())
New-Item -ItemType Directory $work | Out-Null
$file = Join-Path $work ".clipboard_history.txt"
$real = $env:USERPROFILE
$env:USERPROFILE = $work
$app = Start-Process -FilePath (Resolve-Path $Bin) -PassThru
$env:USERPROFILE = $real
$failed = $false
function Check($what, $got, $want) {
    if ($got -ceq $want) { "ok   $what" } else { "FAIL ${what}: got [$got] want [$want]"; $script:failed = $true }
}
function Saved($line) {
    if (Test-Path $file) { ([IO.File]::ReadAllText($file) -split "`n")[$line] } else { "no file" }
}
try {
    Start-Sleep 3
    Set-Clipboard "first"; Start-Sleep 1
    Set-Clipboard "second é"; Start-Sleep 1
    Check "still running" $app.HasExited $false
    Check "newest first" (Saved 2) "second é"
    Check "older second" (Saved 5) "first"

    Add-Type -AssemblyName System.Windows.Forms
    [Windows.Forms.SendKeys]::SendWait("^+v"); Start-Sleep 1
    [Windows.Forms.SendKeys]::SendWait("{DOWN}{DOWN}{DOWN}{ENTER}"); Start-Sleep 1
    # A disabled title is still a stop for the arrow keys on Windows, so: title, 1, 2.
    Check "picked text is on the clipboard" (Get-Clipboard -Raw) "first"
    Check "picked text is first" (Saved 2) "first"
} finally {
    if (-not $app.HasExited) { Stop-Process -Id $app.Id }
}
if ($failed) { exit 1 }
