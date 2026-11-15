param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
# 走っても案内が消えないことを確かめるためにダッシュの入力をテストから与えるので、InputActionはテスト側のスタブを使う。
Invoke-EngineTest -TestName 'MoveTutorialTests' -FailureLabel '歩き・走り案内' -VsInstall $VsInstall -ExcludedObjects @('MAIN', 'INPUTACTION') -IncludeProjectRoot
