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
# 改名前の比較ファイルが展開先に残っていても、現在の ZIP にある直下の JSON だけを比較する。
$archivePath = Join-Path $PSScriptRoot 'AnimationBaseline.zip'
Expand-Archive -LiteralPath $archivePath -DestinationPath $expected -Force
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead($archivePath)
try {
    $expectedFiles = @($archive.Entries | Where-Object { $_.FullName -eq $_.Name -and $_.Name -like '*.json' } |
        ForEach-Object { Get-Item -LiteralPath (Join-Path $expected $_.Name) })
}
finally {
    $archive.Dispose()
}
if (!$expectedFiles.Count) { throw '比較用の JSON がありません。' }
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

    $component = '(?ms)^    \{\r?\n(?:(?!^    \}).)*?^     "Type": "Animator"\r?\n^    \},\r?\n(?=    \{\r?\n(?:(?!^    \}).)*?^     "ModelPass": "Warden_Mesh",)'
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
        '     "EffectorPosition": {'
        '      "x": 0.0,'
        '      "y": 0.0,'
        '      "z": 0.0'
        '     },'
        '     "EffectorRotation": {'
        '      "x": 0.0,'
        '      "y": 0.0,'
        '      "z": 0.0'
        '     },'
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

# 保存結果から対象 GameObject のブロックを取り出し、ほかのオブジェクトや書式に触れずに照合する。
function Get-SavedObjectBlock([string]$json, [string]$name) {
    $pattern = '(?ms)^  \{\r?\n(?:(?!^  \}).)*?^   "Name": "' + [regex]::Escape($name) + '",\r?\n(?:(?!^  \}).)*?^  \}'
    $blocks = [regex]::Matches($json, $pattern)
    if ($blocks.Count -ne 1) { throw "$name の保存ブロックが1件ありません。" }
    return $blocks[0].Value
}

# JSON は C++ の float を保存しているため、小数の丸め誤差だけを許す。
function Assert-HeldVector([psobject]$vector, [double[]]$expectedVector, [string]$field) {
    if ($null -eq $vector -or @($vector.PSObject.Properties).Count -ne 3) { throw "$field の3軸がありません。" }
    $axes = @('x', 'y', 'z')
    for ($axisIndex = 0; $axisIndex -lt $axes.Count; ++$axisIndex) {
        $axis = $axes[$axisIndex]
        $value = $vector.$axis
        if ($null -eq $value -or $value -is [string] -or $value -is [bool] -or
            [Math]::Abs([double]$value - $expectedVector[$axisIndex]) -gt 0.00001) {
            throw "$field の $axis が持ち物の配置の期待値と異なります。"
        }
    }
}

