param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'EnemyDebugControlTests' -FailureLabel '敵のデバッグ操作' -VsInstall $VsInstall -IncludeProjectRoot
