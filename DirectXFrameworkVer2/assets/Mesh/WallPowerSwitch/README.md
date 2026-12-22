# 壁スイッチ v05：無表記・傾きなし

> 制作時の記録です。現在のゲーム用フォルダにある FBX は `GEO_WallSwitchBody.fbx`、`GEO_WallSwitchButton.fbx` です。

v04から縁とネジ周囲の黒ずみ、ネジ下の汚れ筋、ボタンの手垢、黄ばみを少し増やしました。形状・UV・寸法・固定姿勢は維持。I/O表記はありません。回転アニメーション・ON/OFFのタイムラインマーカーはありません。ボタンの出っ張りは前面から3mmです。

- wall_power_switch_v05.blend：制作データ。
- GEO_WallSwitchBody.fbx：Blender 20頂点、Assimp 72頂点、36三角形。
- GEO_WallSwitchButton.fbx：Blender 8頂点、Assimp 24頂点、12三角形。
- 表示合計：Blender 28頂点、Assimp 96頂点、48三角形。
- COL_WallPowerSwitch_005.fbx：別コリジョン。Blender 8頂点、Assimp 24頂点、12三角形。固定姿勢に合わせ奥行き1.9cmの箱へ縮小。
- textures/T_WallPowerSwitch.png：組み込み画像生成ツールで旧版を編集。条件は[texture_prompt.txt](texture_prompt.txt)に保存。

本体とボタンは別メッシュを維持。ゲーム内で同一ルートの子にする場合、本体位置は0、ボタン位置は `(0, 0, -0.0357674961)` エンジン単位、回転0です。Blender側はボタン取付位置 `(0, -0.0357674961, 0)`、回転0。FBXのボタン自体は厚み中央が原点です。

設計寸法は幅10.5cm、高さ19cm、プレート厚み1.4cm。既存家具と同じ倍率2.9806246757507324を適用済み。本体原点は壁側背面中央です。

Assimpで合計頂点数・三角形・法線・UV・画像参照を検証済み。DX側assets/Modelへ出力済みです。旧版は保持。電源制御コード・Prefab・シーン配置は変更していません。

