param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'BottleThrowTests' -FailureLabel '瓶の投擲' -VsInstall $VsInstall -IncludeProjectRoot -ExcludedObjects @('MAIN', 'INPUTACTION')
