# House Floorplan v03 — ローファイ調整

v02の写実的すぎる木目・壁紙・細かい汚れを抑え、粗いラスタ表現とくすんだ配色へ変更しました。Stay Out of the House程度のローファイな見た目を方向性の参考にしており、作品のテクスチャを流用したものではありません。

居間の木床・花柄壁紙・腰板と、キッチンの床・壁の血痕は維持。家具やドア本体は追加していません。

## 納品物

- `house_floorplan_v03.blend`：編集用。初期表示は屋根なし。
- `house_floorplan_v03_BODY.fbx`：建物。4,718三角形。
- `house_floorplan_v03_ROOF.fbx`：別メッシュの屋根。5,276三角形。
- `house_floorplan_v03_COL.fbx`：コリジョン専用。2,216三角形。
- `textures/`：相対パスで参照する画像。
- `preview_cutaway_v03.png`、`preview_living_v03.png`、`preview_kitchen_v03.png`：確認用レンダー。
- `source_before_lofi.blend`：変更前の作業状態のコピー。

本体・屋根・COLは同じ位置、回転、Scale=(1,1,1)で配置します。単位はmです。画像フォルダもFBXと一緒に保持してください。

## 質感と確認

新しいアトラスは内蔵画像生成ツールでv02をスタイル編集したものです。最終プロンプトは`texture_prompt.txt`。実ファイルは1254×1254で、絵自体を粗いピクセル表現に描き直しています。ファイル解像度を96×96等に変更したものではありません。

BlenderはClosest補間、粗さ1、金属度0、鏡面反射0で表示しています。DXでのFilteringはエンジンのSamplerStateに従います。今回エンジンの描画処理・シーンJSONは変更していません。

メッシュ31個について、v02から頂点位置・面構成・UVのハッシュが変わらないことを確認しました。Assimpによる3つのFBXと画像参照の読込結果は`assimp_validation_v03.json`です。v01/v02も残しています。ゲーム実行での見た目は未確認です。