# F-2 の変更項目を検証し、その項目だけ従来の比較から除く。他のゲームオブジェクトと保存順はテキストのまま照合する。
function Remove-VerifiedHeldItemData([string]$observed, [string]$reference, [string]$sceneName) {
    $playerBlock = Get-SavedObjectBlock $observed 'Player'
    $player = $playerBlock | ConvertFrom-Json
    $arms = @($player.Components | Where-Object { $_.Type -ceq 'LimbIK' })
    if ($arms.Count -ne 2) { throw "$sceneName の Player に LimbIK が2件ありません。" }
    $effectorPositions = @(@(-0.017367, 0.059986, 0.010044), @(0.017359, 0.059986, 0.010036))
    for ($role = 0; $role -lt $arms.Count; ++$role) {
        $arm = $arms[$role]
        if (@($arm.PSObject.Properties).Count -ne 7 -or $arm.Enable -ne $true -or
            $arm.LimbRole -ne $role -or [single]$arm.MaxReachRatio -ne [single]0.97 -or
            [single]$arm.SwitchBlendTime -ne [single]0.15) {
            throw "$sceneName の Player の LimbIK ($role) が F-2 の期待値と異なります。"
        }
        Assert-HeldVector $arm.EffectorPosition $effectorPositions[$role] "$sceneName Player LimbIK ($role) EffectorPosition"
        Assert-HeldVector $arm.EffectorRotation @(0, 0, 0) "$sceneName Player LimbIK ($role) EffectorRotation"
    }
    $limbPattern = '(?ms)^    \{\r?\n(?:(?!^    \}).)*?^     "Type": "LimbIK"\r?\n^    \},\r?\n'
    if ([regex]::Matches($playerBlock, $limbPattern).Count -ne 2) {
        throw "$sceneName の Player の LimbIK が基準の保存形式と異なります。"
    }
    $observed = $observed.Replace($playerBlock, [regex]::Replace($playerBlock, $limbPattern, ''))

    # F-3 の試遊後に下隅へ寄せた手の目標を、設置・所持・投擲後に共通のスケールとともに照合する。
    $lighter = @(@(-3.362, -2.368, 5.0), @(-25.4523888, 95.5634308, 77.2294693), 12.0)
    $crowbar = @(@(3.396, -1.955, 5.0), @(2.6848507, -104.9894714, -68.0741959), 3.8)
    $bottle = @(@(3.767, -2.051, 5.15), @(-7.0726113, -101.6744843, -51.9496651), 0.0145)
    $itemSettings = @{ Lighter = $lighter; Crowbar = $crowbar; Bottle_01 = $bottle; Bottle_02 = $bottle }
    $fields = @('HeldPosition', 'HeldRotation', 'HeldScale', 'WorldScale', 'Scale')

    # サイズの変更で設置面から離れないように調整した高さだけを指定する。
    $placedY = @{
        'AlphaScene.json' = @{
            Lighter = -10.355511665344238
            Crowbar = -6.903027057647705
            Bottle_01 = 1.8709620237350464
            Bottle_02 = 1.7348439693450928
        }
        'NPCTestScene.json' = @{
            Crowbar = -9.492597579956055
            Bottle_01 = 1.8709620237350464
            Bottle_02 = 1.7348439693450928
        }
    }
    foreach ($itemName in $itemSettings.Keys) {
        $itemBlock = Get-SavedObjectBlock $observed $itemName
        $originalBlock = Get-SavedObjectBlock $reference $itemName
        $components = ($itemBlock | ConvertFrom-Json).Components
        $owners = @($components | Where-Object { $_.PSObject.Properties['ItemId'] })
        if ($owners.Count -ne 1) { throw "$sceneName の $itemName のアイテムコンポーネントが1件ありません。" }
        $transforms = @($components | Where-Object { $_.Type -ceq 'Transform' })
        if ($transforms.Count -ne 1) { throw "$sceneName の $itemName の Transform が1件ありません。" }

        $heldPosition, $heldRotation, $uniformScale = $itemSettings[$itemName]
        $scale = @($uniformScale, $uniformScale, $uniformScale)
        Assert-HeldVector $owners[0].HeldPosition $heldPosition "$sceneName $itemName HeldPosition"
        Assert-HeldVector $owners[0].HeldRotation $heldRotation "$sceneName $itemName HeldRotation"
        Assert-HeldVector $owners[0].HeldScale $scale "$sceneName $itemName HeldScale"
        Assert-HeldVector $owners[0].WorldScale $scale "$sceneName $itemName WorldScale"
        Assert-HeldVector $transforms[0].Scale $scale "$sceneName $itemName Transform.Scale"

        $itemWithoutF2 = $itemBlock
        foreach ($field in $fields) {
            $pattern = '(?m)^     "' + $field + '": \{\r?\n(?:      "[xyz]": [\d.eE+\-]+,?\r?\n){3}     \},?\r?\n'
            $newFields = [regex]::Matches($itemWithoutF2, $pattern)
            $oldFields = [regex]::Matches($originalBlock, $pattern)
            if ($newFields.Count -ne 1 -or $oldFields.Count -ne 1) {
                throw "$sceneName の $itemName の $field が基準の保存形式と異なります。"
            }
            $itemWithoutF2 = $itemWithoutF2.Replace($newFields[0].Value, $oldFields[0].Value)
        }
        $expectedY = $placedY[$sceneName][$itemName]
        if ($null -ne $expectedY) {
            $pattern = '(?m)^     "Position": \{\r?\n      "x": [\d.eE+\-]+,\r?\n      "y": (?<y>[\d.eE+\-]+),\r?\n      "z": [\d.eE+\-]+\r?\n     \},?\r?\n'
            $newPositions = [regex]::Matches($itemWithoutF2, $pattern)
            $oldPositions = [regex]::Matches($originalBlock, $pattern)
            if ($newPositions.Count -ne 1 -or $oldPositions.Count -ne 1) {
                throw "$sceneName の $itemName の Transform.Position が基準の保存形式と異なります。"
            }
            $newY = $newPositions[0].Groups['y']
            if ([single]$newY.Value -ne [single]$expectedY) {
                throw "$sceneName の $itemName の Transform.Position.y が F-2 の期待値と異なります。"
            }

            # X と Z の値も基準と照合できるよう、Y の数値だけを元の値へ戻す。
            $itemWithoutF2 = $itemWithoutF2.Remove($newY.Index, $newY.Length).Insert($newY.Index, $oldPositions[0].Groups['y'].Value)
        }
        $observed = $observed.Replace($itemBlock, $itemWithoutF2)
    }
    return $observed
}

