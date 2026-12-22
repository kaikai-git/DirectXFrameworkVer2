param(
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Debug',
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'AnimationStartupTests' -FailureLabel '初回描画' -VsInstall $VsInstall -Configuration $Configuration -OutputName "AnimationStartupTests-$Configuration" -IncludeProjectRoot
