# 木製テーブル v03

v02から形状・寸法・原点を維持。下棚なし、天板と四本脚のみ。
テクスチャを粗いピクセルと少ない色調の木目へ描き直し、細密な傷や写実的な繊維を除去。
Blenderでは画像補間Closest、Roughness=1、Specular IOR Level=0。
DX側には画像の粗い模様自体が渡る。Blenderの補間設定はDXのSamplerStateを変更しない。

|メッシュ|Blender頂点|Assimp頂点|三角形|
|---|---:|---:|---:|
|GEO_RusticShelfTable_003|40|88|44|
|COL_RusticShelfTable_003（別ファイル）|40|120|60|

Assimp 5.2.5でConvertToLeftHanded / Triangulate / PreTransformVerticesを指定して確認。
表示用FBXのUV・diffuse画像参照を確認。texturesフォルダとの相対位置を維持して利用する。
当たり判定は天板と脚の五つの閉じた箱。シーンJSONとPrefabは変更しない。
設計寸法は幅1.35m・奥行0.85m・高さ0.75m、既存家具のアセット倍率2.9806246757507324を適用済み。

画像は内蔵imagegenで編集。最終生成指示はtexture_prompt.txtに保存。
before_v03_unsaved_snapshot.blendは切り替え前の未保存状態を保護したコピーで、完成版はrustic_shelf_table_v03.blend。
