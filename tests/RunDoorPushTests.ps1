param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'DoorPushTests' -FailureLabel 'ドアを押す' -VsInstall $VsInstall -IncludeProjectRoot
