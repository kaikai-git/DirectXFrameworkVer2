param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'EnemyAttackTests' -FailureLabel '敵の攻撃範囲' -VsInstall $VsInstall
