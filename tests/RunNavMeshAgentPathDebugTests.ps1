param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'NavMeshAgentPathDebugTests' -FailureLabel 'NavMesh経路の太線' -VsInstall $VsInstall -IncludeProjectRoot
