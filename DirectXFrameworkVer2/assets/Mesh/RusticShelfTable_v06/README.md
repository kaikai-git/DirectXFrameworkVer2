# 木製テーブル v06

v05のローポリ向けの木材表現を維持し、ホラー向けに汚れを追加。
天板の黒茶色の染み・擦れ・灰緑色のカビ、継ぎ目の汚れ、脚元の湿気による黒ずみを画像に反映。
色と模様は画像テクスチャに含め、特殊なプロシージャルノードを使用しない。
形状・寸法・原点は維持、下棚なし。旧バージョンを保持。

| メッシュ | Blender頂点 | Assimp頂点 | 三角形 |
|---|---:|---:|---:|
|GEO_RusticShelfTable_006|40|88|44|
|COL_RusticShelfTable_006（別ファイル）|40|120|60|

Assimp 5.2.5のConvertToLeftHanded / Triangulate / PreTransformVerticesで実測。
UVとdiffuse画像参照textures/T_RusticShelfTable_006.pngを確認。
Blender: Linear補間、Roughness=0.94、Specular IOR Level=0.08。
コリジョンは天板と四本脚の五つの閉じた箱。
設計寸法1.35×0.85×0.75m、既存家具の倍率2.9806246757507324を適用済み。
表示用FBXとtexturesフォルダの相対位置を維持して利用する。
シーンJSONは変更していない。
Prefabは `Json/Prefabs/TablePrefab.prefab.json` に作成済み。
ルートは表示用メッシュ、子は非描画の専用コリジョンメッシュとMeshCollider。
ルートScaleは既存のSideTablePrefab・BedPrefabと同じ5.3、子Scaleは1。
原点は床面中央。Prefabs一覧をRefreshし、TablePrefabをInstantiateして配置する。
JSON構造・親子参照・モデルキーとテクスチャの存在は検証済み。ゲーム上の配置・接触操作は未確認。

画像編集は内蔵imagegenを使用。最終生成指示はtexture_prompt.txtに保存。
