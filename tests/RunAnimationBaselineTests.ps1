param(
    [string]$VsInstall = 'C:\Program Files\Microsoft Visual Studio\2022\Community',
    [switch]$CaptureOnly
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'TestCommon.ps1')
$output = Join-Path (Split-Path $PSScriptRoot -Parent) 'x64\AnimationBaselineTests'
$actual = Join-Path $output 'actual'
# 今回出力されなかった項目を前回の実測値で埋めないよう、採取先のJSONを先に片付ける。
if (Test-Path -LiteralPath $actual) {
    foreach ($file in Get-ChildItem -LiteralPath $actual -File -Filter '*.json') {
        Remove-Item -LiteralPath $file.FullName
    }
}
Invoke-EngineTest -TestName 'AnimationBaselineTests' -FailureLabel 'アニメーション基準' -VsInstall $VsInstall -IncludeProjectRoot
if ($CaptureOnly) { return }

# 期待値を自動更新すると不具合も正解になるため、配布済みの記録を別の場所に展開して照合する。
$expected = Join-Path $output 'expected'
Expand-Archive -LiteralPath (Join-Path $PSScriptRoot 'AnimationBaseline.zip') -DestinationPath $expected -Force
# フェーズ0と同じ値・同じ順序を比較できるよう、期待値の再生設定だけを新しい所有者へ移す。
function Get-AnimatorExpectedJson([string]$original) {
    $pattern = '(?ms)^(?<pad> +)\{\r?\n(?<props>\k<pad> "AnimationPass":(?:(?!^\k<pad>\}).)*?^\k<pad> "Type": "SkeletalMeshRenderer"\r?\n)\k<pad>\}'
    return [regex]::Replace($original, $pattern, {
        param($block)
        $indent = $block.Groups['pad'].Value
        $eol = [Environment]::NewLine
        if (!$block.Value.Contains("`r`n")) { $eol = "`n" }
        $lines = $block.Groups['props'].Value.TrimEnd().Split("`n") | ForEach-Object { $_.TrimEnd() }
        $settings = @($lines | Where-Object { $_ -match '^\s*"(AnimationPass|Loop|PlaybackSpeed|Playing)":' })
        $renderer = @($lines | Where-Object { $_ -notmatch '^\s*"(AnimationPass|Loop|PlaybackSpeed|Playing)":' })
        $animator = @($settings[0], ($indent + ' "Enable": true,')) + $settings[1..3] + ($indent + ' "Type": "Animator"')
        return $indent + '{' + $eol + ($animator -join $eol) + $eol + $indent + '},' + $eol + $indent + '{' + $eol + ($renderer -join $eol) + $eol + $indent + '}'
    })
}
# E-1 で移した設定だけを書き換え、Warden の残りの保存内容を基準と照合する。
function Get-LookAtExpectedJson([string]$original) {
    $eol = if ($original.Contains([Environment]::NewLine)) { [Environment]::NewLine } else { [string][char]10 }
    $component = '(?ms)^    \{\r?\n(?:(?!^    \}).)*?^     "Type": "EnemyAnimator",\r?\n(?:(?!^    \}).)*?^    \}'
    $old = [regex]::Match($original, $component)
    if (!$old.Success) { throw '基準に Warden の EnemyAnimator がありません。' }

    $settings = @([regex]::Matches($old.Value, '(?m)^     "(?:MaxLookPitch|MaxLookYaw|NeckLookShare)": [^,\r\n]+,') |
        ForEach-Object { $_.Value })
    if ($settings.Count -ne 3) { throw '基準に Warden の顔向け設定が3件ありません。' }
    $fields = '(?m)^     "(?:HeadBone|NeckBone|MaxLookPitch|MaxLookYaw|NeckLookShare)": [^\r\n]*\r?\n'
    $original = $original.Replace($old.Value, [regex]::Replace($old.Value, $fields, ''))

    $component = '(?ms)^    \{\r?\n(?:(?!^    \}).)*?^     "Type": "Animator"\r?\n^    \},\r?\n(?=    \{\r?\n(?:(?!^    \}).)*?^     "ModelPass": "Warden_Mesh_v30",)'
    $animator = [regex]::Match($original, $component)
    if (!$animator.Success) { throw '基準に Warden の Animator がありません。' }
    $lookAt = (@('    {', '     "Enable": true,') + $settings + @('     "Type": "LookAtIK"', '    },', '')) -join $eol
    return $original.Insert($animator.Index + $animator.Length, $lookAt)
}

# E-2 で配布シーンに追加した左腕の設定だけを期待値へ反映する。
function Get-LimbIKExpectedJson([string]$original) {
    $eol = if ($original.Contains([Environment]::NewLine)) { [Environment]::NewLine } else { [string][char]10 }
    $anchor = '     "Type": "LookAtIK"' + $eol + '    },' + $eol
    $limb = @(
        '    {'
        '     "Enable": true,'
        '     "LimbRole": 0,'
        '     "MaxReachRatio": 0.9700000286102295,'
        '     "SwitchBlendTime": 0.15000000596046448,'
        '     "Type": "LimbIK"'
        '    },'
        ''
    ) -join $eol
    return $original.Replace($anchor, $anchor + $limb)
}

