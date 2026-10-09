# KitchenSink v01

収納台付きの一槽式キッチンシンクです。水切り台、くぼんだ鉢、排水口、蛇口、水栓2個、収納扉の取っ手を立体で作っています。水垢、錆、汚れた灰緑色の塗装を画像テクスチャで表現しています。

- `GEO_KitchenSink_001.fbx`：表示用。Blender上564頂点、三角形換算998面。2マテリアルが同じ画像アトラスを参照。
- `COL_KitchenSink_001.fbx`：当たり判定用。8頂点・12三角形の箱。移動時に細かい部品へ引っ掛からないよう、天板までを対象とし、蛇口や取っ手は省略。
- `kitchen_sink_v01.blend`：編集用。画像は同梱texturesフォルダを相対参照。
- `textures/T_KitchenSink_001.png`：塗装・木材・金属・鉢内部を収めた画像アトラス。
- `preview_kitchen_sink_v01.png`：レンダー確認画像。
- `texture_prompt.txt`：画像生成のプロンプト。

設計寸法は幅1.54、奥行0.68、天板高0.90、蛇口を含む高さ約1.22です。冷蔵庫・ベッドと同じく、House_Floorplan_v08の倍率2.9806247を頂点に適用しています。FBXの寸法は幅約4.590、奥行約2.088、全高約3.646です。原点は床面中央。FBXはY上方向、BlenderはZ上方向です。

AlphaSceneのFridgePrefab/BedPrefabと同じ換算基準で置く場合はTransformのScaleを5.3にすると、天板高が冷蔵庫の高さの約48%になります。モデルの縮尺とシーン内のTransform倍率は別です。

表示用FBXとコリジョンFBXについてAssimpで三角形・法線・UV・画像参照を確認し、`assimp_validation_v01.json`に記録しています。DXの実画面での確認、シーンへの配置、Prefab化は未実施です。