# 準備済みのシーンは左手も空で開始する。左手専用の空の参照だけを取り除いて従来の保存値を照合する。
function Remove-VerifiedLighterReference([string]$observed, [string]$sceneName) {
    $playerBlock = Get-SavedObjectBlock $observed 'Player'
    $inventories = @(($playerBlock | ConvertFrom-Json).Components | Where-Object { $_.Type -ceq 'PlayerInventory' })
    $pattern = '(?m)^     "LighterUUID": "",\r?\n'
    if ($inventories.Count -ne 1 -or $inventories[0].LighterUUID -cne '' -or
        [regex]::Matches($playerBlock, $pattern).Count -ne 1) {
        throw "$sceneName の PlayerInventory に空の LighterUUID が1件保存されていません。"
    }
    return $observed.Replace($playerBlock, [regex]::Replace($playerBlock, $pattern, ''))
}

# AlphaScene の操作ガイドは瓶とライターの操作を含む11行を収め、上下に8ピクセルずつ余白を取る。
function Get-ControlGuideExpectedJson([string]$original) {
    $size = '(?m)(^     "Size": \{\r?\n      "x": [\d.eE+\-]+,\r?\n      "y": )'
    foreach ($name in @('ControlGuide', 'ControlGuideBackground')) {
        $block = Get-SavedObjectBlock $original $name
        $adjusted = $block -creplace ($size + '200\.0(?=\r?$)'), '${1}248.0'
        $original = $original.Replace($block, $adjusted)
    }

    $entries = @{
        ControlGuideLabel = @('アイテム使用\nアイテム切替', '使用・投げる\n瓶を構える\nアイテム切替\n点火・消火')
        ControlGuideKey = @('左クリック\nホイール', '左クリック\n右クリック（長押し）\nホイール\nL')
    }
    $position = '(?m)(^     "AnchoredPosition": \{\r?\n      "x": [\d.eE+\-]+,\r?\n      "y": )-92\.0(?=\r?$)'
    foreach ($name in $entries.Keys) {
        $block = Get-SavedObjectBlock $original $name
        $adjusted = $block -creplace ($size + '190\.0(?=\r?$)'), '${1}232.0'
        $adjusted = $adjusted -creplace $position, '${1}-116.0'
        $oldRows, $newRows = $entries[$name]
        $adjusted = $adjusted.Replace($oldRows, $newRows)
        $original = $original.Replace($block, $adjusted)
    }
    return $original
}

# F-6 で足した20本だけを各フレームから外し、既存の骨と姿勢をフェーズ0の記録と照合する。
function Get-VerifiedCaptiveBaselinePose([string]$observed) {
    $jointNames = foreach ($side in @('L', 'R')) {
        foreach ($finger in @('Thumb', 'Index', 'Middle', 'Ring', 'Pinky')) {
            "${finger}2.$side"
            "${finger}3.$side"
        }
    }
    $frames = ConvertFrom-Json -InputObject $observed
    foreach ($frame in $frames) {
        foreach ($name in $jointNames) {
            $bone = $frame.bones.PSObject.Properties[$name]
            if ($null -eq $bone -or $bone.Value.Count -ne 16) {
                throw "Captive の基準記録に $name の行列がありません。"
            }
            $frame.bones.PSObject.Properties.Remove($name)
        }
    }
    return ConvertTo-Json -InputObject $frames -Depth 8
}