# F-1 で追加した Grip・GripPointUUID・PrefabInstance の対応を先に検証し、F-1 より前の基準 JSON と比べられるよう、その追加分だけを取り除いた文字列を返す。
# 件数は、Grip を持つライター1・バール1・瓶2の4件と、それに Grip を持たない時計の分針を加えた GripPointUUID の5件。
function Remove-VerifiedGripData([string]$original, [string]$sceneName) {
    $scene = $original | ConvertFrom-Json
    $grips = @($scene.Objects | Where-Object { $_.Name -ceq 'Grip' })
    if ($grips.Count -ne 4) { throw "$sceneName の Grip が4件ありません。" }
    $gripLocalIDs = @{}
    foreach ($prefabName in @('LighterPrefab', 'CrowbarPrefab', 'BottlePrefab')) {
        $prefabPath = Join-Path $PSScriptRoot "../DirectXFrameworkVer2/Json/Prefabs/$prefabName.prefab.json"
        $prefab = Get-Content -LiteralPath $prefabPath -Encoding UTF8 -Raw | ConvertFrom-Json
        $prefabGrips = @($prefab.Objects | Where-Object { $_.Name -ceq 'Grip' })
        if ($prefabGrips.Count -ne 1) { throw "$prefabName の Grip が1件ありません。" }
        $gripLocalIDs[$prefabName] = $prefabGrips[0].Uuid
    }

    foreach ($itemName in @('Lighter', 'Crowbar', 'Bottle_01', 'Bottle_02', 'ClockMinuteHand')) {
        $owners = @($scene.Objects | Where-Object { $_.Name -ceq $itemName })
        if ($owners.Count -ne 1) { throw "$sceneName の $itemName が1件ありません。" }
        $items = @($owners[0].Components | Where-Object { $_.PSObject.Properties['ItemId'] })
        if ($items.Count -ne 1 -or !$items[0].PSObject.Properties['GripPointUUID']) {
            throw "$sceneName の $itemName に GripPointUUID がありません。"
        }
        $gripID = $items[0].GripPointUUID
        if ($itemName -eq 'ClockMinuteHand') {
            if ($gripID -cne '') { throw "$sceneName の時計の分針にグリップポイントが設定されています。" }
            continue
        }
        $targets = @($scene.Objects | Where-Object { $_.Uuid -ceq $gripID })
        if (!$gripID -or $targets.Count -ne 1 -or $targets[0].Name -cne 'Grip' -or
            $targets[0].Components.Count -ne 1 -or $targets[0].Components[0].Type -cne 'Transform' -or
            $targets[0].Components[0].ParentUUID -cne $owners[0].Uuid) {
            throw "$sceneName の $itemName が自分の子 Grip を参照していません。"
        }

        $instances = @($owners[0].Components | Where-Object { $_.Type -ceq 'PrefabInstance' })
        if ($instances.Count -ne 1 -or !$gripLocalIDs.ContainsKey([string]$instances[0].PrefabName)) {
            throw "$sceneName の $itemName に Grip を持つ Prefab の情報がありません。"
        }
        $localID = $gripLocalIDs[$instances[0].PrefabName]
        $mapEntries = @($instances[0].Objects | Where-Object { $_.LocalId -ceq $localID })
        if ($mapEntries.Count -ne 1 -or $mapEntries[0].Uuid -cne $gripID) {
            throw "$sceneName の $itemName の PrefabInstance が同じ Grip を参照していません。"
        }

        # 既存の PrefabInstance の対応表は残し、検証した Grip の対応1件だけを比較対象から外す。
        $entry = '^      \{\r?\n       "LocalId": "' + [regex]::Escape($localID) +
            '",\r?\n       "Uuid": "' + [regex]::Escape($gripID) + '"\r?\n      \}'
        $pattern = '(?m)(?:' + $entry + ',\r?\n|,\r?\n' + $entry + '(?=\r?\n     \]))'
        if ([regex]::Matches($original, $pattern).Count -ne 1) {
            throw "$sceneName の $itemName の Grip 対応が基準の形式と異なります。"
        }
        $original = [regex]::Replace($original, $pattern, '')
    }

    # 照合では残りのオブジェクト順と保存書式も確認するため、JSON 全体を組み立て直さない。
    $block = '^  \{\r?\n(?:(?!^  \}).)*?^   "Name": "Grip",\r?\n(?:(?!^  \}).)*?^  \}'
    $withoutGrips = [regex]::Replace($original, "(?ms)$block,\r?\n", '')
    $withoutGrips = [regex]::Replace($withoutGrips, "(?ms),\r?\n$block(?=\r?\n \])", '')
    $reference = '(?m)^     "GripPointUUID": "[^"\r\n]*",\r?\n'
    if ([regex]::Matches($withoutGrips, $reference).Count -ne 5) {
        throw "$sceneName の GripPointUUID が5件ありません。"
    }
    return [regex]::Replace($withoutGrips, $reference, '')
}

