function Find-EapoVS {
    if ($env:EAPO_VS) { return $env:EAPO_VS }
    $whereExe = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $whereExe) {
        $query = '-latest','-products','*','-requires','Microsoft.VisualStudio.Component.VC.Tools.x86.x64','-property','installationPath'
        $root = & $whereExe @query
        if (!$root) { $root = & $whereExe @query -prerelease }
        if ($root) { return $root }
    }
    if (Test-Path 'E:\Git\Visual Studio\VC\Auxiliary\Build\vcvars64.bat') { return 'E:\Git\Visual Studio' }
    throw 'Install Visual Studio with x64 C++ tools or set EAPO_VS.'
}

function Find-EapoVcpkg($vsRoot) {
    $exe = Get-Command vcpkg.exe -ErrorAction SilentlyContinue
    foreach ($root in $env:VCPKG_ROOT, "$vsRoot\VC\vcpkg", $exe.DirectoryName) {
        if ($root -and (Test-Path "$root\scripts\buildsystems\vcpkg.cmake" -PathType Leaf)) { return $root }
    }
    throw 'Set VCPKG_ROOT to the vcpkg installation.'
}

function Find-EapoQt {
    $roots = @($env:EAPO_QT, $env:QT_ROOT_DIR, $env:Qt6_DIR) + ($env:CMAKE_PREFIX_PATH -split ';')
    $roots += Get-Item 'C:\Qt\6.*\msvc*_64','E:\Requirement\Qt\6.*\msvc*_64' -ErrorAction SilentlyContinue |
        Sort-Object { $_.Parent.Name -as [version] } -Descending | Select-Object -ExpandProperty FullName
    $exe = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
    if ($exe) { $roots += Split-Path (Split-Path $exe.Source -Parent) -Parent }
    foreach ($path in $roots) {
        if (!$path) { continue }
        $root = $path -replace '[/\\]lib[/\\]cmake[/\\]Qt6[/\\]?$',''
        if ((Test-Path "$root\lib\Qt6Core.lib") -and (Test-Path "$root\bin\windeployqt.exe") -and
            (Test-Path "$root\bin\Qt6Core.dll")) {
            $reader = [IO.BinaryReader]::new([IO.File]::OpenRead("$root\bin\Qt6Core.dll"))
            try {
                $reader.BaseStream.Position = 60
                $reader.BaseStream.Position = $reader.ReadInt32() + 4
                if ($reader.ReadUInt16() -eq 0x8664) { return $root }
            } finally { $reader.Dispose() }
        }
    }
    throw 'Set EAPO_QT to a Qt 6 MSVC x64 installation.'
}

function Find-EapoNsis {
    if ($env:EAPO_NSIS) { return $env:EAPO_NSIS }
    $exe = Get-Command makensis.exe -ErrorAction SilentlyContinue
    if ($exe) { return $exe.Source }
    foreach ($root in ${env:ProgramFiles(x86)}, $env:ProgramFiles) {
        if (Test-Path "$root\NSIS\makensis.exe") { return "$root\NSIS\makensis.exe" }
    }
    throw 'Install NSIS or set EAPO_NSIS.'
}
