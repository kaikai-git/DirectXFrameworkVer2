# 行方不明女性告知ポスター v01

> 制作時の記録です。現在のゲーム用フォルダにある FBX は `GEO_MissingWomanNotice.fbx` です。

添付画像の白黒印刷と見出し構成をもとにした、架空人物の行方不明告知ポスターです。正面の印刷面を薄い紙の平面メッシュで表現しています。

## ファイル

- `missing_woman_notice_v01.blend`: Blender制作ファイル。表示用モデル、別コリジョン、プレビュー用カメラ・照明を含みます。
- `GEO_MissingWomanNotice.fbx`: 表示用モデル。
- `COL_MissingWomanNotice_001.fbx`: 表示モデルとは独立した薄い箱形コリジョン。
- `textures/T_MissingWomanNotice.png`: ポスターの印刷面テクスチャ。
- `preview_missing_woman_notice.png`: 正面からの確認用プレビュー。
- `build_missing_woman_notice.py`: Blenderでの再制作とFBX出力。
- `verify_assimp.py` / `assimp_validation.json`: プロジェクト同梱Assimp DLLでの読み込み検証。
- `../../../Json/Prefabs/MissingWomanNoticePrefab.prefab.json`: 表示モデルとBoxColliderをまとめた配置用プレファブ。

## 寸法と頂点数

原点はポスターの中央、表示用モデルの設計寸法は幅42cm、高さ56cmです。表示面はDirectX側で-Z方向を向きます。プレファブの初期Scaleは既存の壁掛け絵画に合わせて5.3です。

| 用途 | Blender頂点数 | Assimp読み込み後 | 三角形数 |
|---|---:|---:|---:|
| 表示用 | 40 | 112 | 56 |
| コリジョン | 8 | 24 | 12 |

表示用モデルはBlender・Assimpともに200頂点以下です。UV・法線を含む三角形化と、相対テクスチャ参照を検証済みです。