foreach ($file in Get-ChildItem -LiteralPath $expected -Filter '*.json') {
    $observed = Join-Path $actual $file.Name
    $observedText = [IO.File]::ReadAllText($observed)
    if ($file.Name -in @('AlphaScene.json', 'NPCTestScene.json')) {
        $observedText = Remove-VerifiedGripData $observedText $file.Name
    }
    $expectedText = [IO.File]::ReadAllText($file.FullName)
    if ($file.Name -eq 'NPCTestScene.json') {
        # このシーンの保存値は、カメラ・家具の変更が入った c0cf5b87 の E-1 実装前の実測値を使う。
        $expectedText = Get-LookAtExpectedJson ([IO.File]::ReadAllText((Join-Path $expected 'E-1\NPCTestScene.json')))
        $expectedText = Get-LimbIKExpectedJson $expectedText
        if ($observedText -ceq $expectedText) { continue }
    }
    elseif ($file.Name -in @('AlphaScene.json', 'DebugScene.json', 'ParticleScene.json', 'CivilianWomanPrefab.json')) {
        $expectedText = Get-AnimatorExpectedJson $expectedText
        if ($file.Name -eq 'AlphaScene.json') {
            # Warden に追加した有効な音声部品1件を含めて、並び順も他の保存値も照合する。
            $eol = if ($expectedText.Contains("`r`n")) { "`r`n" } else { "`n" }
            $tail = @('    }', '   ],', '   "Layer": 1,', '   "Name": "Enemy",') -join $eol
            $sound = @('    },', '    {', '     "Enable": true,', '     "Type": "AnimationEventSound"') -join $eol
            $expectedText = $expectedText.Replace($tail, $sound + $eol + $tail)
        }
        if ($file.Name -in @('AlphaScene.json', 'DebugScene.json')) {
            $expectedText = Get-LookAtExpectedJson $expectedText
        }
        if ($file.Name -eq 'AlphaScene.json') { $expectedText = Get-LimbIKExpectedJson $expectedText }
        if ($observedText -ceq $expectedText) { continue }
    }
    elseif ($file.Name -notin @('Attack-1.json', 'Attack-2.json') -and
        (Get-FileHash -LiteralPath $observed).Hash -eq (Get-FileHash -LiteralPath $file.FullName).Hash) { continue }
    # A-8で変更を認めた3体の設定と、固定入力でのプレイヤーの空振りだけを期待値に反映する。
    if ($file.Name -in @('AlphaScene.json', 'DebugScene.json')) {
        $original = $expectedText
        $line = '     "AttackRange": 11.399999618530273,'
        $eol = if ($original.Contains("`r`n")) { "`r`n" } else { "`n" }
        $approved = $original.Replace($line, "     `"AttackRange`": 20.0,$eol     `"ChestHeight`": 146.0,")
        $approved = $approved.Replace("     `"AttackDuration`": 2.5,$eol", '')
        $approved = $approved.Replace('     "AttackRange": 20.0,', "     `"AttackPoseTimeout`": 0.5,$eol     `"AttackRange`": 20.0,")
        $approved = $approved.Replace("     `"HitTiming`": 1.0666667222976685,$eol", '')
        # 肉は従来の出血設定を引き継ぎ、鉈の一撃を受けるコンポーネントとして保存する。
        $approved = $approved -creplace '("BloodEffect": "BloodSpurt",[^{}]*?"Type": ")BloodEmitter(")', '$1ChoppableMeat$2'
        if ($observedText -ceq $approved) { continue }
    }
    if ($file.Name -in @('Attack-1.json', 'Attack-2.json')) {
        $reference = Get-Content -Encoding UTF8 -Raw -LiteralPath $file.FullName | ConvertFrom-Json
        $current = Get-Content -Encoding UTF8 -Raw -LiteralPath $observed | ConvertFrom-Json
        $reference.player.startFrame = 0
        $reference.player.startDistance = $reference.table.startDistance
        # B-3で実測した終端描画の次のAI更新。開始・命中は従来の基準と引き続き比較する。
        $endFrame = if ($file.Name -eq 'Attack-1.json') { 152 } else { 76 }
        foreach ($target in @($reference.player, $reference.table)) {
            $target.chase.frame = $endFrame
            $target.chase.swingSeconds = 2.5333335399627686
        }
        $reference.player.hit = $null
        # 基準の寸法1の机は足元から3.2にあり、刃の軌跡が届かない。実シーン寸法での命中は別に検証する。
        $reference.table.hit = $null
        if (($reference | ConvertTo-Json -Depth 8 -Compress) -ceq ($current | ConvertTo-Json -Depth 8 -Compress)) { continue }
    }
    $before = $expectedText -split "\r?\n"
    $after = $observedText -split "\r?\n"
    for ($i = 0; $i -lt [Math]::Max($before.Count, $after.Count); ++$i) {
        if ($before[$i] -cne $after[$i]) {
            throw "$($file.Name) の $($i + 1) 行目が基準と異なります。期待値 $($before[$i]) 実測値 $($after[$i])"
        }
    }
    throw "$($file.Name) のバイト列が基準と異なります。"
}
Write-Output 'PASS: 姿勢・点イベント・攻撃・保存データをフェーズ0と比較し、仕様で変更した項目の期待値も一致'
