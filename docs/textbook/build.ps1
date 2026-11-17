<#
.SYNOPSIS
    パーティクルの教科書サイトを組み立てる。

.DESCRIPTION
    chapters.json の順に src/chapters/<slug>.html の本文を読み、共通の枠（src/layout.html）へ入れて site/ に書き出す。
    本文の <!--CODE ...--> は、リポジトリにある実際のソースコードへ置き換える。
    行番号ではなく関数名などの目印でコードを探すため、コードを直したら、このスクリプトを実行し直すだけで教科書のコードも最新になる。
    目印が見つからなくなった場合は、どの章のどの埋め込みかを表示して止まる。

.PARAMETER ArtifactEntry
    claude.ai の Artifact として公開するときの入口ページの出力先。
    Artifact の入口ページは公開時に <!doctype> や <head> を付け足されるため、それらを含まない形で別に書き出す。省略時は書き出さない。

.EXAMPLE
    powershell -NoProfile -ExecutionPolicy Bypass -File docs\textbook\build.ps1
#>
param(
    [string]$ArtifactEntry = ''
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$textbookDir = $PSScriptRoot
$repoRoot = (Resolve-Path (Join-Path $textbookDir '..\..')).Path
$srcDir = Join-Path $textbookDir 'src'
$siteDir = Join-Path $textbookDir 'site'
$siteTitle = '火花で学ぶパーティクル'
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)

function Read-Utf8([string]$path) {
    # BOMの有無にかかわらずUTF-8として読む（BOM付きのC++ソースも、BOMの無いJSONもそのまま扱える）。
    return [System.IO.File]::ReadAllText($path, [System.Text.Encoding]::UTF8)
}

function Write-Utf8([string]$path, [string]$text) {
    $directory = Split-Path -Parent $path
    if (-not (Test-Path $directory)) {
        New-Item -ItemType Directory -Force $directory | Out-Null
    }
    [System.IO.File]::WriteAllText($path, $text, $utf8NoBom)
}

function ConvertTo-HtmlText([string]$text) {
    return $text.Replace('&', '&amp;').Replace('<', '&lt;').Replace('>', '&gt;')
}

# ---------------------------------------------------------------- 章の一覧

# Windows PowerShell 5.1 の ConvertFrom-Json は配列全体を1つの値として返すため、パイプで1章ずつに広げてから配列にする。
$parsedChapters = ConvertFrom-Json (Read-Utf8 (Join-Path $textbookDir 'chapters.json'))
$chapters = @($parsedChapters | ForEach-Object { $_ })
$chapterIndex = @{}
for ($index = 0; $index -lt $chapters.Count; $index++) {
    $chapterIndex[$chapters[$index].slug] = $index
}

function Get-ChapterNumber([string]$slug) {
    if (-not $chapterIndex.ContainsKey($slug)) {
        throw "chapters.json に無い章を参照しています: $slug"
    }
    return $chapterIndex[$slug]
}

# ---------------------------------------------------------------- コードの切り出し

$sourceCache = @{}

function Get-SourceLines([string]$relativePath) {
    if (-not $sourceCache.ContainsKey($relativePath)) {
        $fullPath = Join-Path $repoRoot $relativePath
        if (-not (Test-Path $fullPath)) {
            throw "ファイルが見つかりません: $relativePath"
        }
        $lines = [regex]::Split((Read-Utf8 $fullPath), "\r?\n")
        # ファイル末尾の改行で生じる空の要素は、行として数えない。
        if ($lines.Length -gt 1 -and $lines[$lines.Length - 1] -eq '') {
            $lines = $lines[0..($lines.Length - 2)]
        }
        $sourceCache[$relativePath] = $lines
    }
    return , $sourceCache[$relativePath]
}

function Test-CommentLine([string]$line) {
    $trimmed = $line.Trim()
    return $trimmed.StartsWith('/**') -or $trimmed.StartsWith('*') -or $trimmed.StartsWith('//')
}

function Test-BlankLine([string]$line) {
    return [string]::IsNullOrWhiteSpace($line)
}

function Find-LineContaining($lines, [string]$text, [int]$from, [int]$nth, [string]$context) {
    $found = 0
    for ($i = $from; $i -lt $lines.Length; $i++) {
        if ($lines[$i].IndexOf($text, [System.StringComparison]::Ordinal) -ge 0) {
            $found++
            if ($found -eq $nth) { return $i }
        }
    }
    throw "$context : 「$text」を含む行が見つかりません"
}

