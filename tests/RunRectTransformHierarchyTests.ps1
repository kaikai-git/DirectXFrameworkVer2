param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
# 実際のエンジンのビルド成果物を使い、UI描画順と親子処理を検証する。
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
Invoke-EngineTest -TestName 'RectTransformHierarchyTests' -FailureLabel 'RectTransform親子' -VsInstall $VsInstall
