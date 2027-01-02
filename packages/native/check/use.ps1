# Uses the two examples on Windows as a person does: with the mouse, the keyboard and the system's dialogs.
# It moves the real pointer, so it is for CI or a computer that nobody is using.
#   pwsh use.ps1 "Ichor Hello.exe" "Ichor Notes.exe" FOLDER_FOR_PICTURES
param([string]$Hello, [string]$Notes, [string]$Out)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes, System.Windows.Forms, System.Drawing
Add-Type -Namespace Ichor -Name Win -MemberDefinition @'
[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
[DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
[DllImport("user32.dll")] public static extern void mouse_event(uint flags, uint x, uint y, uint data, UIntPtr extra);
[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr w);
[DllImport("kernel32.dll", SetLastError = true)] public static extern bool FreeConsole();
[DllImport("kernel32.dll", SetLastError = true)] public static extern bool AttachConsole(int id);
'@
[void][Ichor.Win]::SetProcessDPIAware()
$Auto = [System.Windows.Automation.AutomationElement]
$Tree = [System.Windows.Automation.TreeScope]
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path

function Picture($name) {
    $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    $i = New-Object System.Drawing.Bitmap $b.Width, $b.Height
    [System.Drawing.Graphics]::FromImage($i).CopyFromScreen(0, 0, 0, 0, $i.Size)
    $i.Save("$Out\$name.png")
}

# Everything that the app's windows say, its dialogs included.
function Parts($app) {
    $mine = New-Object System.Windows.Automation.PropertyCondition $Auto::ProcessIdProperty, $app.Id
    foreach ($w in $Auto::RootElement.FindAll($Tree::Children, $mine)) {
        $w
        $w.FindAll($Tree::Descendants, [System.Windows.Automation.Condition]::TrueCondition)
    }
}

function Wait-For($what, [scriptblock]$ready, $seconds = 15) {
    $until = (Get-Date).AddSeconds($seconds)
    while ((Get-Date) -lt $until) {
        try { $r = & $ready } catch { $r = $null }
        if ($r) { return $r }
        Start-Sleep -Milliseconds 200
    }
    Picture 'failed'
    Parts $script:app | ForEach-Object { "  $($_.Current.ControlType.ProgrammaticName) '$($_.Current.Name)' $($_.Current.AutomationId)" } | Out-Host
    throw "did not see: $what"
}

function Find($name, $type) {
    Parts $script:app | Where-Object { $_.Current.Name -eq $name -and (!$type -or $_.Current.ControlType.ProgrammaticName -eq "ControlType.$type") } | Select-Object -First 1
}

function Says($text) {
    [void](Wait-For $text { Parts $script:app | Where-Object { $_.Current.Name -like $text } })
    "ok    says: $text"
}

function Click($name, $type) {
    $r = (Wait-For "$type $name" { Find $name $type }).Current.BoundingRectangle
    [void][Ichor.Win]::SetCursorPos([int]($r.X + $r.Width / 2), [int]($r.Y + $r.Height / 2))
    Start-Sleep -Milliseconds 150
    [Ichor.Win]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 60
    [Ichor.Win]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 250
}

function Keys($keys) { [System.Windows.Forms.SendKeys]::SendWait($keys); Start-Sleep -Milliseconds 250 }

function Start-App($exe) {
    $script:app = Start-Process $exe -PassThru
    [void](Wait-For 'a window' { $script:app.Refresh(); $script:app.MainWindowHandle -ne 0 })
    [void][Ichor.Win]::SetForegroundWindow($script:app.MainWindowHandle)
    Start-Sleep 1
}

function Stop-App {
    [void]$script:app.CloseMainWindow()
    if (!$script:app.WaitForExit(5000)) { throw 'the app did not close' }
    "ok    closed with its window"
}

# The system's file dialog, once it has a field for the name.
function Dialog([scriptblock]$then) {
    $dialog = Wait-For 'the file dialog' { Parts $script:app | Where-Object { $_.Current.ClassName -eq '#32770' } | Select-Object -First 1 }
    Start-Sleep 1
    & $then
    [void](Wait-For 'the dialog to close' { !(Parts $script:app | Where-Object { $_.Current.ClassName -eq '#32770' }) })
}

try {
    'hello'
    Start-App $Hello
    Picture 'hello-start'
    Click 'Your name' 'Edit'
    Keys 'Hermes'
    Click 'Greet' 'Button'
    Says 'Hello, Hermes.*'
    Click 'Open the vault' 'Button'
    Says '*does not have the permission allow-open-vault'
    Click 'Add one' 'Button'
    Click 'Add one' 'Button'
    Says 'Count: 2'
    Click 'Latest Blood' 'Button'
    Says 'The latest Blood is *'
    Start-Sleep 2
    Picture 'hello-used'
    Stop-App

    'notes'
    $data = "$env:APPDATA\com.ichorframework.notes"
    if (Test-Path $data) { throw "$data is there already, and this would change it" }
    $files = Join-Path $Out 'files'
    New-Item -ItemType Directory -Force $files | Out-Null
    Start-App $Notes
    Says 'No notes yet.'
    Click 'A new note' 'Edit'
    Keys 'Bring wine'
    Click 'Add' 'Button'
    Says '1 note saved.'

    Click 'Export' 'Button'
    Dialog { Picture 'notes-save'; Keys '^a'; Keys "$files\out.txt"; Keys '{ENTER}' }
    Says 'Exported to out.txt.'
    if ((Get-Content -Raw "$files\out.txt") -ne "Bring wine`n") { throw 'the saved file is not the notes' }
    "ok    the file has the notes"

    # The name that the app suggests, as it is.
    $suggested = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'suggested'
    New-Item -ItemType Directory $suggested | Out-Null
    Click 'Export' 'Button'
    Dialog { Keys "$suggested"; Keys '{ENTER}'; Start-Sleep 1; Picture 'notes-suggested'; Keys '%n'; Keys '^a'; Keys 'notes'; Keys '{ENTER}' }
    Says 'Exported to notes.txt.'
    if (!(Test-Path "$suggested\notes.txt")) { throw 'the file has no .txt' }
    Remove-Item -Recurse $suggested
    "ok    the file has its .txt"

    [IO.File]::WriteAllText("$files\in.txt", "From a file`nZo$([char]0xEB) too`n")
    Click 'Import' 'Button'
    Dialog { Picture 'notes-open'; Keys "$files\in.txt"; Keys '{ENTER}' }
    Says '3 notes saved.'
    Says "Zo$([char]0xEB) too"

    Click 'Import' 'Button'
    Dialog { Keys '{ESC}' }
    Says 'Nothing imported.'
    Picture 'notes-used'
    Stop-App

    Start-App $Notes
    Says '3 notes read from the disk.'
    Stop-App

    'no console'
    Start-App $Hello
    [void][Ichor.Win]::FreeConsole()
    $has = [Ichor.Win]::AttachConsole($script:app.Id)
    Stop-Process $script:app
    [void][Ichor.Win]::AttachConsole(-1)
    if ($has) { throw 'the app has a console' }
    "ok    the app has no console"
} finally {
    if ($script:app -and !$script:app.HasExited) { Stop-Process $script:app }
}
