param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'LimbIKTests' -FailureLabel 'LimbIK' -VsInstall $VsInstall -ExcludedObjects @('MAIN', 'INPUTACTION')
