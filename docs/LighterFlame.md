# ライター炎の実装・検証メモ

`LighterPrefab` と AlphaScene のライターに、芯から伸びる16コマの炎を追加しました。点火は `LighterItem::IsLit()` を唯一の判定元とし、消火は描画時にも即反映します。コミットは行っていません。

## 描画と時間の扱い

- Scene Pass の不透明物体の直後に半透明パスを追加。深度は ReadOnly、両面描画、炎は SRC_ALPHA / ONE の加算です。ポストプロセス前のSceneテクスチャへ描くため、既存のVHS・視界ぼかしを通ります。加算の炎はソートしません。
- 各ウィンドウのビュー逆行列からカメラ位置・上方向を取得。芯からカメラへ向く単位法線に対してワールド上を投影し、その投影を板の縦軸に使います。上×法線で右軸を作り、正規直交する向きにします。
- 見下ろすほど投影長で高さを縮めますが、最低35%を残します。真上の退化時はカメラの上へ切り替えます。画像内 V=0.9 の点が芯へ一致するよう中心位置を補正するため、点火時の伸長・見下ろし時の縮小でも根元は移動しません。
- 炎はライターの直接の子です。親子行列の軸長から寸法を取得し、所持・床置きのスケールへ追従します。ライターの回転に対しても炎の縦方向はワールドの上を基準にします。
- 点火は0.12秒の三次ease-out。消火は即時。Edit / Pauseは時間を進めず、点火中なら先頭コマ・完成時の大きさを表示します。Edit / Pauseではライト強度を変更しません。
- 揺れは重み `0.5 / 0.3 / 0.2`、60秒内の周期数 `73 / 131 / 211` の正弦波の和です。重みの合計が1なので必ず±1以内に収まります。FNV-1aでUUIDから位相を作り、明るさ・高さ・再生コマに個体差を付けます。
- ライトは StartRuntime で記録したIntensityへ揺れを掛けます。現在値へ乗算し続けないため増幅・減衰が蓄積しません。`LightFlickerAmount=0` は基準強度を維持します。ライトの位置・色・範囲は変更していません。
- 専用Pixel Shaderはb8の48バイト定数を使用。C++でサイズをstatic_assertし、前後コマのRGBを補間、明るさをalphaに出します。照明を受けず、ShadowCasterへも参加しません。描画後は元のブレンドとb8を復元し、パス終了時にReadWrite / BS_NONE / 裏面除去へ戻します。

## 素材と調整値

参考画像に合わせて初期指定から変更した値は、板の高さ **0.05→0.032m** と明るさ **0.8→1.0** です。素材の胴を広げ、中心を淡い琥珀から明るい暖色のクリームへ寄せ、弱い橙色のにじみを加えました。根元の位置、ライト自体の基準強度・色・位置・範囲、アニメーション速度は維持しています。

生成方法・色・再現性・画像ハッシュは [素材README](../DirectXFrameworkVer2/assets/Image/Effect/LighterFlame/README.md) に記録しています。numpyと固定シード7の周期関数だけで、輪郭線のない、胴のふっくらした炎を作ります。参考画像に合わせた暖色のクリーム色の中心から橙・暗い赤橙の外縁へ落とし、暗い青紫は根元のごく小さな部分だけに入れています。

| 調整箇所 | 既定値 | 用途 |
| --- | --- | --- |
| LighterFlame の Local Position | (0.0075, 0.0415, 0) | 芯の先端＝炎の根元 |
| LighterFlame の Local Scale | (0.018, 0.032, 1) | 幅・高さ。親のHeldScale / WorldScaleに追従 |
| Brightness / Tint | 1.0 / (1,1,1) | 炎の明るさ・色味 |
| Columns / Rows / FrameCount | 4 / 4 / 16 | スプライトシートの分割 |
| FramesPerSecond | 18 | アニメーション速度 |
| BaseAnchorV | 0.9 | 素材内の根元。素材を変えたときに調整 |
| MinViewHeightRatio | 0.35 | 真上から見たときに残す高さ |
| IgnitionDuration | 0.12秒 | 点火時の立ち上がり |
| FlickerAmount | 0.12 | 明るさ±12%、高さ±6% |
| LightFlickerAmount | 0.15 | ライト強度±15%。0で停止 |

## 検証結果

Debug x64はプロジェクト既定の **v143 / Visual Studio 2022** でビルド成功。Visual Studio 18 / v145でも成功しています。リポジトリルートからの実行例：

```powershell
& 'C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe' .\DirectXFrameworkVer2\DirectXFrameworkVer2.vcxproj /p:Configuration=Debug /p:Platform=x64 /p:PreferredToolArchitecture=x64 /m
powershell -ExecutionPolicy Bypass -File .\tests\RunLighterFlameTests.ps1
```

新規 `RunLighterFlameTests.ps1` は実エンジンのDebugオブジェクトをリンクして実行します。JSONのないfixtureで開いたDebugSceneで実Componentを組み、GPU描画には非表示のWin32ウィンドウを使っています。

