# モデルとクリップの制作ファイル

Blender のファイルと制作・検証スクリプトをここに置く。ゲームと Inspector が読み込むのは、隣の `Mesh` のモデルと `Animation` のクリップ。

- 制作フォルダの階層は `Mesh` とそろえる。例えば `Authoring/GrandfatherClock_v04/export_clock.py` は同じフォルダの Blender ファイルを開いた状態で実行し、FBX を `Mesh/GrandfatherClock_v04` に書き出す。
- Blender の既存ファイルから相対パスで参照する画像は、制作フォルダにも置いている。ゲーム側の画像とは別ファイルなので、画像を変更したときはゲーム用の画像にも変更を反映し、FBX の参照先を確認する。
- Warden のプレビューは `Authoring/Enemy/Warden_v26` に保存し、クリップの書き出しと検証には `Animation/Enemy/Warden_v26` を使う。
- Captive の `AddFingerJoints.py` に `--output-dir` を指定した場合は、確認用の FBX と Blender ファイルを両方とも指定先に書き出す。

モデルの改修では [制作要件](../Mesh/AGENTS.md) に従い、元のモデルを残してバージョンを上げる。
