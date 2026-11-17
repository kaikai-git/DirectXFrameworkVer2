param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'EnemyHeadVisionTests' -FailureLabel '敵の顔の向きによる視覚' -VsInstall $VsInstall -IncludeProjectRoot
