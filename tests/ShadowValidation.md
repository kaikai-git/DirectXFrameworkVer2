# 複数ライト影の仕様と検証

仕組みとコードの読み方は [複数ライトの影と32灯描画 ― 実装解説](../DirectXFrameworkVer2/Docs/MultipleLightsShadow_解説資料.md) を参照。

## 今回の仕様

- 有効なComponentかつ有効なGameObjectのライトを、登録順で先頭32灯まで描画する。距離による並べ替えは行わない。
- 33灯目以降は描画対象外とし、Shadow Settingsのoverflowへ数を表示する。
- 描画対象内で影の生成条件を満たすライトを、種類ごとに登録順で最大10灯選ぶ。選外ライトは影なしで照明に寄与する。
- 発光強度が正、位置とrangeが有限、rangeがnear（0.1）より大きいことを影生成の条件とする。スポットは方向と角度も検証する。
- 影番号は描画用コピーだけに設定する。CalculateIlluminationとIsLightVisibleの処理は変更しない。
- スポットは10スライスのTexture2DArray、ポイントは10キューブ・60面のTextureCubeArrayを使う。
- 各Passの視錐台で静的メッシュのワールドAABBを判定する。境界を取得できないメッシュ・スキンメッシュは描画する。
- 設定変更は次フレームに反映し、GameViewとSceneViewは同じ影と設定を共有する。
- 解像度変更に失敗した場合は旧リソースを維持し、Shadow Settingsに失敗を表示する。

## 負荷と計測

- 最大Pass数: スポット10 + ポイント10 × 6 = **70回/フレーム**。ウィンドウ数では増えない。
- 既定解像度: スポット512、ポイント256。
- R32深度本体: スポット10 MiB + ポイント15 MiB = **25 MiB（約26.2 MB）**。ビュー等の管理領域は含まない。
- ポイント512の場合は60 MiB（約62.9 MB）。両種類を2048にした場合は合計1120 MiB。
- Shadow SettingsのShadow passesは実行したPass数。Draws before / after cullingはサブセット単位のDrawIndexed数で、スキンメッシュなどの非カリング対象も含む。
- 全ライトを評価する現状のForward描画に加え、影生成の負荷が発生する。将来Forward+へ移行しても、ShadowMap生成Passの削減は別途必要。

## 自動テスト

Debug x64の本体を先にビルドする。Visual Studioが別の場所にある場合は-VsInstallを指定する。

```powershell
$env:PATH = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer;' + $env:PATH
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests/RunShadowLightSelectionTests.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests/RunShadowRenderingTests.ps1
```

- ShadowLightSelectionTests: GPU初期化なし。登録順、32灯上限と超過数、種類別影番号、0〜10の上限、無効・非アクティブ・影生成不可ライト、前フレームの番号リセット、Componentを変更しないこと、描画対象外への影割り当て防止、六面の方向・Up・投影深度・視錐台、描画上限外のライトによるAI照度を確認する。
- ShadowRenderingTests: 実際のHLSLリフレクションでCPUとの定数配置を照合。六方向に箱を置き、スポット10・ポイント10の全70Passを描画する。本番シェーダーの比較関数を呼び出し、全70面で箱の手前が非遮蔽、奥が遮蔽になることをGPUで確認する。解像度変更と空フレームも確認する。

## Playでの目視確認

1. AlphaSceneを開き、Shadow Settingsを表示する。スポット512・ポイント256、両上限10、Enable Shadows有効を確認する。
2. Playし、天井ランプと壁掛けランプ付近で、床・壁・物体に影が出ることを確認する。影の有効切り替えと強さ0〜1で、直接光の影だけが変化することを確認する。
3. 電気スイッチを切り替え、消えたライトの照明と影が残らないことを確認する。
4. ポイントライトの上下と六方向に遮蔽物を置き、キューブ面の境界をまたいで動かす。影の反転・欠落、自己シャドウの縞、影の浮きを確認する。
5. スポットとポイントの上限を片方ずつ0にし、その種類だけ影が消えることを確認する。照明自体は残る。
6. 解像度を切り替え、次フレームから反映されること、GameViewとSceneViewで設定が一致することを確認する。
7. 静的メッシュを回転・非一様スケール・負スケールで配置し、視錐台の端で必要な影が消えないことを確認する。スキンメッシュの影も確認する。
8. 33灯以上ある状態でoverflowを確認する。カメラ移動で選択順が変わらず、ライトを無効化すると後続のライトが繰り上がることを確認する。

