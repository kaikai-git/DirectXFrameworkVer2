# 古びた行方不明告知ポスター v01

> 制作時の記録です。現在のゲーム用フォルダにある FBX は `GEO_MissingNotice.fbx` です。

参考画像のレイアウトと古紙の雰囲気をもとにした、架空人物の行方不明告知ポスターです。壁に貼る紙として使えるよう、額縁を付けず、浅い波打ちを付けた表示用メッシュにしています。

## ファイル

- `missing_notice_v01.blend`: Blender制作ファイル。表示用モデル、別コリジョン、プレビュー用カメラ・照明を含みます。
- `GEO_MissingNotice.fbx`: 表示用モデル。
- `COL_MissingNotice_001.fbx`: 表示モデルとは独立した薄い箱形コリジョン。
- `../../../Json/Prefabs/MissingNoticePrefab.prefab.json`: 表示モデルとBoxColliderをまとめた配置用プレファブ。
- `textures/T_MissingNotice.png`: ポスターの色・肖像・古紙表現を含むテクスチャ。
- `preview_missing_notice.png`: 正面からの確認用プレビュー。
- `build_missing_notice.py`: Blenderでの再制作とFBX出力。
- `verify_assimp.py` / `assimp_validation.json`: プロジェクト同梱Assimp DLLでの読み込み検証。

## 寸法と頂点数

モデルの原点はポスターの中央です。表示用の設計寸法は幅42cm、高さ56cmです。表示面はDirectX側で-Z方向を向き、壁へ貼る面は+Z側になります。
プレファブの初期Scaleは既存の壁掛け絵画に合わせて5.3です。配置先の大きさに合わせてTransformから調整できます。

| 用途 | Blender頂点数 | Assimp読み込み後 | 三角形数 |
|---|---:|---:|---:|
| 表示用 | 40 | 112 | 56 |
| コリジョン | 8 | 24 | 12 |

Assimp読み込み後の表示用モデルも200頂点以下です。UV・法線を含む三角形化と、相対テクスチャ参照を検証済みです。
