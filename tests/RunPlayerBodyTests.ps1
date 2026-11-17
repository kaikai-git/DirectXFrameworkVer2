param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'PlayerBodyTests' -FailureLabel '一人称の身体と影' -VsInstall $VsInstall -IncludeProjectRoot -ExcludedObjects @('MAIN','INPUTACTION')
