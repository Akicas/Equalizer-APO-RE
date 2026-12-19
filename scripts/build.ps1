$ErrorActionPreference = 'Stop'
$codePage = [Console]::OutputEncoding.CodePage
Push-Location "$PSScriptRoot/.."
try {
    . "$PSScriptRoot\toolchain.ps1"
    $vs = Find-EapoVS
    $qt = Find-EapoQt
    $vcpkg = Find-EapoVcpkg $vs
    if ($env:EAPO_WINSDK -and $env:EAPO_WINSDK -notmatch '^\d+(\.\d+)*$') { throw 'Invalid EAPO_WINSDK version' }
    $tools = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake"
    $envBlock = cmd.exe /d /c "call `"$vs\VC\Auxiliary\Build\vcvars64.bat`" $env:EAPO_WINSDK >nul && set"
    if ($LASTEXITCODE) { throw 'vcvars64 failed' }
    foreach ($line in $envBlock) {
        if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2]) }
    }
    $env:VCPKG_ROOT = $vcpkg
    Write-Host "VS=$vs SDK=$env:WindowsSDKVersion Qt=$qt vcpkg=$vcpkg"
    $env:EAPO_QT = $qt
    $env:Path = "$tools\CMake\bin;$tools\Ninja;$qt\bin;$env:Path"
    # Keep localized MSVC /showIncludes output and Ninja's dependency prefix in sync.
    chcp.com 65001 | Out-Null
    cmake --preset x64-release
    if ($LASTEXITCODE) { throw 'Configure failed' }
    cmake --build build --parallel 8
    if ($LASTEXITCODE) { throw 'Build failed' }
    foreach ($binary in 'EqualizerAPO.dll', 'Benchmark.exe', 'DeviceSelector.exe', 'Editor.exe', 'eapo_re_tests.exe') {
        if (!(Test-Path -LiteralPath "build/$binary" -PathType Leaf)) { throw "Missing $binary" }
    }
    ctest --test-dir build --output-on-failure
    if ($LASTEXITCODE) { throw 'Tests failed' }
} finally {
    chcp.com $codePage | Out-Null
    Pop-Location
}
