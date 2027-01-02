# Installs the example on Windows, starts it, installs it again and takes it away.
# For CI, or a computer that does not have the example.
#   pwsh install.ps1 "Ichor Hello 0.1.0 Setup.exe"
param([string]$Setup)
$ErrorActionPreference = 'Stop'
$id = 'com.ichorframework.hello'
$to = "$env:LOCALAPPDATA\Programs\$id"
$link = "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\Ichor Hello.lnk"
$key = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\$id"
$app = $null

function Is($ok, $what) { if (!$ok) { throw "not so: $what" }; "ok    $what" }
function Run($exe, $arguments) {
    $p = Start-Process $exe -ArgumentList $arguments -PassThru
    if (!$p.WaitForExit(60000)) { $p.Kill(); throw "$exe did not end" }
    $p.ExitCode
}
function Gone { !(Test-Path $to) -and !(Test-Path $link) -and !(Test-Path $key) }

Is (Gone) 'nothing is there before'
try {
    Is ((Run $Setup '/S') -eq 0) 'it installs'
    Is ((Test-Path "$to\Ichor Hello.exe") -and (Test-Path "$to\assets\drop.png")) 'the files are there'
    $known = Get-ItemProperty $key
    Is ($known.DisplayName -eq 'Ichor Hello' -and $known.DisplayVersion -eq '0.1.0') 'Windows lists it among the apps'

    Start-Process $link
    Start-Sleep 6
    $app = Get-Process 'Ichor Hello' -ErrorAction SilentlyContinue
    Is ($app -and $app.Path -eq "$to\Ichor Hello.exe" -and $app.MainWindowHandle -ne 0) 'the Start menu opens it'

    Is ((Run $Setup '/S') -ne 0) 'it does not install over an app that is open'
    Is (!$app.HasExited -and (Test-Path "$to\Ichor Hello.exe") -and (Test-Path "$to\assets\drop.png") -and (Test-Path $key)) 'the open app is still whole'
    $app.CloseMainWindow() | Out-Null
    Is ($app.WaitForExit(5000)) 'the app closes'

    Set-Content "$to\mine.txt" 'not from the installer'
    Is ((Run $Setup '/S') -eq 0) 'it installs again'
    Is ((Get-Content "$to\mine.txt") -eq 'not from the installer') 'a file of somebody else stays'
    Remove-Item "$to\mine.txt"

    # It copies itself away and goes on from there, so its own end says nothing.
    Run "$to\uninstall.exe" '/S' | Out-Null
    for ($i = 0; $i -lt 50 -and !(Gone); $i++) { Start-Sleep -Milliseconds 200 }
    Is (Gone) 'nothing is left after'
} finally {
    if ($app -and !$app.HasExited) { Stop-Process $app }
}
