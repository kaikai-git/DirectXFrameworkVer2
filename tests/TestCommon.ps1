# エンジンのオブジェクトをリンクするテストの共通手順。各Run*.ps1はテスト固有の差分だけを指定する。

<#
.SYNOPSIS
    テストを1本コンパイルし、直前にビルドしたエンジンのオブジェクトとリンクして実行する
.PARAMETER TestName
    テストのソース名(拡張子なし)。実行ファイルとオブジェクトの名前にも使う
.PARAMETER FailureLabel
    失敗時のメッセージに表示するテストの呼び名
.PARAMETER VsInstall
    vcvars64.batを探すVisual Studioのインストール先
.PARAMETER OutputName
    x64配下の出力フォルダー名。テストが固定のパスを参照している場合だけ指定する
.PARAMETER CompileOptions
    共通オプションへ追加するコンパイルオプション
.PARAMETER ExcludedObjects
    リンクから除外するオブジェクト名(大文字・拡張子なし)。テスト側でスタブを定義するものを指定する
.PARAMETER IncludeProjectRoot
    プロジェクト直下を基準にしたインクルードを使うテストで指定する
.PARAMETER Configuration
    本体と同じランタイム・オブジェクトを使って起動経路を検証する構成
.PARAMETER LinkLog
    専用の中間フォルダーでビルドした場合に使用する link.command.1.tlog のパス
#>
function Invoke-EngineTest {
    param(
        [Parameter(Mandatory = $true)][string]$TestName,
        [Parameter(Mandatory = $true)][string]$FailureLabel,
        [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community',
        [string]$OutputName = $TestName,
        [string[]]$CompileOptions = @('/utf-8'),
        [string[]]$ExcludedObjects = @('MAIN'),
        [switch]$IncludeProjectRoot,
        [ValidateSet('Debug', 'Release')][string]$Configuration = 'Debug',
        [string]$LinkLog
    )
    $ErrorActionPreference = 'Stop'
    $repo = Split-Path $PSScriptRoot -Parent
    $projectDir = Join-Path $repo 'DirectXFrameworkVer2'
    $outputDir = Join-Path $repo "x64\$OutputName"
    New-Item -ItemType Directory -Force $outputDir | Out-Null

    # 直前にビルドした実際のオブジェクトを使い、テスト用にエンジン処理を複製しない。
    if (!$LinkLog) {
        $LinkLog = Get-ChildItem $projectDir -Filter 'link.command.1.tlog' -Recurse |
            Where-Object { $_.FullName -like "*\x64\$Configuration\*" } |
            Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName
    }
    if (!$LinkLog) { throw "先にプロジェクトを $Configuration x64 でビルドしてください。" }
    $linkLines = Get-Content -LiteralPath $LinkLog
    $lastHeader = 0
    for ($i = 0; $i -lt $linkLines.Count; ++$i) {
        if ($linkLines[$i].StartsWith('^')) { $lastHeader = $i }
    }
    $linkCommand = $linkLines[($lastHeader + 1)..($linkLines.Count - 1)] -join "`r`n"
    $excludedPattern = '(?im)^.*[\\/](?:' + ($ExcludedObjects -join '|') + ')\.OBJ\s*$'
    $linkCommand = $linkCommand -replace $excludedPattern, ''
    $linkCommand = $linkCommand -replace '/OUT:"[^"]+"', ('/OUT:"' + $outputDir + '\' + $TestName + '.exe"')
    $linkCommand = $linkCommand -replace '/PDB:"[^"]+"', ('/PDB:"' + $outputDir + '\' + $TestName + '.pdb"')
    $linkCommand = $linkCommand -replace '/IMPLIB:"[^"]+"', ('/IMPLIB:"' + $outputDir + '\' + $TestName + '.lib"')
    $linkCommand = $linkCommand -replace '/ILK:"[^"]+"', ('/ILK:"' + $outputDir + '\' + $TestName + '.ilk"')
    $linkCommand = $linkCommand -replace '/LTCGOUT:"[^"]+"', ('/LTCGOUT:"' + $outputDir + '\' + $TestName + '.iobj"')
    $linkCommand += "`r`n`"$outputDir\$TestName.obj`""
    Set-Content -Encoding Unicode (Join-Path $outputDir 'link.rsp') $linkCommand

    [xml]$project = Get-Content (Join-Path $projectDir 'DirectXFrameworkVer2.vcxproj')
    $groups = $project.Project.ItemDefinitionGroup | Where-Object { !$_.Condition -or $_.Condition.Contains("$Configuration|x64") }
    $includes = foreach ($group in $groups) {
        foreach ($path in ([string]$group.ClCompile.AdditionalIncludeDirectories).Split(';')) {
            if ($path -and !$path.StartsWith('%')) {
                '/I"' + $path.Replace('$(ProjectDir)', $projectDir + '\') + '"'
            }
        }
    }
    $runtimeOptions = @('/MTd', '/D_DEBUG')
    if ($Configuration -eq 'Release') { $runtimeOptions = @('/MT', '/DNDEBUG') }
    $compileCommand = @('/nologo', '/c', '/std:c++20', '/EHsc', '/Zi') + $runtimeOptions + $CompileOptions
    if ($IncludeProjectRoot) { $compileCommand += '/I"' + $projectDir + '"' }
    $compileCommand += $includes
    $compileCommand += @(
        ('/Fo"' + $outputDir + '\' + $TestName + '.obj"'),
        ('/Fd"' + $outputDir + '\test-compiler.pdb"'),
        ('"' + $PSScriptRoot + '\' + $TestName + '.cpp"'))
    Set-Content -Encoding Unicode (Join-Path $outputDir 'compile.rsp') ($compileCommand -join "`r`n")
    $batch = @"
@echo off
call "$VsInstall\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "$projectDir"
cl @"$outputDir\compile.rsp"
if errorlevel 1 exit /b 1
link @"$outputDir\link.rsp"
if errorlevel 1 exit /b 1
set "PATH=$projectDir;$(Join-Path $repo "x64\$Configuration");%PATH%"
"$outputDir\$TestName.exe"
exit /b %errorlevel%
"@
    $batchPath = Join-Path $outputDir 'run.cmd'
    Set-Content -Encoding Default $batchPath $batch
    & $env:ComSpec /d /c $batchPath
    if ($LASTEXITCODE -ne 0) { throw "$($FailureLabel)テスト失敗: $LASTEXITCODE" }
}
