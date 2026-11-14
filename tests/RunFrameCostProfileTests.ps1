param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community',
    [switch]$ForceDiscreteGpu
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
$options = @('/utf-8')
if ($ForceDiscreteGpu) { $options += '/DFORCE_DISCRETE_GPU' }
Invoke-EngineTest -TestName 'FrameCostProfileTests' -FailureLabel 'FrameCostProfile' -VsInstall $VsInstall -IncludeProjectRoot -CompileOptions $options