# F-7 の設定を配布シーンの値と照合してから、追加したコンポーネントとプロパティだけを比較対象から外す。
function Remove-VerifiedFingerCurlData([string]$observed, [string]$sceneName) {
    $scenePath = Join-Path $PSScriptRoot "../DirectXFrameworkVer2/Json/$sceneName"
    $source = Get-Content -LiteralPath $scenePath -Encoding UTF8 -Raw | ConvertFrom-Json
    $playerBlock = Get-SavedObjectBlock $observed 'Player'
    $player = $playerBlock | ConvertFrom-Json
    $sourcePlayer = $source.Objects | Where-Object Name -ceq 'Player'
    $hands = @($player.Components | Where-Object Type -ceq 'FingerCurl')
    $sourceHands = @($sourcePlayer.Components | Where-Object Type -ceq 'FingerCurl')
    if ($hands.Count -ne 2 -or $sourceHands.Count -ne 2) {
        throw "$sceneName の Player に左右の FingerCurl が1件ずつありません。"
    }

    $vectorFields = foreach ($finger in @('Thumb', 'Index', 'Middle', 'Ring', 'Little')) {
        "${finger}Axis"
        "${finger}MaxAngles"
    }
    foreach ($role in @(0, 1)) {
        $hand = @($hands | Where-Object LimbRole -eq $role)
        $sourceHand = @($sourceHands | Where-Object LimbRole -eq $role)
        if ($hand.Count -ne 1 -or $sourceHand.Count -ne 1 -or
            @($hand[0].PSObject.Properties).Count -ne 4 + $vectorFields.Count -or
            $hand[0].Enable -cne $true -or $sourceHand[0].Enable -cne $true -or
            $null -eq $sourceHand[0].SwitchBlendTime -or
            [single]$hand[0].SwitchBlendTime -ne [single]$sourceHand[0].SwitchBlendTime) {
            throw "$sceneName の Player の FingerCurl ($role) の設定が配布値と異なります。"
        }
        foreach ($field in $vectorFields) {
            $expected = $sourceHand[0].$field
            if ($null -eq $expected -or @($expected.PSObject.Properties).Count -ne 3) {
                throw "$sceneName の配布 FingerCurl ($role) に $field の3軸がありません。"
            }
            Assert-HeldVector $hand[0].$field @($expected.x, $expected.y, $expected.z) "$sceneName Player FingerCurl ($role) $field"
        }
    }
    $curlComponent = '^    \{\r?\n(?:(?!^    \}).)*?^     "Type": "FingerCurl",?\r?\n(?:(?!^    \}).)*?^    \}'
    if ([regex]::Matches($playerBlock, "(?ms)$curlComponent").Count -ne 2) {
        throw "$sceneName の FingerCurl の保存形式が異なります。"
    }
    $playerWithoutCurl = [regex]::Replace($playerBlock, "(?ms)$curlComponent,\r?\n", '')
    $playerWithoutCurl = [regex]::Replace($playerWithoutCurl, "(?ms),\r?\n$curlComponent(?=\r?\n   \])", '')
    $observed = $observed.Replace($playerBlock, $playerWithoutCurl)

    $curlField = '(?m)^     "GripCurl": [\d.eE+\-]+,\r?\n'
    $itemNames = @('Lighter', 'Crowbar', 'Bottle_01', 'Bottle_02', 'ClockMinuteHand')
    if ([regex]::Matches($observed, $curlField).Count -ne $itemNames.Count) {
        throw "$sceneName の GripCurl の保存件数が異なります。"
    }
    foreach ($itemName in $itemNames) {
        $itemBlock = Get-SavedObjectBlock $observed $itemName
        $item = @((($itemBlock | ConvertFrom-Json).Components) | Where-Object { $_.PSObject.Properties['ItemId'] })
        $sourceObject = $source.Objects | Where-Object Name -ceq $itemName
        $sourceItem = @($sourceObject.Components | Where-Object { $_.PSObject.Properties['ItemId'] })
        if ($item.Count -ne 1 -or $sourceItem.Count -ne 1 -or
            [regex]::Matches($itemBlock, $curlField).Count -ne 1) {
            throw "$sceneName の $itemName に GripCurl を保存したアイテムが1件ありません。"
        }
        # 時計の分針は Grip を持たないため、保存時に追加されるプロパティの既定値を確認する。
        $expected = 0.0
        if ($itemName -ne 'ClockMinuteHand') {
            $expected = $sourceItem[0].GripCurl
            if ($null -eq $expected -or $expected -le 0.0 -or $expected -gt 1.0) {
                throw "$sceneName の $itemName に0より大きく1以下の GripCurl がありません。"
            }
        }
        if ([single]$item[0].GripCurl -ne [single]$expected) {
            throw "$sceneName の $itemName の GripCurl が配布値と異なります。"
        }
        $observed = $observed.Replace($itemBlock, [regex]::Replace($itemBlock, $curlField, ''))
    }
    return $observed
}

