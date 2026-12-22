# 古時計 v04

> 制作時の記録です。現在のゲーム用フォルダにある FBX は `clock_MinuteHand_GEO.fbx`、`clock_MissingMinuteHand_GEO.fbx` です。

文字盤から針が浮いて見える配置を修正しました。
文字盤と短針の間隔、短針と長針の間隔は各1mmです。
中心軸は文字盤の奥から両方の針を貫く位置まで伸びています。
針の幅・長さ・回転角と汚れテクスチャはv03のままです。
合計996三角形。旧版は Git の履歴から確認できます。

## 取得・取り付けギミック用

`Json/Prefabs/Clock.prefab.json` は長針なし本体と単純な箱コライダー、長針の取り付け位置を示す子オブジェクトを持ちます。
`Json/Prefabs/ClockMinuteHand.prefab.json` は取得可能な長針アイテムです。
どちらもエディタの Prefabs 一覧から生成できます。取り付け時の判定と表示切り替えはゲーム側で実装してください。

- `clock_MissingMinuteHand_GEO.fbx`：長針がない時計（短針・振り子付き）、968三角形。
- `clock_MinuteHand_GEO.fbx`：アイテム用の長針単体、28三角形。針の回転中心が原点です。
- `clock_v04_MinuteHand_COL.fbx`：拾うアイテム用の当たり判定、12三角形。装着中はこの取得判定を無効にしてください。
- `clock_albedo.png`：時計と長針の共通画像テクスチャ。FBXと同じフォルダに置いてください。

長針を配置して取得させ、取り付け時に時計のソケット位置へ移動する想定です。
Blenderの `GIMMICK_MinuteHandSocket_004` の位置は `(0, -0.2105, 1.718)` m、ローカルY軸が回転軸です。
単体FBXの長針は親なし・回転なしで書き出し、装着例のローカルY回転は60度です。
FBXはY-up、BlenderはZ-upなので、ゲーム側では読み込み座標系に合わせて取り付け位置・回転を変換してください。
値は `assembly.json` にBlender座標で保存しています。

## その他

- `grandfather_clock_v04.blend`：編集・確認用。
- `clock_v04_Assembled_GEO.fbx`：長針も取り付けた完成形、996三角形。
- `clock_v04_Body_GEO.fbx` / `clock_v04_Pendulum_GEO.fbx`：振り子も別に動かす場合の分離モデル。
- `clock_v04_Body_COL.fbx`：本体用の単純な箱、12三角形。
- `clock_mount_side.png`：横方向からの接続状態の確認画像。
- `mount_validation.json`：針の間隔と中心軸の接続範囲の検証結果。
- `validation.json`：Assimpによる三角形数・UV・法線・画像参照の確認結果。

完成形と分離モデルは同時に重ねて描画せず、どちらかの構成を選んでください。
1単位＝1m。ゲーム側の取得・取り付けロジックは含みません。
