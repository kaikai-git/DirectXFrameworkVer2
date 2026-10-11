# 棚付き木製テーブル v01

参考画像の四本脚・厚い天板・すのこ棚を再現。家具上の小物は含めない。
画像テクスチャに木目、擦れ、染み、汚れを含め、Base Colorへ接続している。

- 表示用: `GEO_RusticShelfTable_001.fbx`
- 当たり判定用: `COL_RusticShelfTable_001.fbx`（描画しない）
- Blender: `rustic_shelf_table_v01.blend`
- テクスチャ: `textures/T_RusticShelfTable_001.png`
- 原点: 床面中央
- 設計寸法: 幅1.35m × 奥行0.85m × 高さ0.75m
- 既存AntiqueSideTable_v06と同じアセット倍率2.9806246757507324を頂点へ適用済み。表示メッシュの追加Scaleは1。
- FBXのローカル寸法: X=4.023843 / Y高さ=2.235468 / Z奥行=2.533531。実際のゲーム内寸法は配置時のTransformに依存する。

| メッシュ | Blender頂点 | Assimp読み込み後の頂点 | 三角形 |
|---|---:|---:|---:|
| 表示用 |96|200|100|
| 当たり判定用（別ファイル）|48|144|72|

Assimp 5.2.5で、エンジンと同じConvertToLeftHanded / Triangulate / PreTransformVerticesを使用して実測。
UVあり、diffuse画像参照 `textures\T_RusticShelfTable_001.png` を確認。
FBXは四角形を維持して出力し、Assimpで三角形化する。書き出し時に三角形化すると、現在の読み込み設定では頂点が重複し300頂点になるため避ける。

表示用は隠れた脚の端面・接合部の端面を省略。当たり判定は閉じた六つの箱で、すのこの隙間は省略。
FBXとtexturesフォルダは相対位置を保つ。シーンへの配置・Prefab作成は今回行っていない。

テクスチャは内蔵imagegenで生成。生成指示は `texture_prompt.txt` に保存。
