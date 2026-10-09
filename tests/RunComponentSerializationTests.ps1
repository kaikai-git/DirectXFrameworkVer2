param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$projectDir = Join-Path $repo 'DirectXFrameworkVer2'
$outputDir = Join-Path $repo 'x64\ComponentTests'
New-Item -ItemType Directory -Force $outputDir | Out-Null

# 直前にビルドした実際のオブジェクトを使い、テスト用にエンジン処理を複製しない。
$linkLog = Get-ChildItem $projectDir -Filter 'link.command.1.tlog' -Recurse |
    Where-Object { $_.FullName -like '*\x64\Debug\*' } |
    Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName
if (!$linkLog) { throw '先にプロジェクトをDebug x64でビルドしてください。' }
$linkLines = Get-Content $linkLog
$lastHeader = 0
for ($i = 0; $i -lt $linkLines.Count; ++$i) {
    if ($linkLines[$i].StartsWith('^')) { $lastHeader = $i }
}
$linkCommand = $linkLines[($lastHeader + 1)..($linkLines.Count - 1)] -join "`r`n"
$linkCommand = $linkCommand -replace '(?im)^.*[\\/]MAIN\.OBJ\s*$', ''
$linkCommand = $linkCommand -replace '/OUT:"[^"]+"', ('/OUT:"' + $outputDir + '\ComponentSerializationTests.exe"')
$linkCommand = $linkCommand -replace '/PDB:"[^"]+"', ('/PDB:"' + $outputDir + '\ComponentSerializationTests.pdb"')
$linkCommand = $linkCommand -replace '/IMPLIB:"[^"]+"', ('/IMPLIB:"' + $outputDir + '\ComponentSerializationTests.lib"')
$linkCommand = $linkCommand -replace '/ILK:"[^"]+"', ('/ILK:"' + $outputDir + '\ComponentSerializationTests.ilk"')
$linkCommand += "`r`n`"$outputDir\ComponentSerializationTests.obj`""
Set-Content -Encoding Unicode (Join-Path $outputDir 'link.rsp') $linkCommand

[xml]$project = Get-Content (Join-Path $projectDir 'DirectXFrameworkVer2.vcxproj')
$groups = $project.Project.ItemDefinitionGroup | Where-Object { !$_.Condition -or $_.Condition.Contains('Debug|x64') }
$includes = foreach ($group in $groups) {
    foreach ($path in ([string]$group.ClCompile.AdditionalIncludeDirectories).Split(';')) {
        if ($path -and !$path.StartsWith('%')) {
            '/I"' + $path.Replace('$(ProjectDir)', $projectDir + '\') + '"'
        }
    }
}
$compileCommand = @('/nologo','/c','/std:c++20','/MTd','/EHsc','/Zi','/D_DEBUG','/DUNICODE','/D_UNICODE') + $includes + @(
    ('/Fo"' + $outputDir + '\ComponentSerializationTests.obj"'),
    ('/Fd"' + $outputDir + '\test-compiler.pdb"'),
    ('"' + $PSScriptRoot + '\ComponentSerializationTests.cpp"'))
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
set "PATH=$projectDir;$(Join-Path $repo 'x64\Debug');%PATH%"
"$outputDir\ComponentSerializationTests.exe"
exit /b %errorlevel%
"@
$batchPath = Join-Path $outputDir 'run.cmd'
Set-Content -Encoding Default $batchPath $batch
& $env:ComSpec /d /c $batchPath
if ($LASTEXITCODE -ne 0) { throw "Componentテスト失敗: $LASTEXITCODE" }
