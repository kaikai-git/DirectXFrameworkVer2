param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'ComponentSerializationTests' -FailureLabel 'Component' -VsInstall $VsInstall -OutputName 'ComponentTests' -CompileOptions @('/DUNICODE', '/D_UNICODE')