# プレイヤーの Unlit 設定を配布値と照合し、この描画設定だけをフェーズ0の比較対象から外す。
function Remove-VerifiedPlayerUnlit([string]$observed, [string]$sceneName) {
    $source = [IO.File]::ReadAllText((Join-Path $PSScriptRoot "../DirectXFrameworkVer2/Json/$sceneName")) | ConvertFrom-Json
    $sourcePlayer = $source.Objects | Where-Object Name -ceq 'Player'
    $observedPlayerBlock = Get-SavedObjectBlock $observed 'Player'
    $observedPlayer = $observedPlayerBlock | ConvertFrom-Json
    $sourceRenderer = @($sourcePlayer.Components | Where-Object Type -ceq 'SkeletalMeshRenderer')
    $observedRenderer = @($observedPlayer.Components | Where-Object Type -ceq 'SkeletalMeshRenderer')
    if ($sourceRenderer.Count -ne 1 -or $observedRenderer.Count -ne 1 -or
        [bool]$sourceRenderer[0].Unlit -ne [bool]$observedRenderer[0].Unlit) {
        throw "$sceneName の Player の Unlit が配布設定と異なります。"
    }
    if (-not $observedRenderer[0].Unlit) { return $observed }

    $pattern = '(?m)(^     "Type": "SkeletalMeshRenderer"),(\r?\n)     "Unlit": true\r?\n'
    if ([regex]::Matches($observedPlayerBlock, $pattern).Count -ne 1) {
        throw "$sceneName の Player の Unlit の保存形式が異なります。"
    }
    return $observed.Replace($observedPlayerBlock, [regex]::Replace($observedPlayerBlock, $pattern, '$1$2'))
}

foreach ($file in $expectedFiles) {
    $observed = Join-Path $actual $file.Name
    $observedText = [IO.File]::ReadAllText($observed)
    if ($file.Name -in @('AlphaScene.json', 'NPCTestScene.json', 'DebugScene.json', 'ParticleScene.json')) {
        # 各シーンが眼球付きのWardenを1体保存したことを確認し、残りの設定も基準と照合する。
        $eyeModel = '"ModelPass": "Warden_Mesh"'
        if ([regex]::Matches($observedText, [regex]::Escape($eyeModel)).Count -ne 1) {
            throw "$($file.Name) のWardenモデルが配布設定と異なります。"
        }
    }
    if ($file.Name -in @('AlphaScene.json', 'NPCTestScene.json', 'DebugScene.json')) {
        # プレイヤーに使う三振りの順序を敵自身の保存値で検証し、ほかのプロパティを従来の基準と照合する。
        $enemyBlock = Get-SavedObjectBlock $observedText 'Enemy'
        $animation = (($enemyBlock | ConvertFrom-Json).Components | Where-Object Type -ceq 'EnemyAnimator')
        $clips = @('Warden_GreatSwordSlash_A', 'Warden_GreatSwordSlash_B', 'Warden_OneHandSwordCombo')
        $baselineEnemy = $enemyBlock
        for ($i = 0; $i -lt $clips.Count; $i++) {
            $key = 'PlayerAttackAnimation' + ($i + 1)
            if ($animation.$key -cne $clips[$i]) { throw "$($file.Name) の敵の $key が配布設定と異なります。" }
            $baselineEnemy = [regex]::Replace($baselineEnemy, ('(?m)^     "' + $key + '": "' + $clips[$i] + '",\r?\n'), '')
        }
        $observedText = $observedText.Replace($enemyBlock, $baselineEnemy)
    }
    if ($file.Name -in @('AlphaScene.json', 'NPCTestScene.json')) {
        $observedText = Remove-VerifiedPlayerUnlit $observedText $file.Name
        $observedText = Remove-VerifiedGripData $observedText $file.Name
        $observedText = Remove-VerifiedLighterReference $observedText $file.Name
        $observedText = Remove-VerifiedFingerCurlData $observedText $file.Name
    }
    $expectedText = [IO.File]::ReadAllText($file.FullName)
    if ($file.Name -eq 'NPCTestScene.json') {
        # このシーンの保存値は、カメラ・家具の変更が入った c0cf5b87 の E-1 実装前の実測値を使う。
        $expectedText = Get-LookAtExpectedJson ([IO.File]::ReadAllText((Join-Path $expected 'E-1\NPCTestScene.json')))
        $expectedText = Get-LimbIKExpectedJson $expectedText
        $observedText = Remove-VerifiedHeldItemData $observedText $expectedText $file.Name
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
        if ($file.Name -eq 'AlphaScene.json') {
            $expectedText = Get-LimbIKExpectedJson $expectedText
            $expectedText = Get-ControlGuideExpectedJson $expectedText
            $observedText = Remove-VerifiedHeldItemData $observedText $expectedText $file.Name
        }
        if ($observedText -ceq $expectedText) { continue }
    }
    elseif ($file.Name -in @('Captive_Mesh-1.json', 'Captive_Mesh-2.json')) {
        $expectedFrames = ConvertFrom-Json -InputObject $expectedText
        $expectedText = ConvertTo-Json -InputObject $expectedFrames -Depth 8
        $observedText = Get-VerifiedCaptiveBaselinePose $observedText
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
