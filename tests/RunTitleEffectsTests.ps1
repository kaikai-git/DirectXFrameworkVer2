param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\18\Community',
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Debug',
    [string]$LinkLog
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'TitleEffectsTests' -FailureLabel 'タイトル演出' -VsInstall $VsInstall -Configuration $Configuration -LinkLog $LinkLog -OutputName "TitleEffectsTests-$Configuration"
