param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
# リーンとダッシュの入力をテストから与えるため、InputActionはテスト側のスタブを使う。
Invoke-EngineTest -TestName 'PlayerLeanTests' -FailureLabel 'リーン' -VsInstall $VsInstall -ExcludedObjects @('MAIN', 'INPUTACTION')
