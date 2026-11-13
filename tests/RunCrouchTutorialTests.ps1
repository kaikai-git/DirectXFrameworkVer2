param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
# しゃがみの入力をテストから与えるため、InputActionはテスト側のスタブを使う。
Invoke-EngineTest -TestName 'CrouchTutorialTests' -FailureLabel 'しゃがみ案内' -VsInstall $VsInstall -ExcludedObjects @('MAIN', 'INPUTACTION') -IncludeProjectRoot
