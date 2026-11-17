param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'ItemPickupPromptTests' -FailureLabel '取得プロンプト' -VsInstall $VsInstall
