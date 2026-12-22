param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'MeshColliderDepthTests' -FailureLabel 'MeshColliderDepth' -VsInstall $VsInstall -IncludeProjectRoot