function Find-LineStartingWith($lines, [string]$text, [int]$from, [string]$context) {
    for ($i = $from; $i -lt $lines.Length; $i++) {
        if ($lines[$i].StartsWith($text, [System.StringComparison]::Ordinal)) { return $i }
    }
    throw "$context : 「$text」で始まる行が見つかりません"
}

function Find-BlockEnd($lines, [int]$startIndex, [string]$context) {
    # 文字列とコメントの中の括弧は数えずに、最初の { と対になる } の行を探す。
    $depth = 0
    $hasOpened = $false
    $inBlockComment = $false
    for ($i = $startIndex; $i -lt $lines.Length; $i++) {
        $line = $lines[$i]
        $inString = $false
        $quote = [char]0
        $j = 0
        while ($j -lt $line.Length) {
            $c = $line[$j]
            $next = if ($j + 1 -lt $line.Length) { $line[$j + 1] } else { [char]0 }
            if ($inBlockComment) {
                if ($c -eq '*' -and $next -eq '/') { $inBlockComment = $false; $j += 2; continue }
                $j++
                continue
            }
            if ($inString) {
                if ($c -eq '\') { $j += 2; continue }
                if ($c -eq $quote) { $inString = $false }
                $j++
                continue
            }
            if ($c -eq '/' -and $next -eq '/') { break }
            if ($c -eq '/' -and $next -eq '*') { $inBlockComment = $true; $j += 2; continue }
            if ($c -eq '"' -or $c -eq "'") { $inString = $true; $quote = $c; $j++; continue }
            if ($c -eq '{') { $depth++; $hasOpened = $true }
            elseif ($c -eq '}') {
                $depth--
                if ($hasOpened -and $depth -eq 0) { return $i }
            }
            $j++
        }
    }
    throw "$context : 対応する } が見つかりません"
}

function Find-EnclosingStart($lines, [int]$anchorIndex, [string]$context) {
    # 目印の行から上へたどり、目印を囲んでいる { の行を探す（JSONの1つのオブジェクトを丸ごと取り出すため）。
    $level = 0
    for ($i = $anchorIndex - 1; $i -ge 0; $i--) {
        $line = $lines[$i]
        $level += ([regex]::Matches($line, '\}')).Count - ([regex]::Matches($line, '\{')).Count
        if ($level -lt 0) { return $i }
    }
    throw "$context : 目印を囲む { が見つかりません"
}

function Resolve-CodeBlock([hashtable]$attributes, [string]$context) {
    $lines = Get-SourceLines $attributes['path']
    $lastLine = $lines.Length - 1
    while ($lastLine -gt 0 -and (Test-BlankLine $lines[$lastLine])) { $lastLine-- }

    if (-not $attributes.ContainsKey('start')) {
        $first = 0
        $last = $lastLine
    }
    else {
        $nth = if ($attributes.ContainsKey('nth')) { [int]$attributes['nth'] } else { 1 }
        $anchor = Find-LineContaining $lines $attributes['start'] 0 $nth $context
        $end = if ($attributes.ContainsKey('end')) { $attributes['end'] } else { '' }
        $first = $anchor

        if ($end -eq 'enclosing') {
            $first = Find-EnclosingStart $lines $anchor $context
            $last = Find-BlockEnd $lines $first $context
        }
        else {
            # 関数の説明コメントも一緒に読めるよう、目印の直前に続くコメントを含める。
            if (-not ($attributes.ContainsKey('comment') -and $attributes['comment'] -eq 'no')) {
                while ($first -gt 0 -and (Test-CommentLine $lines[$first - 1])) { $first-- }
            }
            if ($attributes.ContainsKey('until')) {
                $last = Find-LineStartingWith $lines $attributes['until'] ($anchor + 1) $context
            }
            elseif ($attributes.ContainsKey('before')) {
                # 次の目印の行と、その説明コメントと、間の空行を除いた所までを取り出す。
                $target = Find-LineContaining $lines $attributes['before'] ($anchor + 1) 1 $context
                $last = $target - 1
                while ($last -gt $anchor -and (Test-CommentLine $lines[$last])) { $last-- }
                while ($last -gt $anchor -and (Test-BlankLine $lines[$last])) { $last-- }
            }
            elseif ($attributes.ContainsKey('lines')) {
                $last = [Math]::Min($anchor + [int]$attributes['lines'] - 1, $lastLine)
            }
            elseif ($end -eq 'block') {
                $last = Find-BlockEnd $lines $anchor $context
            }
            elseif ($end -eq 'eof') {
                $last = $lastLine
            }
            else {
                $last = $anchor
            }
        }
    }
    while ($last -gt $first -and (Test-BlankLine $lines[$last])) { $last-- }

    return @{
        First = $first + 1
        Last = $last + 1
        Total = $lines.Length
        Text = ($lines[$first..$last] -join "`n")
    }
}

function Get-CodeLanguage([string]$path) {
    switch -Regex ([System.IO.Path]::GetExtension($path).ToLowerInvariant()) {
        '^\.(h|hpp|cpp|hlsl|hlsli)$' { return 'cpp' }
        '^\.json$' { return 'json' }
        default { return 'plaintext' }
    }
}

$codeBlockCount = 0

function Expand-CodeBlocks([string]$html, [string]$slug) {
    $pattern = '<!--CODE\s+(.*?)-->'
    return [regex]::Replace($html, $pattern, {
        param($match)
        $attributes = @{}
        foreach ($attribute in [regex]::Matches($match.Groups[1].Value, '(\w+)\s*=\s*(?:"([^"]*)"|''([^'']*)'')')) {
            $value = if ($attribute.Groups[2].Success) { $attribute.Groups[2].Value } else { $attribute.Groups[3].Value }
            # 目印の中の \t はタブとして扱い、字下げを含めた行の書き出しで探せるようにする。
            $attributes[$attribute.Groups[1].Value] = $value.Replace('\t', "`t")
        }
        if (-not $attributes.ContainsKey('path')) {
            throw "${slug}.html : path の無いコードの埋め込みがあります"
        }
        $context = "${slug}.html の $($attributes['path'])"
        $block = Resolve-CodeBlock $attributes $context
        $language = if ($attributes.ContainsKey('lang')) { $attributes['lang'] } else { Get-CodeLanguage $attributes['path'] }
        $name = [System.IO.Path]::GetFileName($attributes['path'])
        $range = if ($block.First -eq 1 -and $block.Last -eq $block.Total) { "全$($block.Total)行" } else { "$($block.First)〜$($block.Last)行目" }
        $script:codeBlockCount++
        $firstLine = ($block.Text -split "`n")[0].Trim()
        Write-Host ("  {0,-34} {1,5}-{2,-5} {3}" -f $name, $block.First, $block.Last, $firstLine.Substring(0, [Math]::Min(48, $firstLine.Length)))
        return '<figure class="code"><figcaption><span class="code-file" title="' + $attributes['path'] + '">' + $name +
            '</span><span class="code-lines">' + $range + '</span></figcaption><pre><code class="language-' + $language + '">' +
            (ConvertTo-HtmlText $block.Text) + '</code></pre></figure>'
    })
}

# ---------------------------------------------------------------- 章番号と参照

function Expand-Tokens([string]$html, [string]$currentSlug) {
    return [regex]::Replace($html, '\{\{(ch|ref|sec|link):([\w-]+)(?::(\d+))?\}\}', {
        param($match)
        $kind = $match.Groups[1].Value
        $slug = $match.Groups[2].Value
        $number = Get-ChapterNumber $slug
        $page = if ($slug -eq $currentSlug) { '' } else { "$slug.html" }
        switch ($kind) {
            'ch' { return [string]$number }
            'ref' {
                if ($slug -eq $currentSlug) { return "第${number}章" }
                return "<a href=""$page"">第${number}章</a>"
            }
            'sec' {
                $section = $match.Groups[3].Value
                return "<a href=""$page#sec-$section"">$number-$section</a>"
            }
            'link' {
                return "<a href=""$slug.html"">第${number}章「$($chapters[$number].title)」</a>"
            }
        }
    })
}

# ---------------------------------------------------------------- ページの組み立て

$headTemplate = Read-Utf8 (Join-Path $srcDir 'head.html')
$layoutTemplate = Read-Utf8 (Join-Path $srcDir 'layout.html')
$indexTemplate = Read-Utf8 (Join-Path $srcDir 'index.html')
$svgDefs = Read-Utf8 (Join-Path $srcDir 'svg-defs.html')

function New-FullDocument([string]$head, [string]$body) {
    return "<!doctype html>`n<html lang=""ja"">`n<head>`n<meta charset=""utf-8"">`n" +
        "<meta name=""viewport"" content=""width=device-width, initial-scale=1, viewport-fit=cover"">`n" +
        $head + "</head>`n<body>`n" + $body + "</body>`n</html>`n"
}

function Get-Toc([string]$currentSlug) {
    $items = for ($i = 0; $i -lt $chapters.Count; $i++) {
        $chapter = $chapters[$i]
        $current = if ($chapter.slug -eq $currentSlug) { ' aria-current="page"' } else { '' }
        "        <li><a href=""$($chapter.slug).html""$current><span class=""num"">第${i}章</span><span>$($chapter.title)</span></a></li>"
    }
    return "<ol>`n" + ($items -join "`n") + "`n      </ol>"
}

function Get-Pager([int]$index) {
    $links = @()
    if ($index -gt 0) {
        $previous = $chapters[$index - 1]
        $links += "<a class=""prev"" href=""$($previous.slug).html""><span class=""pager-dir"">← 前の章</span><span>第$($index - 1)章　$($previous.title)</span></a>"
    }
    if ($index -lt $chapters.Count - 1) {
        $following = $chapters[$index + 1]
        $links += "<a class=""next"" href=""$($following.slug).html""><span class=""pager-dir"">次の章 →</span><span>第$($index + 1)章　$($following.title)</span></a>"
    }
    return "<nav class=""pager"" aria-label=""前後の章"">" + ($links -join '') + "</nav>"
}

Write-Host "教科書を組み立てます: $siteDir"
for ($index = 0; $index -lt $chapters.Count; $index++) {
    $chapter = $chapters[$index]
    $sourcePath = Join-Path $srcDir "chapters\$($chapter.slug).html"
    if (-not (Test-Path $sourcePath)) {
        throw "本文のファイルがありません: src\chapters\$($chapter.slug).html"
    }
    Write-Host "第${index}章 $($chapter.title)"
    $content = Expand-CodeBlocks (Read-Utf8 $sourcePath) $chapter.slug
    $content = Expand-Tokens $content $chapter.slug

    $body = $layoutTemplate.Replace('{{svg_defs}}', $svgDefs)
    $body = $body.Replace('{{number}}', [string]$index)
    $body = $body.Replace('{{chapter_count}}', [string]$chapters.Count)
    $body = $body.Replace('{{title}}', $chapter.title)
    $body = $body.Replace('{{toc}}', (Get-Toc $chapter.slug))
    $body = $body.Replace('{{pager}}', (Get-Pager $index))
    # 本文は最後に入れ、本文の中の文字が枠の記法として置き換えられないようにする。
    $body = $body.Replace('{{content}}', $content)
    $head = $headTemplate.Replace('{{page_title}}', "第${index}章 $($chapter.title)｜$siteTitle")
    Write-Utf8 (Join-Path $siteDir "$($chapter.slug).html") (New-FullDocument $head $body)
}

$listItems = for ($i = 0; $i -lt $chapters.Count; $i++) {
    $chapter = $chapters[$i]
    "      <li><a href=""$($chapter.slug).html""><span class=""num"">第${i}章</span><span class=""name"">$($chapter.title)</span><span class=""summary"">$($chapter.summary)</span></a></li>"
}
$chapterList = "<ol class=""chapter-list"">`n" + ($listItems -join "`n") + "`n    </ol>"
$indexBody = Expand-Tokens ($indexTemplate.Replace('{{svg_defs}}', $svgDefs).Replace('{{chapter_list}}', $chapterList)) ''
$indexHead = $headTemplate.Replace('{{page_title}}', $siteTitle)
Write-Utf8 (Join-Path $siteDir 'index.html') (New-FullDocument $indexHead $indexBody)

# 見た目とスクリプトは src\assets を正として、毎回 site\assets へ写す。
$assetsSource = Join-Path $srcDir 'assets'
$assetsTarget = Join-Path $siteDir 'assets'
New-Item -ItemType Directory -Force $assetsTarget | Out-Null
Copy-Item -Path (Join-Path $assetsSource '*') -Destination $assetsTarget -Recurse -Force

if ($ArtifactEntry -ne '') {
    Write-Utf8 $ArtifactEntry ($indexHead + $indexBody)
    Write-Host "Artifact の入口ページ: $ArtifactEntry"
}

Write-Host "完了: $($chapters.Count)章、コードの埋め込み $codeBlockCount か所"
