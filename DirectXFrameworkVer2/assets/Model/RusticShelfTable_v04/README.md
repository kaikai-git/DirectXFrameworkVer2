# 木製テーブル v04

既存家具の世界観に合わせた質感調整版。v01〜v03は保持。
形状・寸法・原点・下棚なしの構成はv03から維持。

## 参照した既存モデル

- AntiqueSideTable_v06: 古い茶系木材、擦れた塗膜、薄い傷と染み。
- HouseDoor_v01: 低光沢の汚れた木目と黒ずみ。
- TVStand_v02: 家具全体の汚れ方と細部密度を確認。

大きな四角いピクセル模様を除去し、自然な木目と汚れへ変更。
内蔵imagegenによる編集で、サイドテーブルとドアの既存画像を参照。
最終指示はtexture_prompt.txt。
BlenderではLinear補間、Roughness=0.94、Specular IOR Level=0.08。
DXのSamplerStateや照明設定は変更していない。

|メッシュ|Blender頂点|Assimp頂点|三角形|
|---|---:|---:|---:|
|GEO_RusticShelfTable_004|40|88|44|
|COL_RusticShelfTable_004（別ファイル）|40|120|60|

Assimp 5.2.5でConvertToLeftHanded / Triangulate / PreTransformVerticesを使用し実測。
表示用のUV・diffuse画像参照textures/T_RusticShelfTable_004.pngを確認。
当たり判定は天板と四本脚の五つの閉じた箱。
設計寸法は幅1.35m・奥行0.85m・高さ0.75m。既存家具の倍率2.9806246757507324を適用済み。

完成Blenderファイル: rustic_shelf_table_v04.blend
表示用と当たり判定用は別FBX。画像の相対フォルダ構成を維持して利用する。
シーンJSONとPrefabの変更は行っていない。
