# CRT Television v03

> 制作時の記録です。現在のゲーム用フォルダにある FBX は `crt_television_BODY.fbx`、`crt_television_SCREEN.fbx` です。

丸みのある一体成型の樹脂筐体、控えめな画面枠、下部の横長スピーカーと小型ボタンを備えた家庭用ブラウン管テレビ。黄ばみ・傷・手垢を残し、消灯時の画面には文字を表示しない。v01・v02は各フォルダに保持。

## ファイル

- `crt_television_v03.blend`: 編集用。描画用合計185頂点・272三角形。
- `crt_television_v03_GEO.fbx`: 本体と画面を含む配置確認用。
- `crt_television_BODY.fbx`: 本体のみ。
- `crt_television_SCREEN.fbx`: 画面のみ。全面UV 0〜1、専用マテリアル。
- `crt_television_v03_COL.fbx`: 筐体用の箱コリジョン。
- `crt_television_albedo.png`: 本体の汚れた樹脂テクスチャ、1024×1024。
- `tv_screen_off.png`: 消灯したガラス、512×512。
- `tv_screen_on.png`: 点灯時の静止した砂嵐の見本、512×512。

同梱Assimpで本体672頂点＋画面144頂点＝合計816頂点を確認。法線、UV、外部画像参照、三角形化の検証を通過済み（`validation.json`）。画面は互換性のため面単位の法線で出力し、膨らみと反射を控えめにしている。

FBXはY-up、Blenderでは1単位=1m。各メッシュは原点・縮尺を共通にしてある。部品ごとの中心へ原点を移動しない。

## 点灯ギミックに使う構成

親のTelevisionに本体のMeshRenderer、子のScreenに画面だけのMeshRendererを設定する。子はローカル位置・回転0、スケール1で配置する。GEOとBODY/SCREENを重ねて配置すると面が重複するため、ギミック用にはBODYとSCREENの組を使う。

DXでは `Json/Prefabs/CRT_Television_v03.prefab.json` を使用する。親に本体の `MeshRenderer`、`BoxCollider`、`Television`、子に `TelevisionScreenRenderer` を設定済み。親の `ScreenObject` は子を参照し、親のレイヤーは `Interactable`。`TestScene.json` にはプレイヤー付近へプレハブのインスタンスを1台配置してある。

Play中にテレビへ視線を向けて調べると、消灯と点灯を切り替える。消灯中は `tv_screen_off.png` を使った通常描画、点灯中は `TelevisionPixelShader.hlsl` による時間変化する砂嵐を描画する。`tv_screen_on.png` は静止画の見本で、実行時の砂嵐には使用しない。初期状態は消灯で、Stop後はシーン保存時の状態に戻る。画面の明るさと更新速度は子のInspectorから調整できる。

点灯中は `SE_TV.mp3` をループ再生し、消灯時にそのテレビの音だけを止める。Pause中は音声エンジンの一時停止・再開に従う。周囲を照らすライトは未設定で、画面の明るさは画面自身の描画だけに適用される。
