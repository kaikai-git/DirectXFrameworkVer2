param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'EnemyPeekTests' -FailureLabel '敵の覗き込み' -VsInstall $VsInstall -IncludeProjectRoot
