# 両方の窓ガラスを除いた平屋 v10

> 制作時の記録です。窓の比較テスト用に保存した tests/Fixtures/WindowGlass/Mesh の FBX は `house_floorplan_BODY_WithoutGlass.fbx` です。

v09 の本体から `GEO_Window_LivingHall_Glass_008`（寝室と廊下の間の窓ガラス）も削除しました。これで本体にガラスは残っていません。2つの窓の開口には、ゲーム側の `WindowGlassRenderer` で磨りガラスの板を描きます。

- 枠・壁・床は v08 のままです。`tests/WindowGlassTests.cpp` で、ガラス以外の頂点の位置・法線・UV が v08 と一致することを確認しています。
- 変更したのは本体だけです。当時の屋根は未使用モデルの整理で削除しました。
- `build_v10.py` は v09 の `.blend` を開いて実行します。手順はスクリプトの先頭にあります。
- `house_floorplan_BODY_WithoutGlass.fbx` はテクスチャを同じ階層の `textures` フォルダーから読みます。

## 頂点数

| | Blender 上の頂点 / 面 | Assimp 読み込み後の頂点 / 三角形 |
|---|---|---|
| v08 本体 | - | 21,828 / 7,276 |
| v09 本体 | 3,710 / 3,464 | 21,792 / 7,264 |
| v10 本体 | 3,702 / 3,458 | 21,756 / 7,252 |

`assets/Mesh/AGENTS.md` の「表示用モデルは200頂点以下」は、ユーザーの判断によりこの家モデルの例外としています。

## 当たり判定

表示用モデルのガラスが無くなったので、窓の開口は `HouseBody` の `MeshCollider` では塞がれません。シーンの `KitchenWindowGlass` と `BedroomWindowGlass` に付けた `BoxCollider`（別メッシュなし、8頂点相当）で塞いでいます。この家を別のシーンで使う場合も同じ設定が必要です。

## NavMesh

`assets/NavMesh/Stage.navmesh` は作り直していません。窓の開口は腰より高い位置にあるので床の形は変わらず、再ベイクの必要はない見込みです（実際の再ベイクでは未確認）。
