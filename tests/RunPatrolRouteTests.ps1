param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'PatrolRouteTests' -FailureLabel '巡回経路' -VsInstall $VsInstall -IncludeProjectRoot
