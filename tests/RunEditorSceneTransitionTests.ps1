param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
. (Join-Path $PSScriptRoot 'TestCommon.ps1')

# 別の中間フォルダの検証用ビルドで、普段のDebugビルドの不整合を見逃さないようにする。
$debugDir = Join-Path (Split-Path $PSScriptRoot -Parent) 'DirectXFrameworkVer2\x64\Debug'
$linkLog = Get-ChildItem -Path "$debugDir\*.tlog\link.command.1.tlog" -File |
    Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName
if (!$linkLog) { throw '先に通常の Debug x64 でプロジェクトをビルドしてください。' }
Invoke-EngineTest -TestName 'EditorSceneTransitionTests' -FailureLabel 'エディタのシーン切り替え' -VsInstall $VsInstall -LinkLog $linkLog -IncludeProjectRoot
