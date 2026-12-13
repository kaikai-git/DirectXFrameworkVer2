# ドア封鎖用の木板 v03

> 制作時の記録です。現在のゲーム用フォルダにある FBX は `GEO_DoorBarricadePlank.fbx` です。

v02の欠け・割れ・釘・UV・寸法を維持し、テクスチャを粗いドット状の木目に変更しました。写実的な細い繊維を整理し、レトロなローポリモデルに合う色のまとまりにしています。Blenderの画像補間はClosestです。

- `door_barricade_plank_v03.blend`：編集用。板単体のシーンと`PREVIEW_PlankOnDoor_v03`の取り付け例があります。
- `GEO_DoorBarricadePlank.fbx`：表示用。Blender 64頂点／Assimp 196頂点／108三角形。
- `COL_DoorBarricadePlank_003.fbx`：当たり判定の箱。Blender 8頂点／Assimp 24頂点／12三角形。
- `textures/T_Plank_Lofi.png`：新しい画像。FBXと相対配置を維持してください。Blenderにも埋め込み済みです。
- `preview_plank.png`、`preview_on_door.png`：単体と取り付け例。
- `plank_manifest.json`、`assimp_validation.json`：寸法と検証結果。

頂点座標と面構成がv02と完全一致することを検証しました。プロジェクトのAssimp DLLで、頂点上限・法線・三角形化・表示用UV・画像参照を確認済みです。DirectX実画面の確認は行っていません。

画像は組み込みimage_genでv02のアトラスを編集しました。最終プロンプトは`imagegen_prompt.txt`。旧版は保持しています。原点・取り付け寸法・縮尺はv02と同じです。再現用の`update_texture.py`はv02のBlenderファイルを開いて実行します。

## プレファブ

`Json/Prefabs/WoodPlankPrefab.prefab.json`に表示用モデル・影・BoxColliderを設定しています。初期位置は原点、回転はなし。既存のHouseDoor_Standardと同じ追加倍率5.3です。ドアの子として配置する場合は、親の倍率が掛かるため木板のローカルScaleを1にしてください。

BoxColliderは、設計用の箱と表示モデルの外接範囲を合わせ、釘頭と非対称な端も覆うように設定しています。板中央を基準に配置できます。バールで剥がす処理は含みません。
