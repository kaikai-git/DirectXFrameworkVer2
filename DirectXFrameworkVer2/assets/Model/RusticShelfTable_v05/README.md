# 木製テーブル v05

v04の色味・汚れ・家具の雰囲気を維持し、細い木目や微細な傷だけを少し簡略化。
v03の大きなピクセル模様は使用しない。形状・寸法・原点は維持、下棚なし。
内蔵imagegenで画像を編集。最終指示はtexture_prompt.txtに保存。

| メッシュ | Blender頂点 | Assimp頂点 | 三角形 |
|---|---:|---:|---:|
|GEO_RusticShelfTable_005|40|88|44|
|COL_RusticShelfTable_005（別ファイル）|40|120|60|

Assimp 5.2.5のConvertToLeftHanded / Triangulate / PreTransformVerticesで実測。
UVとdiffuse画像参照textures/T_RusticShelfTable_005.pngを確認。
Blender: Linear補間、Roughness=0.94、Specular IOR Level=0.08。
当たり判定は天板・四本脚の五つの箱。設計寸法1.35×0.85×0.75m、既存家具の倍率2.9806246757507324を適用済み。
旧版は保存。シーンJSONとPrefabは変更していない。
FBXとtexturesフォルダの相対位置を維持して利用する。
