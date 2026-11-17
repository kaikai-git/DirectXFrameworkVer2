param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'GrandfatherClockTests' -FailureLabel '古時計' -VsInstall $VsInstall -CompileOptions @('/utf-8', '/DUNICODE', '/D_UNICODE')
