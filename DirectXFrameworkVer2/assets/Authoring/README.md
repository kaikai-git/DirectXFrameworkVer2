# モデルとクリップの制作ファイル

Blender のファイルと制作・検証スクリプトをここに置く。ゲームと Inspector が読み込むのは、隣の `Mesh` のモデルと `Animation` のクリップ。

- 制作元のディレクトリ名とゲーム用モデルの出力先は異なる場合がある。例えば `Authoring/GrandfatherClock_v04/export_clock.py` は同じフォルダの Blender ファイルを開いた状態で実行し、FBX を `Mesh/GrandfatherClock` に書き出す。
- Blender の既存ファイルから相対パスで参照する画像は、制作フォルダにも置いている。ゲーム側の画像とは別ファイルなので、画像を変更したときはゲーム用の画像にも変更を反映し、FBX の参照先を確認する。
- Warden のプレビューは `Authoring/Enemy/Warden_v26` に保存し、クリップの書き出しと検証には `Animation/Enemy/Warden_v26` を使う。
- Captive の `AddFingerJoints.py` に `--output-dir` を指定した場合は、確認用の FBX と Blender ファイルを両方とも指定先に書き出す。

## 保存名と履歴

新規作成時はモデル、クリップ、画像、Blender ファイル、制作スクリプトの名前とフォルダ名に改修番号を付けない。例えば、新しい椅子は `Authoring/Chair/Chair.blend` で制作し、`Mesh/Chair/Chair.fbx` に書き出す。

改修時は [制作要件](../Mesh/AGENTS.md) に従い、同じパスを更新する。シーンや Prefab が参照するキーと、部位や破片を区別する番号を維持し、変更履歴は Git で管理する。

## ゲーム用モデルと制作中のモデル

- `Mesh` にあるゲーム用の FBX・OBJ は、拡張子を除いたファイル名で登録される。Blender のオブジェクト名や材質名に残る改修番号は、書き出すファイル名には付けない。
- 机の破片を生成する中間ファイルは `Authoring/RusticShelfTableBreak_v07` と `Authoring/RusticShelfTableBreak_v08` に置く。ゲーム用の36片は `Mesh/RusticShelfTableBreak` に書き出す。脚と天板の部品番号は保持する。
- 屋敷の検証に使う OBJ と検証結果は `Authoring/Mansion_Horror_002` と `Authoring/Mansion_Horror_v04` に置く。Door プレハブで使う扉だけは `Mesh/Mansion_Horror/doors/GIMMICK_Door_KitchenNorth.obj` を参照する。
- ゲーム用 FBX の画像は現在のモデルフォルダにまとめる。共有画像を参照する場合も、改修番号のない相対パスで書き出す。例えば机の破片は `../RusticShelfTable/textures/T_RusticShelfTable.png` を使う。
- 窓ガラスの形状を比較するための家は `tests/Fixtures/WindowGlass/Mesh` に置く。ゲームのアセット一覧には登録しない。
