# 古い革張りソファーセット v01

> 制作時の記録です。現在のゲーム用フォルダにある FBX は `GEO_Sofa_OneSeat.fbx`、`GEO_Sofa_TwoSeat.fbx` です。

二人掛けと一人掛けを、くすんだ赤茶色の革張り・低い木製台座でそろえました。これまでの家具と同じ粗いドット状の画像で、擦れ、色落ち、ひび、縫い目を表現しています。座面の厚みと隙間、面取りした肘掛け、後傾した背もたれは実形状です。

## 使用するファイル

| 用途 | 二人掛け | 一人掛け |
|---|---|---|
| 編集用 | `sofa_two_seat_v01.blend` | `sofa_one_seat_v01.blend` |
| 表示用 | `GEO_Sofa_TwoSeat.fbx` | `GEO_Sofa_OneSeat.fbx` |
| 当たり判定 | `COL_Sofa_TwoSeat_001.fbx` | `COL_Sofa_OneSeat_001.fbx` |
| 確認画像 | `preview_sofa_twoseat.png` | `preview_sofa_oneseat.png` |

`vintage_sofa_set_v01.blend`には両モデルと並べて比較する`PREVIEW_SofaSet_v01`シーンがあります。`preview_sofa_set.png`は二つを並べた確認画像です。個別Blenderファイルは対応するソファーのシーンだけを含みます。

`textures/T_VintageSofa.png`を共用しています。FBXと相対配置を保ってください。Blenderファイルには画像を埋め込んでいます。各表示モデルは1メッシュ・1マテリアルです。当たり判定用の箱は表示用と別FBXです。

## 寸法・原点

| モデル | 設計寸法（幅×奥行×高さ） | DirectX寸法（X×Y×Z） |
|---|---|---|
| 二人掛け | 1.62 × 0.82 × 0.88m | 約4.82861 × 2.62295 × 2.44411 |
| 一人掛け | 0.96 × 0.82 × 0.88m | 約2.86140 × 2.62295 × 2.44411 |

床面中央が原点です。BlenderではZが上・-Yが前、DirectXではYが上・-Zが前です。前後の外接範囲は設計座標で-0.395～+0.425mです。

既存家具と同じ倍率2.9806247を頂点に適用済みです。現在のHouseDoor_Standard等と同じシーンへ単独配置する場合は追加Scale 5.3が目安です。同倍率の親オブジェクトの子として配置する場合、ローカルScaleは1にしてください。

## 頂点数と確認

| 用途 | Blender頂点数 | Assimp読み込み後 | 三角形数 |
|---|---:|---:|---:|
| 二人掛け表示用全体 | 64 | 192 | 100 |
| 一人掛け表示用全体 | 56 | 168 | 88 |
| 二人掛け当たり判定 | 8 | 24 | 12 |
| 一人掛け当たり判定 | 8 | 24 | 12 |

両方とも表示用全体で200頂点以下です。プロジェクトのAssimp DLLと読み込みフラグで、法線、三角形化、表示用UV、Diffuse画像参照を確認しました。非多様体辺と面積ゼロの面は0です。当たり判定はソファー全体を覆う箱で、座面の凹みは近似しています。

単体と並べた状態のBlenderレンダーを確認済みです。DirectX実画面での表示確認、シーン配置、着席処理は含みません。

## プレファブ

`Json/Prefabs/SofaTwoSeatPrefab.prefab.json`（二人掛け）と`Json/Prefabs/SofaOneSeatPrefab.prefab.json`（一人掛け）を使用してください。

各プレファブは表示・影を有効にしたMeshRenderer、Transform、BoxColliderを持ちます。表示モデルと共通テクスチャを参照し、当たり判定は表示モデルと当たり判定用FBXの外接範囲を覆う箱です。床面中央を配置基準とし、位置・回転は初期値、Scaleは既存家具と同じ5.3です。Scale 5.3の親の下に配置する場合はローカルScaleを1にしてください。

プレファブJSON、モデル・画像参照、当たり判定の範囲を検証済みです。着席などのゲーム処理は付けていません。

画像は組み込みimage_genで生成し、最終プロンプトは`imagegen_prompt.txt`に保存しました。制作スクリプトは`build_sofas.py`、読み込み検証は`verify_assimp.py`、寸法と検証結果は`sofa_manifest.json`と`assimp_validation.json`です。
