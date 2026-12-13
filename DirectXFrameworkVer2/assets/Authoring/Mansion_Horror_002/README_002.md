# 屋敷・ホラー改修版 002

既存のMansion_Testを基に、間取りと開口を維持して古びた生活空間へ改修したローポリモデルです。元フォルダーは上書きしていません。

## 履歴と命名

制作ファイルと検証用の OBJ・検証結果は [Authoring/Mansion_Horror_002](../Mansion_Horror_002) にあります。ゲーム用の扉は [GIMMICK_Door_KitchenNorth.obj](../../Mesh/Mansion_Horror/doors/GIMMICK_Door_KitchenNorth.obj) です。

- `history/mansion_001.blend`：改修開始時の元モデルのコピー。元のオブジェクト名もそのまま残しています。
- `mansion_horror_002.blend`：今回の改修版。表示用／当たり判定用を含むオブジェクト名の末尾に`_002`を付与しました。
- `object_history_002.json`：旧オブジェクト名と新版の名前の対応、新規追加物の記録。
- `history/source_hashes_001.json`：元のBlenderファイルとOBJのSHA256。元データが変化していないことを確認するための記録。

例えば、元の`GEO_Wall_001`はこの版で`GEO_Wall_001_002`になりました。途中の`001`は壁の部位番号、末尾の`002`は当時の改修番号です。元のBlender自動連番`.001`は`_Part002`に置き換えています。今後の改修では既存の名前を維持します。

## 見た目の変更

- 黄ばんだオリーブ色の壁紙、湿気による黒ずみ、剥がれ、擦れ。
- 暗くくすんだ木材、汚れたタイル、錆のある金属、色あせた布・革。
- 細かな面分割ではなく、256×256の材質テクスチャと少数の面で古さを表現。
- 壁紙のみ、新規生成した画像テクスチャを使用。既存作品から素材を抽出・複製していません。
- ソファの背・肘掛け、乱れた毛布、放置された手紙・カップ・保存瓶・鍋、本、古い肖像、傷んだカーテンを追加。
- 室内確認用の取り外し可能な天井と、暖色の実用照明・控えめな補助光を追加。

壁紙を含めた22系統の表面テクスチャはPNGです。Blender内では画像をパック済みで、テクスチャノードはClosest補間にしています。エンジン側のサンプラー設定は別途必要です。画像の質感はOBJにも出力されますが、Blenderの照明効果が自動的にDirectXへ移るわけではありません。

## 表示モデルとMeshCollider

| ファイル | 役割 |
|---|---|
| `mansion_render_002.obj` | 静的モデルと開いたドアをまとめた表示確認用 |
| `mansion_static_002.obj` | 開閉ドアを含まない静的表示用 |
| `mansion_collision_002.obj` | 床・壁・家具の静的MeshCollider／NavMesh入力用 |
| `mansion_doors_open_002.obj` | 開いたドア20枚を配置済み座標でまとめた表示用 |
| `mansion_door_collision_002.obj` | ドア20枚の簡単な箱状MeshCollider |
| `mansion_ceiling_002.obj` | 必要に応じて追加する天井の表示メッシュ |
| `mansion_ceiling_collision_002.obj` | 天井のMeshCollider |
| `doors/GIMMICK_Door_*_002.obj` | 蝶番を原点にした個別ドア表示用 |
| `doors/COL_Door_*_002.obj` | 個別ドア用の対応するMeshCollider |
| `collider_pairs_002.json` | 表示部品と当たり判定オブジェクトの対応 |

床・壁・家具の箱状COLを維持し、ソファのCOLは背もたれに合わせ高さだけ調整しました。カップ・食器・布・写真などには独立した細かな障害物を作らず、家具や壁の単純なCOLに対応付けています。追加ディテールを静的NavMesh生成元に混ぜないでください。

Blenderの`02_COL_002`、`09_DoorCOL_002`、`10_CeilingCOL_002`は通常非表示です。個別に表示して形を確認できます。ドアのCOLは静的COLファイルに含めていません。開閉時は表示メッシュとCOLを同じ蝶番・回転で更新してください。

## エンジンへの取り込み

- OBJはメートル単位、右手系Y-upです。既存の`aiProcess_ConvertToLeftHanded`で **X=東、Y=上、Z=北** になります。追加の軸反転や100倍スケールは不要です。
- `textureDirectory`はこの **Mansion_Horror_002フォルダー**を指定してください。MTLは`textures/T_*_002.png`を参照します。
- 最初の表示確認は`mansion_render_002.obj`。動的ドアを使う際は、代わりに`mansion_static_002.obj`と個別ドアを配置します。
- 個別ドアの配置・蝶番は`stage_manifest_002.json`の`hinge_engine`を使用してください。
- 天井は別モデルです。室内として表示する場合に追加してください。俯瞰編集用のBlender画面では天井を隠しています。
- 元モデルと同様、AssimpのPreTransformVerticesで材質ごとにメッシュがまとめられます。名前を使うギミック管理には個別ファイルとJSONを利用してください。

## 検証と範囲

`verify_horror_002.py`でプロジェクト付属のAssimp DLLによる読み込み、三角形・UV・法線・画像参照、半径0.35 mの移動グリッド、全18区画と6か所の隠れ場所への接近位置を確認します。結果は`validation_report_002.json`です。

`verify_recast_002.cpp`はプロジェクト付属のRecast/Detourで静的COLをベイクし、玄関から18区画と裏口屋外の計19地点へ経路探索します。結果は`recast_validation_002.txt`です。

推奨設定はセル幅0.10 m・セル高0.10 m・エージェント半径0.35 m・高さ1.8 m・段差0.2 mです。ゲーム本体を起動した移動検証や敵AIの動作実装は含みません。隠れ場所、時計、ブレーカーは配置とメタデータであり、ゲームロジックは引き続きエンジン側の作業です。

今回の検証結果：描画用12,648三角形、静的COL3,260三角形。Recastは240ポリゴンを生成し、19地点すべての経路探索が成功しました。隠れ場所の接近位置6か所も通行可能です。表示部品890個を専用または共有のCOLへ対応付けています。ドアと天井のCOLは別ファイルです。

## プレビュー

- `preview_overview_002.png`：天井を外した全体像。
- `preview_plan_002.png`：配置・扉位置の確認。
- `preview_interior_hall_002.png`：プレイヤーの目線に近い廊下。
- `preview_interior_dining_002.png`：家具と生活感を確認する食堂。

## 再生成

通常の改修では [mansion_horror_002.blend](../Mansion_Horror_002/mansion_horror_002.blend) を編集し、同じ出力先を更新します。変更履歴は Git で管理します。

当時の元データから再生成する場合に限り、元の `Mansion_Test` 一式が必要です。新しい Blender プロセスで `Mansion_Test/mansion_textured.blend` を開き、[revise_mansion_002.py](../Mansion_Horror_002/revise_mansion_002.py) を実行してください。