- コマ・混合率・UV・16→1ループ、不正な分割値の制限：成功。
- 横・斜め上・ほぼ真上・真上での軸の直交、カメラ向き、上の投影、縮小下限、根元固定、NaN防止：成功。
- 点火の0→1、再点火、Updateを待たない消火、揺れ範囲・位相、シーンごとの基準ライト強度、揺れ0、Edit / Pauseでの時間・強度保持：成功。
- 炎の子をライトより先に追加した状態でのUse / IsLit、収納時の描画対象除外、有効Componentだけの呼出、UIレイヤー除外：成功。
- `ps_5_0` + `D3DCOMPILE_ENABLE_STRICTNESS` の実コンパイル：成功。
- GPUで実コンポーネントを描画して読み戻し、点火時の画素出力、実際に手前へ描いた不透明板での完全な遮蔽、消火・収納時の画素ゼロ、ブレンド・深度・裏面除去の復元：成功。
- LighterPrefabの生成、AlphaSceneから抽出したライター階層を実ローダーへ渡した結果の親子関係・Property・PrefabInstance対応表：成功。全シーンの敵・演出の起動は行っていません。
- 素材の再生成一致、512×1024のサイズ、全コマ8pxの黒余白、ループ端の差分：成功。
- JSONの既存部分をHEADと意味比較し、炎とLocalId対応の追加以外が変わっていないことを確認。BOM・CRLF、差分の日本語Doxygen・数式の意図コメント、`git diff --check` を確認。

既存テストの結果：

| テスト | 結果 |
| --- | --- |
| ComponentSerialization | 成功。登録54種類 |
| WakeUpCutscene | 成功。既存のGPU視界ぼかし検証を含む |
| Prefab | 成功 |
| ShadowRendering / ShadowLightSelection | 成功 |
| EditorState / RectTransformHierarchy | 成功 |
| LightSwitch / ItemPickupMarker / GrandfatherClock | 成功 |
| BGMFader | PowerShell 7で成功。Windows PowerShell 5.1は既存スクリプトのBOM欠落で構文エラー |
| ShaderSmokeTest / OutlineSmokeTest | 成功。現在の中間出力ディレクトリを指定して実行 |
| TextRendererSmokeTest / PenetrationMathTest | 成功 |
| ItemPickupPrompt | 既存の `GetOutlineHighlighted()` 参照が現行MeshRendererに存在せずコンパイル失敗 |
| Television | 旧 `CRT_Television_v03.prefab.json` を参照。ファイルが存在せず空入力のJSON解析で失敗 |
| GameClear | Windows PowerShell 5.1はBOM欠落で構文エラー。PowerShell 7では入力スタブの `InputAction::currentActionMap` 未定義でリンク失敗 |
| CapsuleColliderSmokeTest | 既存テストがprivateのFactory一覧と削除済み `ApplyPendingSceneChange()` を参照しコンパイル失敗 |
| PlayerCrouchClearanceTest | 既存テストが削除済み `ApplyPendingSceneChange()` を参照しコンパイル失敗 |

失敗した既存テストや対応するAPIは今回変更していません。無関係な修正は加えていません。

手持ち・床置き・見下ろし時の実ゲームの見た目、風防との重なり、VHSとの色・明るさの相性は目視未確認です。GPUテストは描画と遮蔽の動作を確認するもので、アートの最終調整を保証するものではありません。

## 変更・追加ファイル

パスはリポジトリルート基準です。

描画基盤：

- `DirectXFrameworkVer2/Source/Component/Base/Component.h`
- `DirectXFrameworkVer2/Source/GameObject/Base/GameObject.h`
- `DirectXFrameworkVer2/Source/GameObject/Base/GameObject.cpp`
- `DirectXFrameworkVer2/Source/Scene/Base/Scene.h`
- `DirectXFrameworkVer2/Source/Scene/Base/Scene.cpp`
- `DirectXFrameworkVer2/Source/System/Render/Renderer.h`
- `DirectXFrameworkVer2/Source/System/Render/Renderer.cpp`
- `DirectXFrameworkVer2/Source/System/Render/RenderPipeline.cpp`
- `DirectXFrameworkVer2/Source/System/Render/SpriteQuadRenderer.h`
- `DirectXFrameworkVer2/Source/System/Render/SpriteQuadRenderer.cpp`

炎・点火・登録：

- `DirectXFrameworkVer2/Source/Component/Item/LighterFlameRenderer.h`（追加）
- `DirectXFrameworkVer2/Source/Component/Item/LighterFlameRenderer.cpp`（追加）
- `DirectXFrameworkVer2/Shader/FlamePixelShader.hlsl`（追加）
- `DirectXFrameworkVer2/Source/Component/Item/LighterItem.h`
- `DirectXFrameworkVer2/Source/Component/Item/LighterItem.cpp`
- `DirectXFrameworkVer2/Source/Component/Common/LightComponent.h`
- `DirectXFrameworkVer2/Source/Component/Common/LightComponent.cpp`
- `DirectXFrameworkVer2/Source/Component/ComponentFactory.cpp`
- `DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj`
- `DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj.filters`

配置データ：

- `DirectXFrameworkVer2/Json/Prefabs/LighterPrefab.prefab.json`
- `DirectXFrameworkVer2/Json/AlphaScene.json`

素材・テスト・資料（追加）：

- `DirectXFrameworkVer2/assets/Image/Effect/LighterFlame/generate_lighter_flame.py`
- `DirectXFrameworkVer2/assets/Image/Effect/LighterFlame/T_LighterFlame_Sheet_001.png`
- `DirectXFrameworkVer2/assets/Image/Effect/LighterFlame/preview_lighter_flame_001.png`
- `DirectXFrameworkVer2/assets/Image/Effect/LighterFlame/README.md`
- `tests/LighterFlameTests.cpp`
- `tests/RunLighterFlameTests.ps1`
- `docs/LighterFlame.md`（本資料）
