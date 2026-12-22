param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'EnemySearchTests' -FailureLabel '敵の捜索' -VsInstall $VsInstall -IncludeProjectRoot
