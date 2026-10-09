# CRT Television v02

1990〜2000年代の家庭用ブラウン管テレビをイメージした改修版。灰色の樹脂筐体、4:3画面、左右スピーカー、画面下の小型操作ボタン、奥が細くなる背面を採用。黄ばみ、擦れ、手垢、ガラスの汚れを画像テクスチャに含む。

- 編集用: `crt_television_v02.blend`
- 表示用: `crt_television_v02_GEO.fbx`（`GEO_CRTTelevision_002`）
- 当たり判定: `crt_television_v02_COL.fbx`（`COL_CRTTelevision_002`、箱1個）
- 画像: `crt_television_albedo_v02.png`（1024×1024、FBXと同じフォルダ）
- 確認画像: `crt_television_preview_v02.png`
- Assimp検証結果: `validation_v02.json`

表示メッシュはBlenderで166頂点・226三角形。Assimp読み込み後も678頂点で1000頂点以下。UV、法線、画像参照、全三角形化を検証済み。表示用とコリジョン用FBXを分け、確認用の床・照明・カメラは書き出していない。

Blenderでは1単位=1m、前面-Y。FBXはY-up。幅約0.74m、奥行約0.58m、高さ約0.59m。

v01は元のフォルダに保存してある。再生成はPillowで`build_texture.py`、Blenderバックグラウンドモードで`build_television.py`の順。`verify_television.py`はプロジェクト同梱のAssimp DLLで検証する。
