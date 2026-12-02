param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'ComponentIterationTests' -FailureLabel 'Component走査中の追加・削除' -VsInstall $VsInstall
