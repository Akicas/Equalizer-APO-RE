[CmdletBinding(SupportsShouldProcess)]
param([string]$BackupDir, [string]$InstallDir = "$env:ProgramW6432\EqualizerAPO RE")
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\local-common.ps1"
Invoke-LocalChange -Mode rollback -BackupDir $BackupDir -InstallDir $InstallDir
