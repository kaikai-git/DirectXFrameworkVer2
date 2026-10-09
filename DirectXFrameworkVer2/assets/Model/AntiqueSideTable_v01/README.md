# 古い木製小机 v01

参考画像の天板・引き出し・金属取っ手・四本脚を参考に制作。引き出しは閉じた固定メッシュで、開閉機能はありません。ランプや小物は含みません。

- `antique_side_table_v01.blend`：制作データ。画像テクスチャは同梱の相対パスを参照。
- `GEO_AntiqueSideTable_001.fbx`：表示モデル。Blender 88頂点、Assimp読み込み後196頂点、104三角形。
- `COL_AntiqueSideTable_001.fbx`：単純な箱型コリジョン。Blender 8頂点、Assimp 24頂点、12三角形。描画には使いません。
- `textures/T_AntiqueSideTable_001.png`：木目・引き出し・真鍮をまとめた画像テクスチャ。組み込み画像生成ツールで生成。条件は `texture_prompt.txt` に保存。
- `preview_antique_side_table_v01.png`：Blenderレンダリング確認画像。
- `build_table_v01.py`：バックグラウンドBlender用の再生成スクリプト。
- `verify_assimp.py`：プロジェクト同梱Assimpと実際のインポートフラグで、頂点数・三角形・法線・UV・画像パスを検証。

設計寸法は幅0.76m、奥行約0.51m、高さ0.80m。既存家具と同じ2.9806246757507324倍を頂点に焼き込んでいます。出力寸法は幅2.2653、奥行1.5201、高さ2.3845エンジン単位です。原点は床面中央、Blender Z-upで制作し、FBXはY-upで書き出しています。

DX側のassets/Modelへ出力済みです。FBXとtexturesフォルダは相対配置を維持してください。Prefab作成・シーン配置・ゲーム内での表示確認は行っていません。
