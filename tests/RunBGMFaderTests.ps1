param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$outputDir = Join-Path $repo 'x64\BGMFaderTests'
New-Item -ItemType Directory -Force $outputDir | Out-Null

# 音声デバイスを使わず、フェード計算の実装だけをテストと一緒にビルドする。
$batch = @"
@echo off
call "$VsInstall\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "$outputDir"
cl /nologo /std:c++20 /EHsc /utf-8 /I"$repo\DirectXFrameworkVer2\Source\Component" /I"$repo\DirectXFrameworkVer2\ThirdParty" /Fe:"$outputDir\BGMFaderTests.exe" "$PSScriptRoot\BGMFaderTests.cpp" "$repo\DirectXFrameworkVer2\Source\System\Sound\BGMFader.cpp"
if errorlevel 1 exit /b 1
"$outputDir\BGMFaderTests.exe"
exit /b %errorlevel%
"@
$batchPath = Join-Path $outputDir 'run.cmd'
Set-Content -Encoding Default $batchPath $batch
& $env:ComSpec /d /c $batchPath
if ($LASTEXITCODE -ne 0) { throw "BGMフェードテスト失敗: $LASTEXITCODE" }
