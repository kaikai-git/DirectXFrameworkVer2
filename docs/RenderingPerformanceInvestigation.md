# AlphaSceneの描画性能調査ログ

2026年12月3日（JST）に、DirectXFrameworkVer2 `dev`（`f37ff4ca`）のDirectX 11描画を NVIDIA GeForce RTX 3060 で計測した。

`AlphaScene` で約30 FPSという報告を受け、ライトの評価、影生成、画面更新の待ちを調べた。ポイントライトを点灯したまま影だけを止めると、影生成のCPU時間が **32.62 msから5.92 ms** に減った。複数のポイントライトとその影を使う前提で、まず影の各面で繰り返しているCPU処理を減らす。Debug版のGameViewとSceneViewの `Present` は別途計測し、編集ビューの更新頻度を見直す。

## 現行のライトと影の処理

有効なライトを登録順で最大32灯まで送り、モデルと窓ガラスのピクセルシェーダーは実際の灯数だけ候補を調べる。`AlphaScene` の保存データには13灯があり、そのうち8灯が有効だった。内訳はポイント5灯、スポット3灯。プレイ中の灯数はスイッチやライターの状態で変わる。 [ライト収集](../DirectXFrameworkVer2/Source/System/Render/Light/LightManager.cpp#L145) · [モデルのライト評価](../DirectXFrameworkVer2/Shader/ModelPixelShader.hlsl#L88) · [ガラスのライト評価](../DirectXFrameworkVer2/Shader/WindowGlassPixelShader.hlsl#L82)

影生成は全ウィンドウで共有し、スポット1灯につき1面、ポイント1灯につき6面を毎フレーム描く。各面でシーンを走査し、静的メッシュのワールド境界を作って視錐台カリングを行った後、残ったサブセットを描画する。 [影パス](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L72) · [シーン走査](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L271) · [境界計算](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp#L145)

## Play中の影生成の実測

既存の `FrameCostProfileTests` を使用した。`AlphaScene` のPlay中を `Camera0` から1920×1080の非表示ウィンドウに描画した。開始時のオブジェクト数は310。各条件で20フレームをウォームアップし、続く120フレームの区間時間を集計した。ライトは点灯したまま、影の上限だけを変えた。GPU時間はD3D11のタイムスタンプで計測した。 [計測コード](../tests/FrameCostProfileTests.cpp#L78)

| 計測順と設定 | 更新 CPU | 影生成 CPU | 影生成 GPU | シーン CPU | シーン GPU | ポスト処理・UI CPU | ポスト処理・UI GPU |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1. スポット上限10・ポイント上限10 | 7.02 | 32.62 | 5.32 | 1.84 | 6.36 | 0.31 | 5.15 |
| 2. ポイント影のみ無効 | 6.37 | 5.92 | 0.39 | 1.47 | 4.03 | 0.30 | 3.33 |
| 3. 全影を無効 | 6.42 | 0.01 | 0.00 | 4.77 | 5.02 | 1.59 | 1.51 |
| 4. スポット上限10・ポイント上限10に戻す | 6.82 | 32.60 | 6.14 | 1.45 | 8.25 | 0.42 | 0.49 |

単位はms。シーン区間には不透明モデル、ガラス、透明描画を含む。条件は同じシーンで順に実行したため、各条件でプレイが進行する。GPUの無効なタイムスタンプは集計から除外されるが、有効サンプル数は出力されない。CPUとGPUは並行して動くため、表の全列を足してフレーム時間に換算することはできない。

ポイント影を切ったとき、影生成のCPU時間は **26.70 ms減少**した。影を戻すと32.60 msに戻った。60 FPSの1フレームは約16.7 msなので、この条件では影生成のCPU区間だけでその時間を超えている。計測から分かるのは現行の影パス全体の差で、シーン走査、境界更新、描画命令発行の個別の時間は未計測。

別途、Debug版のEdit画面で同じ影設定を切り替えたところ、描画ライト数は8灯のまま、影のパス数は **33 → 3**、カリング後の影の描画命令数は **2,658 → 279** だった。カリング前の候補数は **7,293 → 663**。 [影の統計表示](../DirectXFrameworkVer2/Source/System/Render/Shadow/ShadowRenderer.cpp#L328)

## Debug版の画面更新の実測

Debug版はGameViewとSceneViewを毎フレーム描き、各ウィンドウが順に `Present(1, 0)` を呼ぶ。Release版はGameViewだけを作る。ウィンドウごとの時間を記録する一時ビルドを使い、`AlphaScene` のEdit中に各条件を56フレーム実行した。切り替え直後の20フレームを除き、36フレームの平均を取った。 [ウィンドウ構成](../DirectXFrameworkVer2/Source/System/Meta/Application.cpp#L26) · [Presentの計測箇所](../DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp#L137) · [DXGIの同期仕様](https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgiswapchain-present)

| 計測順と設定 | フレーム間隔 | CPU側の描画時間 | GameViewの `Present` | SceneViewの `Present` |
| --- | ---: | ---: | ---: | ---: |
| 1. 通常の影、両ビューを描画・更新 | 105.93 | 34.80 | 30.09 | 30.12 |
| 2. ポイント影のみ無効、両ビューを描画・更新 | 87.23 | 16.58 | 29.99 | 30.23 |
| 3. 設定2からSceneViewの `Present` のみ省略 | 52.75 | 16.54 | 30.16 | 0.00 |
| 4. 設定2からSceneViewの描画と `Present` を省略 | 44.97 | 8.80 | 30.16 | 0.00 |
| 5. 設定1に戻す | 105.12 | 34.11 | 30.12 | 30.04 |

単位はms。描画時間は `Present` 呼び出し区間を除いたCPU側の経過時間。設定2と3では描画時間がほぼ同じで、SceneViewの画面更新を省くとフレーム間隔が **34.48 ms短縮**した。`Present` の所要時間にはその環境での表示やドライバー側の待ちが含まれ得る。報告された約30 FPSの条件とRelease実行時の内訳は未計測。

## 複数のポイントライトを使うための改善案

1. **ポイント影5灯でCPUの内訳を測る。** 遮蔽物の収集、ワールド境界の更新、ライトの各面でのカリング、描画命令の発行を区間別に測る。ポイント影の上限0〜1灯は負荷比較や暫定設定に使える。スポット3灯を維持すると、ポイント影0灯で3パス、1灯で9パスになる。1灯時の時間は未計測。
2. **影の各面で繰り返す処理を減らす。** 遮蔽物の一覧とワールド境界をフレーム内で共有し、各ライトの影響範囲で候補を絞ってから各面のカリングを行う。同じライト配置・近い画角で影生成のCPU時間と描画命令数を比較する。 [シーン走査](../DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp#L271) · [境界計算](../DirectXFrameworkVer2/Source/Component/Common/MeshRenderer.cpp#L145) · [影の描画命令](../DirectXFrameworkVer2/Source/System/Render/Shadow/ShadowRenderer.cpp#L217)
3. **固定の壁や床の深度を使い回す。** 固定部分の描画コストが大きければ、ライトごとに深度をキャッシュし、可動部分の影を合成する。ライトの位置や照射範囲、固定の遮蔽物が変わった場合は、該当するキャッシュを更新する。
4. **ライト単位で影を設定できるようにする。** `LightComponent` に設定を追加し、`AssignShadows` で影の候補を選ぶ。画質設定で上限を設ける場合は、窓越しの敵など演出に必要な影を優先できるようにする。影の設定は点灯・消灯とAI用の照度から独立させる。 [影の割り当て](../DirectXFrameworkVer2/Source/System/Render/Light/LightManager.cpp#L70) · [AI用照度](../DirectXFrameworkVer2/Source/System/Render/Light/LightManager.cpp#L186)

Debug版では、Play中のSceneViewを低頻度で更新するか、一時停止できるようにする。GameViewとSceneViewの `Present` を個別に計測し、GameViewだけのReleaseも同じシーンと画角で測る。

Play中の区間計測は、最新のDebug x64ビルドを用意し、リポジトリ直下から `./tests/RunFrameCostProfileTests.ps1` を実行すると再確認できる。Debug画面では「パフォーマンス」の「描画」と「画面切り替えの待ち」、「影の設定」の実行パス数とカリング前後の描画数を記録する。ウィンドウ別の比較に使った一時ビルドは破棄済み。 [実行スクリプト](../tests/RunFrameCostProfileTests.ps1) · [パフォーマンス表示](../DirectXFrameworkVer2/Source/System/Debug/Debugger.cpp#L224)

## 一般的なエンジンでの対策

- Unity URPのForward+は多数のリアルタイムライトを扱える。デスクトップなどでは1カメラあたり最大256灯を照明に使える。実際の負荷は画面内での重なり方や影設定によって変わる。Unity HDRPでは、1フレームに描くシャドウマップ数にも上限を設定できる。 [Unity URPの描画方式](https://docs.unity.cn/6000.0/Documentation/Manual/urp/rendering-paths-introduction.html) · [Unity HDRPの影マップ上限](https://github.com/Unity-Technologies/Graphics/blob/master/Packages/com.unity.render-pipelines.high-definition/Documentation~/Shadows-in-HDRP.md#control-the-maximum-number-of-shadows-on-screen)
- 複数のポイントライトに影を付ける場合も、エンジンは生成した深度を再利用できる。Unreal Engineの公式例では、影付きポイントライト3灯の深度描画は、固定部分のキャッシュを使うと約14 msから約1 msになった。Unity HDRPにも固定部分の影を再利用しつつ、可動物の影を毎フレーム描く設定がある。 [Unreal Engineの影キャッシュ](https://dev.epicgames.com/documentation/unreal-engine/movable-light-mobility-in-unreal-engine#shadow-map-caching) · [Unity HDRPの混合キャッシュ](https://docs.unity.cn/Packages/com.unity.render-pipelines.high-definition@16.0/manual/Shadows-in-HDRP.html)

## Forward+の移行見積もり

DX11のまま、不透明モデルの試作は**3〜5人日**、静的・スキンメッシュ、窓ガラス、複数ビューとリサイズの対応、回帰確認まで含めた本実装は**試作込み8〜15人日**と見積もった。画面タイルごとにライトを絞るため、数十灯が部屋ごとに分散する場合や、現行の32灯上限を超えて表示する場合に価値がある。 [AMDのDX11実装例](https://gpuopen.com/learn/forwardplus11-directx-11-sdk-sample/)

現状の8灯前後では、追加の深度描画とライト選別のコストを考慮し、性能予算には短縮0 msを置く。仮に32灯からタイル平均8灯に絞り、候補チェックの現行コストが2.0 ms、追加処理が0.4 msなら、単純計算では1.1 msの短縮となる。この値は条件付きの試算。Forward+だけを導入した場合、現行の影生成パス数はそのままなので、今回計測したポイント影のCPU負荷には別の対策が必要になる。 [既存の移行メモ](../DirectXFrameworkVer2/Docs/MultipleLightsShadow_解説資料.md#13-forwardへ移行するときの境界)
