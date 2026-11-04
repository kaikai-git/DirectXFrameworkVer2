param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\18\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'ShadowRenderingTests' -FailureLabel '影描画' -VsInstall $VsInstall
