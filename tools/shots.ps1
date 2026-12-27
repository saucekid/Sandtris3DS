# Runs a script in the emulator and collects the game's own screenshots. See source/selftest.h for the commands.
#   pwsh -File tools/shots.ps1 -Script "wait 60`nshot start" -Out build/shots
# Only the Azahar started here is closed.
param([Parameter(Mandatory)][string] $Script, [string] $Out = "build/shots", [string] $Rom = "sandtris-dev.3dsx", [int] $Timeout = 80,
      [string] $Azahar = "$env:LOCALAPPDATA\Programs\Azahar\azahar-windows-msvc-2127.1.1\azahar.exe")
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot
# A copy of the emulator in build/azahar with a "user" folder beside it keeps its own card, so a game that is open meanwhile is left alone.
$user = Join-Path $env:APPDATA "Azahar"
$own = Join-Path $root "build\azahar"
if (Test-Path (Join-Path $own "user")) { $user = Join-Path $own "user"; $Azahar = Join-Path $own "azahar.exe" }
$sd = Join-Path $user "sdmc\sandtris"
New-Item -ItemType Directory -Force (Join-Path $sd "shots") | Out-Null
foreach ($f in "done.txt", "log.txt") { $p = Join-Path $sd $f; if (Test-Path $p) { Remove-Item $p } }
Get-ChildItem (Join-Path $sd "shots") -Filter *.bin | Remove-Item
Set-Content -NoNewline -Encoding ascii (Join-Path $sd "test.txt") ($Script -replace "`r", "")
for ($try = 1; ; $try++) {      # now and then the emulator's window code falls over before it has started anything
$p = Start-Process $Azahar -ArgumentList "`"$(Join-Path $root $Rom)`"" -PassThru -WindowStyle Minimized
$t0 = Get-Date; $early = $false
try {
    while (-not (Test-Path (Join-Path $sd "done.txt"))) {
        if ($p.HasExited) { "Azahar exited early"; $early = -not (Test-Path (Join-Path $sd "log.txt")); break }
        if (((Get-Date) - $t0).TotalSeconds -gt $Timeout) { "timed out"; break }
        Start-Sleep -Milliseconds 200
    }
} finally {
    if (-not $p.HasExited) { Stop-Process -Id $p.Id }
    if (-not $early -or $try -ge 12) { Remove-Item (Join-Path $sd "test.txt") }          # a normal start must not run it again
}
if (-not $early -or $try -ge 12) { break }
Start-Sleep -Milliseconds 700
}
# The emulator only notes an access to memory that is not there and goes on. A console stops with a data abort.
$bad = @(Select-String -Path (Join-Path $user "log\azahar_log.txt") -Pattern "unmapped (Read|Write)\S* @ \S+ at PC \S+" | ForEach-Object { $_.Matches[0].Value } | Group-Object)
if ($bad.Count) { "WOULD CRASH A CONSOLE: bad memory access"; $bad | Select-Object -First 10 | ForEach-Object { "  {0} x {1}" -f $_.Count, $_.Name } }
"ran {0:N1} s" -f ((Get-Date) - $t0).TotalSeconds
if (Test-Path (Join-Path $sd "log.txt")) { Get-Content (Join-Path $sd "log.txt") }
python (Join-Path $PSScriptRoot "shots.py") (Join-Path $sd "shots") (Join-Path $root $Out)
