# 古い木製テレビ台 v02

v01の木目を粗いピクセル調に変更し、細かな繊維や傷を大きな色ムラへまとめました。汚れ・剥がれ・輪染みを残し、反射を弱めてレトロなローポリゲームの見た目へ寄せています。形状と寸法はv01を維持しています。

- `tv_stand_v02.blend`: 画像内包の制作ファイル。
- `GEO_TVStand_002.fbx`: 表示モデル。Blender 60頂点、Assimp 196頂点、100三角形。
- `COL_TVStand_002.fbx`: 別コリジョン。Blender 40頂点、Assimp 120頂点、60三角形。
- `textures/T_TVStand_002.png`: 組み込みimage_genでv01を粗いピクセル調へ変更した木目。画像補間はClosest。
- `texture_prompt.txt`: 編集に使用したプロンプト全文。
- `preview_tv_stand_v02.png`: 調整後のレンダリング。
- `assimp_validation_v02.json`: プロジェクトと同じAssimp設定で頂点数・法線・UV・外部画像参照を確認した記録。

設計寸法は幅1.05m、奥行0.57m、高さ0.78m。既存家具と同じ倍率2.9806246757507324を焼き込み。原点は床面中央、FBXはY-up。v01は元のフォルダに保持。プレビュー用カメラ・照明・床はFBXに含みません。

`Json/Prefabs/TVStandPrefab.prefab.json` から配置できます。ルートのMeshRendererはv02の表示モデルと木目を参照し、既存家具に合わせてScaleを5.3に設定しています。子の `TVStandCollision` は描画・影を無効にした専用COLモデルとMeshColliderを使用し、天板・幕板の範囲と四本脚に沿った当たり判定を保持します。初期位置は原点、レイヤーは既存家具と同じ1です。
