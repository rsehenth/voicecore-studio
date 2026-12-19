# GUI <-> engine integration smoke test (real WASAPI endpoints, never audible: Mute is ON before Start).
# Covers: device selection, Start/Stop, Mute, headphones toggle while running, diagnostics window,
# and an immediate language switch while the engine keeps running. Takes ~1 minute.
param(
    [string]$Exe = (Join-Path $PSScriptRoot '..\out\build\release\VoiceCoreStudio_artefacts\Release\VoiceCore Studio.exe'),
    [string]$Mic = 'Microfone (Shure MV6)',
    [string]$Main = 'Voicemeeter Input (VB-Audio Voicemeeter VAIO) [virtual]',
    [string]$Monitor = 'Alto-falantes (Realtek(R) Audio)',
    [string]$Shots = (Join-Path $PSScriptRoot '..\docs\screenshots'),
    [int]$Width = 0, [int]$Height = 0
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes, System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public class Win {
 [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
 [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h,int x,int y,int w,int hh,bool r);
 [DllImport("dwmapi.dll")] public static extern int DwmGetWindowAttribute(IntPtr h,int a,out RECT r,int s);
 public struct RECT{public int L,T,R,B;} }
"@
[Win]::SetProcessDPIAware() | Out-Null
New-Item -ItemType Directory -Force $Shots | Out-Null
$scope = [System.Windows.Automation.TreeScope]
$any = [System.Windows.Automation.Condition]::TrueCondition
$desk = [System.Windows.Automation.AutomationElement]::RootElement
# The test expects pt-BR at launch: pin the persisted language, restore the user's file afterwards.
$cfg = Join-Path $env:APPDATA 'VoiceCore Studio\VoiceCore Studio.settings'
$previous = if (Test-Path $cfg) { Get-Content $cfg -Raw } else { $null }
New-Item -ItemType Directory -Force (Split-Path $cfg) | Out-Null
Set-Content $cfg '<?xml version="1.0" encoding="UTF-8"?><PROPERTIES><VALUE name="language" val="pt-BR"/></PROPERTIES>' -Encoding UTF8
$p = Start-Process -FilePath (Resolve-Path $Exe).Path -PassThru
try {
    for ($i = 0; $i -lt 40 -and $p.MainWindowHandle -eq 0; $i++) { Start-Sleep -Milliseconds 150; $p.Refresh() }
    $hwnd = $p.MainWindowHandle
    if ($Width -gt 0) { [Win]::MoveWindow($hwnd, 40, 40, $Width, $Height, $true) | Out-Null }
    $root = [System.Windows.Automation.AutomationElement]::FromHandle($hwnd)
    function Find-Control($name, $type, $from = $root) {
        $from.FindAll($scope::Descendants, $any) | Where-Object {
            $_.Current.Name -eq $name -and $_.Current.ControlType.ProgrammaticName -eq "ControlType.$type" } | Select-Object -First 1
    }
    function Wait-Text($text, $from = $root, $seconds = 6) {
        for ($i = 0; $i -lt $seconds * 6; $i++) {
            $hit = $from.FindAll($scope::Descendants, $any) | Where-Object { $_.Current.Name -like "$text*" } | Select-Object -First 1
            if ($hit) { return $hit }; Start-Sleep -Milliseconds 160 }
        throw "Text not found: $text"
    }
    function Shot($file) {
        [Win]::SetForegroundWindow($hwnd) | Out-Null; Start-Sleep -Milliseconds 700
        $r = New-Object Win+RECT; [Win]::DwmGetWindowAttribute($hwnd, 9, [ref]$r, 16) | Out-Null
        $bmp = New-Object Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
        [Drawing.Graphics]::FromImage($bmp).CopyFromScreen($r.L, $r.T, 0, 0, $bmp.Size)
        $bmp.Save((Join-Path $Shots $file), [Drawing.Imaging.ImageFormat]::Png)
    }
    function Choose($combo, $name, $from = $root) {
        $box = Find-Control $combo 'ComboBox' $from
        $option = $null
        for ($a = 0; $a -lt 4 -and !$option; $a++) {
            $box.GetCurrentPattern([System.Windows.Automation.ExpandCollapsePattern]::Pattern).Expand(); Start-Sleep -Milliseconds 400
            foreach ($top in $desk.FindAll($scope::Children, $any)) { if ($top.Current.ProcessId -eq $p.Id) {
                $option = $top.FindAll($scope::Descendants, $any) | Where-Object {
                    $_.Current.ControlType.ProgrammaticName -eq 'ControlType.MenuItem' -and $_.Current.Name -eq $name } | Select-Object -First 1
                if ($option) { break } } }
        }
        if (!$option) { throw "Not offered by the GUI: $name" }
        $option.GetCurrentPattern([System.Windows.Automation.SelectionItemPattern]::Pattern).Select(); Start-Sleep -Milliseconds 500
        if ($box.GetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern).Current.Value -ne $name) { throw "Selection did not stick: $name" }
    }
    function Press($name) { (Find-Control $name 'Button').GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke() }

    Wait-Text 'Motor parado' | Out-Null
    Choose 'Microfone' $Mic; Choose 'Saída principal' $Main; Choose 'Saída de monitor' $Monitor
    $muteButtons = @($root.FindAll($scope::Descendants, $any) | Where-Object { $_.Current.Name -eq 'MUTE' -and $_.Current.ControlType.ProgrammaticName -eq 'ControlType.Button' })
    if ($muteButtons.Count -ne 2) { throw "Expected 2 Mute buttons, found $($muteButtons.Count)" }
    $muteButtons[0].GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern).Toggle(); Start-Sleep -Milliseconds 300
    foreach ($m in $muteButtons) { if ($m.GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern).Current.ToggleState -ne 'On') { throw 'Mute buttons are not synchronized' } }
    Press 'FONES'
    Shot '00-idle-pt-BR.png'
    Press 'Iniciar'
    Wait-Text 'Motor ativo' | Out-Null
    Start-Sleep -Seconds 3
    Press 'Diagnóstico'; Start-Sleep -Milliseconds 800
    $diagWindow = $desk.FindAll($scope::Children, $any) | Where-Object { $_.Current.ProcessId -eq $p.Id -and $_.Current.Name -eq 'Diagnóstico de áudio' } | Select-Object -First 1
    if (!$diagWindow) { throw 'Diagnostics window missing' }
    Start-Sleep -Seconds 1
    $doc = $diagWindow.FindAll($scope::Descendants, $any) | Where-Object { $_.Current.ControlType.ProgrammaticName -eq 'ControlType.Text' } | Select-Object -First 1
    $text = $doc.GetCurrentPattern([System.Windows.Automation.TextPattern]::Pattern).DocumentRange.GetText(-1)
    foreach ($needle in 'Captura  ·  4', 'Principal  ·  4', 'Monitor  ·  4', 'CPU do processo', 'Latência estimada', 'Filas cap/mon', 'Falhas cap/render') {
        if ($text -notlike "*$needle*") { throw "Diagnostics missing: $needle`n$text" } }
    if ($text -match 'Monitor  ·  —') { throw 'Monitor stream not running although headphones were enabled' }
    Shot '01-running-pt-BR.png'
    # Headphones off while running: main output must keep running.
    Press 'FONES'; Start-Sleep -Seconds 1
    Wait-Text 'Motor ativo' | Out-Null
    Press 'FONES'; Start-Sleep -Milliseconds 500
    # Language switch while running.
    Press 'Configurações'; Start-Sleep -Milliseconds 800
    $settings = $desk.FindAll($scope::Children, $any) | Where-Object { $_.Current.ProcessId -eq $p.Id -and $_.Current.Name -eq 'Configurações' } | Select-Object -First 1
    Choose 'Idioma' 'English (en-US)' $settings
    Wait-Text 'Engine running' | Out-Null
    if (!(Find-Control 'Stop' 'Button')) { throw 'UI did not switch to English' }
    Start-Sleep -Milliseconds 800
    $diagWindow = $desk.FindAll($scope::Children, $any) | Where-Object { $_.Current.ProcessId -eq $p.Id -and $_.Current.Name -eq 'Audio diagnostics' } | Select-Object -First 1
    if (!$diagWindow) { throw 'English diagnostics window missing' }
    $doc = $diagWindow.FindAll($scope::Descendants, $any) | Where-Object { $_.Current.ControlType.ProgrammaticName -eq 'ControlType.Text' } | Select-Object -First 1
    $english = $doc.GetCurrentPattern([System.Windows.Automation.TextPattern]::Pattern).DocumentRange.GetText(-1)
    if ($english -notlike '*Process CPU*') { throw "Diagnostics did not switch to English`n$english" }
    $english | Set-Content -Encoding UTF8 (Join-Path $Shots 'diagnostics-sample.txt')
    $settings.GetCurrentPattern([System.Windows.Automation.WindowPattern]::Pattern).Close(); Start-Sleep -Milliseconds 400
    Shot '02-running-en-US.png'
    Press 'Stop'; Wait-Text 'Engine stopped' | Out-Null
    # Restore the language the user had.
    Press 'Settings'; Start-Sleep -Milliseconds 800
    $settings = $desk.FindAll($scope::Children, $any) | Where-Object { $_.Current.ProcessId -eq $p.Id -and $_.Current.Name -eq 'Settings' } | Select-Object -First 1
    Choose 'Language' 'Português (pt-BR)' $settings
    Wait-Text 'Motor parado' | Out-Null
    $p.Refresh()
    Write-Output "GUI smoke OK: start/stop, mute sync, headphones toggle, diagnostics, live language switch. private=$([int]($p.PrivateMemorySize64/1MB)) MiB"
} finally {
    if (!$p.HasExited) { $null = $p.CloseMainWindow(); if (!$p.WaitForExit(5000)) { Stop-Process -Id $p.Id -Force } }
    if ($null -eq $previous) { Remove-Item $cfg -ErrorAction SilentlyContinue } else { Set-Content $cfg $previous -Encoding UTF8 -NoNewline }
}
