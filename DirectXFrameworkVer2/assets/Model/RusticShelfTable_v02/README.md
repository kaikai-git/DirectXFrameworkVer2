# 木製テーブル v02

v01を残して、下棚のすのこ板と横桟を削除。天板と四本脚のみ。
木目と傷の細かな密度を抑えた、ローポリホラー向け画像テクスチャへ変更。
寸法・原点・既存家具に合わせた倍率はv01から維持。

| メッシュ | Blender頂点 | Assimp読み込み後の頂点 | 三角形 |
|---|---:|---:|---:|
| GEO_RusticShelfTable_002 |40|88|44|
| COL_RusticShelfTable_002（別ファイル）|40|120|60|

Assimp 5.2.5のConvertToLeftHanded / Triangulate / PreTransformVerticesで実測。
表示FBXのUVとdiffuse画像参照 `textures/T_RusticShelfTable_002.png` を確認。
当たり判定からも棚を削除。五つの閉じた箱で天板と脚を構成。

表示用FBXとtexturesフォルダを相対位置を維持して使用する。
設計寸法は幅1.35m・奥行0.85m・高さ0.75m。
既存家具に合わせた2.9806246757507324倍を頂点へ適用済み。
FBX寸法はX=4.023843、Y高さ=2.235468、Z奥行=2.533531。
シーンJSONおよびPrefabは変更していない。

テクスチャ編集は内蔵imagegenを使用。最終指示はtexture_prompt.txtに保存。
