# Inspect the actual payload and generated instructions without executing setup.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$dist = Join-Path $root dist
$manifest = Get-Content "$root\build\uninstall-files.nsh"
$setup = Get-Content "$root\installer\EqualizerAPO-RE-x64.nsi" -Raw
$lastDepth = [int]::MaxValue
foreach ($line in $manifest) {
    if ($line -match '\\config(\\|")') { throw "Default removal of config: $line" }
    if ($line.StartsWith('RMDir ')) {
        $depth = $line.Split('\').Count
        if ($depth -gt $lastDepth) { throw "Directory order: $line" }
        $lastDepth = $depth
    }
}
if ($manifest -notcontains 'RMDir "$INSTDIR\VSTPlugins"') { throw 'Missing VSTPlugins cleanup' }
foreach ($item in Get-ChildItem $dist -Recurse) {
    $rel = $item.FullName.Substring($dist.Length + 1)
    if ($rel -match '^config(\\|$)' -or $rel -like '*-Setup.exe') { continue }
    $action = if ($item.PSIsContainer) { 'RMDir' } else { 'Delete /REBOOTOK' }
    if ($manifest -notcontains ($action + ' "$INSTDIR\' + $rel + '"')) { throw "Missing cleanup for $rel" }
    if ($rel -match '^(?!Qt6|D3Dcompiler|dxcompiler|opengl32sw)[^\\]+\.dll$' -and !$setup.Contains("!insertmacro RenameAndDelete $rel")) {
        throw "Missing upgrade handling for $rel"
    }
}
$pos = 0
foreach ($step in 'icacls.exe" "$INSTDIR" /grant *S-1-5-19:(OI)(CI)RX',
    'icacls.exe" "$INSTDIR\config" /grant *S-1-5-32-545:(OI)(CI)F /grant *S-1-5-19:(OI)(CI)RX /T',
    'Section "un.Equalizer APO RE"', 'DeviceSelector.exe" /u', 'stop Audiosrv /y', 'Sleep 1000',
    'regsvr32.exe" /s /u', 'uninstall-files.nsh', 'start Audiosrv', 'Section /o "un.$(un.RemoveData)"',
    'Delete /REBOOTOK "$INSTDIR\*.reg"', 'RMDir /REBOOTOK /r "$INSTDIR\config"', 'RMDir /REBOOTOK "$INSTDIR"') {
    $pos = $setup.IndexOf($step, $pos)
    if ($pos -lt 0) { throw "Missing or out of order: $step" }
}
Write-Host "Verified $($manifest.Count) cleanup instructions and installer order"