目視確認時はシーン、設定、Shadow passes、Draws before / after cullingを記録する。自動テストの固定配置の数値とAlphaSceneの実測値を混同しない。

## 検証結果（2026-10-14）

- Debug x64 / Release x64: 全再ビルド成功、エラー0。両構成とも未変更の `Shader/PostProcess/Vignette.hlsli:45` に既存のX3206警告が1件ある。今回変更したC++とHLSLの新規警告は0。
- ShadowLightSelectionTests: PASS。GPUを初期化せず検証。
- ShadowRenderingTests: PASS。**70Pass、候補Draw数420回・実行したDrawIndexedは70回**。候補数は実行70回とカリングで省略した350回の合計。これは六方向の箱を使う固定テスト配置の統計であり、カリングを無効にした描画を別途実行して測った値ではない。全70面の遮蔽・非遮蔽比較も成功。
- LightSwitchTests / ItemPickupMarkerTests / EditorStateTests / PrefabTests / ComponentSerializationTests: それぞれ別プロセスで実行し、全件PASS。
- ItemPickupPromptTests: 指定どおり対象外。
- AlphaSceneでのPlay目視確認、実シーンのDraw数とフレーム時間、キューブ境界や実モデルでのバイアス品質は未確認。上記手順で確認する。
- 差分の日本語コメント・Doxygen・行列/深度/カリング/バイアスの説明を確認済み。

ビルドログはリポジトリの `x64/shadow-debug-build.log` と `x64/shadow-release-build.log`、テストログは `x64/<テスト名>-shadow-run.log` に出力している。

## 変更ファイル一覧

本体側のパスは `DirectXFrameworkVer2/` 配下。

| ファイル | 変更内容 |
| --- | --- |
| `Source/System/Render/Light/LightType.h` | 32灯、shadowIndex、CPUレイアウト検証 |
| `Source/System/Render/Light/LightManager.h` / `.cpp` | 登録順の収集、超過数、影割り当て、各面の行列・視錐台 |
| `Source/System/Render/ShadowTypes.h` | CPUのフレーム情報とGPUの影定数を分離 |
| `Source/System/Render/Shadow/ShadowRenderer.h` / `.cpp` | 種類別配列、各Pass、設定UI、統計、解像度の遅延変更 |
| `Source/System/Render/RenderPipeline.h` / `.cpp` | 共有影を種類別・面別に生成 |
| `Source/Component/Common/MeshRenderer.cpp` | 八頂点のワールド変換と各PassのAABBカリング |
| `Shader/CommonModel.hlsli` | 32灯とshadowIndexのGPUレイアウト |
| `Shader/ModelPixelShader.hlsl` | 種類別の影サンプリングと各ライトへの適用 |
| `DirectXFrameworkVer2.vcxproj` / `.filters` | 新しい検証ファイルを非ビルド項目として登録 |
| `../tests/ShadowLightSelectionTests.cpp` / `RunShadowLightSelectionTests.ps1` | GPU不要の選択・数学・照度テスト |
| `../tests/ShadowRenderingTests.cpp` / `RunShadowRenderingTests.ps1` | GPU描画、定数配置、カリング、解像度変更のテスト |
| `../tests/ShadowSamplingTest.hlsl` | 本番の影関数を呼び出すGPU検証 |
| `../tests/ShadowValidation.md` | 仕様・検証結果・目視確認手順 |
