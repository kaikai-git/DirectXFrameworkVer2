param([string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community')
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'GPUPassBenchmark' -FailureLabel 'GPU描画時間' -VsInstall $VsInstall -Configuration Release -IncludeProjectRoot -CompileOptions @('/utf-8', '/O2')
