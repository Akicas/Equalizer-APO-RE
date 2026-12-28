param([switch]$SkipInstaller, [switch]$Build, [switch]$SkipPortable)
$ErrorActionPreference = 'Stop'
Push-Location "$PSScriptRoot\.."
$oldPath = $env:Path
$plugins = $env:QT_PLUGIN_PATH
$qtEnv = $env:EAPO_QT
try {
    if ($Build -or !(Test-Path build\Editor.exe)) {
        & "$PSScriptRoot\build.ps1"
        if ($LASTEXITCODE) { throw 'Build failed' }
    }
    if (!(Select-String -Path build/CMakeCache.txt -Pattern '^CMAKE_BUILD_TYPE:STRING=Release$')) { throw 'Release build required' }
    . "$PSScriptRoot\toolchain.ps1"
    $vc = Join-Path (Find-EapoVS) VC
    $qt = Find-EapoQt
    $dump = (Get-Item "$vc\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe" | Sort-Object FullName -Descending)[0].FullName
    $crt = (Get-Item "$vc\Redist\MSVC\14.*\x64\Microsoft.VC*.CRT" | Sort-Object FullName -Descending)[0].FullName
    $artifacts = 'EqualizerAPO-RE-x64-Setup.exe','EqualizerAPO-RE-x64-Portable.zip','SHA256SUMS.txt'
    $dist = Join-Path $PWD dist
    if (Test-Path -LiteralPath $dist) {
        if ((Get-Item -LiteralPath $dist).LinkType) { throw 'Refusing linked dist' }
        Remove-Item -LiteralPath $dist -Recurse -Force
    }
    New-Item "$dist\config\liveprog" -ItemType Directory -Force | Out-Null
    foreach ($dll in 'EqualizerAPO','fftw3f','sndfile','FLAC','ogg','vorbis','vorbisenc','opus','libmp3lame','mpg123') {
        Copy-Item "build\$dll.dll" $dist
    }
    Copy-Item build\Benchmark.exe,build\DeviceSelector.exe,build\Editor.exe,LICENSE,License.txt,README.md,THIRD_PARTY_NOTICES.md $dist
    if (Test-Path README.en.md) { Copy-Item README.en.md $dist }
    New-Item "$dist\licenses" -ItemType Directory | Out-Null
    Copy-Item third_party/jamesdsp/LICENSE "$dist\licenses\JamesDSP.txt"
    Copy-Item third_party/muparserx/License.txt "$dist\licenses\muparserx.txt"
    foreach ($port in 'fftw3','libsndfile','tclap','libflac','libogg','libvorbis','opus','mp3lame','mpg123') {
        Copy-Item "vcpkg_installed\x64-windows\share\$port\copyright" "$dist\licenses\$port.txt"
    }
    Copy-Item "$crt\*.dll" $dist
    foreach ($role in 'playback','capture') {
        $title = if ($role -eq 'playback') { '播放配置' } else { '捕获配置' }
        $content = "# $title ($role) — 默认直通。删除下一行开头的 # 可启用前置增益。`r`n# Preamp: -6 dB`r`n"
        [System.IO.File]::WriteAllText("$dist\config\$($role)_config.txt", $content, [System.Text.UTF8Encoding]::new($false))
    }
    Copy-Item examples/liveprog/*.eel "$dist\config\liveprog"
    foreach ($app in 'Editor','DeviceSelector') {
        & "$qt\bin\windeployqt.exe" --release --no-translations --no-compiler-runtime "$dist\$app.exe"
        if ($LASTEXITCODE) { throw "Qt deployment failed for $app" }
    }
    Copy-Item "$qt\plugins\platforms\qoffscreen.dll" "$dist\platforms"
    foreach ($file in 'Qt6Svg.dll','iconengines\qsvgicon.dll','imageformats\qsvg.dll','platforms\qwindows.dll','platforms\qoffscreen.dll','styles\qmodernwindowsstyle.dll') {
        if (!(Test-Path "$dist\$file")) { throw "Missing Qt component $file" }
    }
    '[Paths]', 'Prefix=.', 'Plugins=.' | Set-Content "$dist\qt.conf" -Encoding ascii
    function Test-Imports($files) {
        foreach ($file in $files) {
            $lines = & $dump /nologo /dependents $file.FullName
            if ($LASTEXITCODE) { throw "dumpbin failed on $file" }
            foreach ($line in $lines) {
                $name = $line.Trim()
                if ($name -notmatch '^[\w.+-]+\.dll$' -or $name -match '^(api|ext)-ms-' -or (Test-Path "$dist\$name")) { continue }
                $sys = "$env:SystemRoot\System32\$name"
                if (!(Test-Path $sys) -or $name -match '^(msvcp14|vcruntime|concrt14)' -or
                    (Get-Item $sys).VersionInfo.ProductName -notmatch 'Windows') { throw "$file requires $name" }
            }
        }
        Write-Host "Audited $($files.Count) PE files"
    }
    Test-Imports @(Get-ChildItem $dist -Recurse -File -Include *.exe,*.dll)
    if (!$SkipInstaller) {
        Get-ChildItem $dist -File -Recurse | ForEach-Object {
            $rel = $_.FullName.Substring($dist.Length + 1)
            if ($rel -notin $artifacts -and !$rel.StartsWith('config\')) { 'Delete /REBOOTOK "$INSTDIR\' + $rel + '"' }
        } | Set-Content build/uninstall-files.nsh -Encoding ascii
        Get-ChildItem $dist -Directory -Recurse |
            Sort-Object { $_.FullName.Split('\').Count } -Descending | ForEach-Object {
                $rel = $_.FullName.Substring($dist.Length + 1)
                if ($rel -notmatch '^config(\\|$)') { 'RMDir "$INSTDIR\' + $rel + '"' }
            } | Add-Content build/uninstall-files.nsh -Encoding ascii
        'RMDir "$INSTDIR\VSTPlugins"' | Add-Content build/uninstall-files.nsh -Encoding ascii
        $nsis = Find-EapoNsis
        if (Test-Path -LiteralPath $nsis -PathType Container) { $nsis = Join-Path $nsis makensis.exe }
        & $nsis /V2 installer\EqualizerAPO-RE-x64.nsi
        if ($LASTEXITCODE) { throw 'NSIS failed' }
        Write-Host 'NSIS exit 0'
        Test-Imports @(Get-Item "$dist\EqualizerAPO-RE-x64-Setup.exe")
    }
    $setup = "$dist\EqualizerAPO-RE-x64-Setup.exe"
    $portable = "$dist\EqualizerAPO-RE-x64-Portable.zip"
    if (!$SkipPortable) {
        $payload = Get-ChildItem $dist | Where-Object { $_.Name -notin $artifacts }
        Compress-Archive -LiteralPath $payload.FullName -DestinationPath $portable
    }
    $sums = foreach ($file in $setup, $portable) {
        if (Test-Path -LiteralPath $file) {
            $hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
            "$hash  $(Split-Path $file -Leaf)"
        }
    }
    if ($sums) {
        [IO.File]::WriteAllLines("$dist\SHA256SUMS.txt", [string[]]$sums, [Text.UTF8Encoding]::new($false))
    }
    $env:QT_PLUGIN_PATH = $env:EAPO_QT = $null
    $env:Path = "$env:SystemRoot\System32;$env:SystemRoot"
    Push-Location $dist
    try {
        & .\Benchmark.exe --help | Out-Null
        if ($LASTEXITCODE) { throw 'Benchmark failed' }
        $p = Start-Process .\Editor.exe '--self-test -platform offscreen' -WorkingDirectory $dist -PassThru -WindowStyle Hidden
        if (!$p.WaitForExit(30000)) { $p.Kill(); throw 'Editor timeout' }
        if ($p.ExitCode) { throw "Editor failed $($p.ExitCode)" }
        Write-Host 'Standalone smoke passed'
    } finally { Pop-Location }
} finally {
    $env:Path = $oldPath
    $env:QT_PLUGIN_PATH = $plugins
    $env:EAPO_QT = $qtEnv
    Pop-Location
}
