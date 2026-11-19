param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'EnemyUnseenPatrolTests' -FailureLabel '未確認度による巡回' -VsInstall $VsInstall -IncludeProjectRoot
