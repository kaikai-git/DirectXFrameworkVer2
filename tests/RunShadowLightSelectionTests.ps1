param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\18\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'ShadowLightSelectionTests' -FailureLabel '影ライト選択' -VsInstall $VsInstall
