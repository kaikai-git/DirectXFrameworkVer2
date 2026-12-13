# 屋敷の家具モデル v01

> 制作時の記録です。現在のゲーム用フォルダにある FBX は `GEO_BloodyFridge.fbx`、`GEO_DirtyBed.fbx` です。

血痕のある古い冷蔵庫と、汚れた寝具のベッドを作成しました。形状はローポリ寄りに抑え、色数をくすませた手描き風テクスチャを使用しています。

| 家具 | 描画モデル | 当たり判定 | 三角形数 |
|---|---|---|---:|
| 冷蔵庫 | `GEO_BloodyFridge.fbx` | `COL_BloodyFridge_001.fbx` | 396 |
| ベッド | `GEO_DirtyBed.fbx` | `COL_DirtyBed_001.fbx` | 510 |

冷蔵庫は上下に分かれた扉と取っ手、塗装の剥がれ、錆、前面に垂れる暗い血痕を表現しています。ベッドは木製フレーム、汚れと擦れのあるマットレス、しわを付けた掛け布団、枕で構成しています。ベッドには血痕を入れていません。

`GEO_` と `COL_` は別FBXです。コライダーは家具ごとに単純な箱形状にしています。ゲーム内では `COL_` を描画せず、物理・ナビメッシュ用として使用してください。

FBXの形状には、既存の `House_Floorplan_v08` に合わせて一様倍率 `2.9806247` を焼き込んであります。DirectX/Assimp読み込み後の目安寸法は、冷蔵庫が約 幅2.50 × 奥行2.27 × 高さ5.63、ベッドが約 幅4.71 × 奥行6.32 × 高さ3.04 です。配置時に追加の倍率を掛けず、位置と回転を設定してください。

`house_furniture_v01.blend` は2モデルを並べた確認用シーン、`preview_house_furniture.png` はそのレンダーです。生成スクリプトは `build_house_furniture_v01.py`、FBXのAssimp読み込み確認結果は `assimp_validation.json` にあります。

## テクスチャ

- `textures/T_BloodyFridge.png`
- `textures/T_DirtyBed.png`

両テクスチャは192×192に縮小し、BlenderのマテリアルではNearest（最近傍）補間にしています。FBXの相対参照は `textures/` 以下です。

## Prefab

- `Json/Prefabs/FridgePrefab.prefab.json`
- `Json/Prefabs/BedPrefab.prefab.json`

AlphaSceneの既存 `HouseDoor_Standard` と同じルート倍率5.3を設定し、家具同士の実寸比が保たれるようにしました。プレハブ内のBoxColliderは表示メッシュに合わせた簡易形状です。Prefabは作成しましたが、AlphaSceneへの配置は行っていません。
