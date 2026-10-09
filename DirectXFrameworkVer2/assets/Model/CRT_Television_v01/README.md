# CRT Television v01

ステルスホラー用の古びたブラウン管テレビ。傷んだ木製筐体、黄ばんだ操作盤、汚れとひびのある暗い画面、室内アンテナを持つ。既存アセットを上書きしない v01 版。

| ファイル | 用途 |
| --- | --- |
| `crt_television_v01.blend` | Blender 4.5 の編集用データ。`GEO_CRTTelevision_001` と `COL_CRTTelevision_001` を分離 |
| `crt_television_v01_GEO.fbx` | DX11 / Assimp 向け表示メッシュ |
| `crt_television_v01_COL.fbx` | 筐体を覆う単純な箱型コリジョン。アンテナやつまみは含めない |
| `crt_television_albedo_v01.png` | 1024×1024 の画像テクスチャ。FBX と同じフォルダに置く |
| `crt_television_preview_v01.png` | Blender でレンダリングした確認用画像 |
| `validation_v01.json` | Assimp 読み込み検証結果 |

寸法は約 **幅 0.74 m × 奥行 0.535 m × 高さ 0.757 m**（アンテナを含む）。Blender では前面が -Y、FBX は Y-up で出力。表示用メッシュは Blender で **198 頂点 / 288 三角形**、Assimp 読み込み後は **864 頂点 / 288 三角形**。コリジョンは Blender で 8 頂点の箱。FBX には確認用の床・ライト・カメラは含まれない。

再生成する場合は、`build_texture.py` の後に Blender のバックグラウンドモードで `build_television.py` を実行する。`verify_television.py` は同梱の Assimp DLL を用いて頂点数、三角形、UV、法線、画像参照を検証する。
