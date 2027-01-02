function Copy-ApoTree([string]$Source, [string]$Destination, [string[]]$Options) {
    & robocopy.exe $Source $Destination /E /R:2 /W:1 /XJ /COPY:DAT /DCOPY:DAT @Options
    if ($LASTEXITCODE -ge 4) { throw "Copy failed from $Source to $Destination ($LASTEXITCODE)" }
}

function Register-ApoServer([string]$Directory) {
    $reg = Start-Process "$env:SystemRoot\System32\regsvr32.exe" -ArgumentList "/s `"$Directory\EqualizerAPO.dll`"" -Wait -PassThru -WindowStyle Hidden
    if ($reg.ExitCode) { throw "Registration failed ($($reg.ExitCode))" }
}

function Invoke-LocalChange {
    [CmdletBinding(SupportsShouldProcess)]
    param([ValidateSet('deploy','rollback')]$Mode, [string]$BackupDir, [string]$InstallDir = "$env:ProgramW6432\EqualizerAPO RE")
    $install = [IO.Path]::GetFullPath($InstallDir).TrimEnd('\')
    $parent = Split-Path $install
    $leaf = Split-Path $install -Leaf
    $dist = [IO.Path]::GetFullPath("$PSScriptRoot\..\dist")
    $deploy = $Mode -eq 'deploy'
    if (!$WhatIfPreference) {
        $principal = [Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()
        if (![Environment]::Is64BitProcess -or !$principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
            throw 'Run in 64-bit PowerShell as Administrator, or use -WhatIf.'
        }
    }
    if ($deploy) {
        if (!$BackupDir) { $BackupDir = "$($install)_backup_$(Get-Date -Format yyyyMMdd_HHmmss_fff)" }
        foreach ($item in 'EqualizerAPO.dll','Editor.exe','DeviceSelector.exe','Benchmark.exe','config\playback_config.txt','config\capture_config.txt','config\liveprog') {
            if (!(Test-Path -LiteralPath "$dist\$item")) { throw 'Run scripts/package.ps1 first' }
        }
        if (!$WhatIfPreference -and (Test-Path -LiteralPath $BackupDir)) { throw 'Backup directory must be new' }
    } elseif (!$BackupDir) {
        if ($WhatIfPreference) { $BackupDir = '<latest completed backup>' }
        else {
            $BackupDir = Get-ChildItem -LiteralPath $parent -Directory -Filter "${leaf}_backup_*" |
                Where-Object { Test-Path -LiteralPath "$($_.FullName).complete" } |
                Sort-Object Name -Descending | Select-Object -First 1 -ExpandProperty FullName
        }
        if (!$BackupDir) { throw 'No completed backup found' }
    }
    if (!$PSCmdlet.ShouldProcess($install, "$Mode using $BackupDir, stop Audiosrv, copy files, register APO and restore service state")) { return }
    $BackupDir = [IO.Path]::GetFullPath($BackupDir).TrimEnd('\')
    if ((Split-Path $BackupDir) -ne $parent -or $BackupDir -eq $install) {
        throw 'Use a separate backup directory beside the installation'
    }
    if (!$deploy -and (!(Test-Path -LiteralPath "$BackupDir.complete") -or !(Test-Path -LiteralPath "$BackupDir\EqualizerAPO.dll"))) {
        throw 'Incomplete backup'
    }
    if ($deploy -and !(Test-Path -LiteralPath "$install\EqualizerAPO.dll")) { throw 'Existing installation required' }
    foreach ($dir in @($install, $(if ($deploy) { $dist } else { $BackupDir }))) {
        if ((Get-Item -LiteralPath $dir).LinkType -or (Get-ChildItem -LiteralPath $dir -Force -Recurse -Attributes ReparsePoint)) {
            throw "Refusing linked files under $dir"
        }
    }
    if (Get-Process Editor,DeviceSelector,Benchmark -ErrorAction SilentlyContinue) { throw 'Close Editor, DeviceSelector and Benchmark first' }
    if ($deploy) {
        New-Item -ItemType Directory -Path $BackupDir | Out-Null
        Copy-ApoTree $install $BackupDir
        New-Item -ItemType File -Path "$BackupDir.complete" | Out-Null
        Write-Host "Backup: $BackupDir"
    }
    $running = (Get-Service Audiosrv).Status -eq 'Running'
    try {
        if ($running) { Stop-Service Audiosrv }
        try {
            if ($deploy) {
                Copy-ApoTree $dist $install @('/IS','/IT','/XD','config','/XF','*-Setup.exe','*-Portable.zip','SHA256SUMS.txt')
                $cfg = "$install\config"
                if ((Test-Path "$cfg\config.txt") -and !(Test-Path "$cfg\playback_config.txt")) {
                    Copy-Item "$cfg\config.txt" "$cfg\playback_config.txt"
                }
                Copy-ApoTree "$dist\config" $cfg @('/XC','/XN','/XO')
                & "$env:SystemRoot\System32\icacls.exe" $install /grant '*S-1-5-19:(OI)(CI)RX'
                if ($LASTEXITCODE) { throw 'Installation ACL failed' }
                & "$env:SystemRoot\System32\icacls.exe" $cfg /grant '*S-1-5-32-545:(OI)(CI)F' /grant '*S-1-5-19:(OI)(CI)RX' /T
                if ($LASTEXITCODE) { throw 'Configuration ACL failed' }
            } else {
                Copy-ApoTree $BackupDir $install @('/PURGE','/IS','/IT')
            }
            Register-ApoServer $install
        } catch {
            if ($deploy) {
                Write-Warning "Deployment failed. Restoring $BackupDir"
                Copy-ApoTree $BackupDir $install @('/PURGE','/IS','/IT')
                Register-ApoServer $install
            }
            throw
        }
    } finally {
        if ($running) { Start-Service Audiosrv }
    }
}
