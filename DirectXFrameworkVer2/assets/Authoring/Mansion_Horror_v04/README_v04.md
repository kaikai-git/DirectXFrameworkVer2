# 屋敷ステージ v04 — 外観追加・面の重複修正

制作ファイル、検証用の OBJ と検証結果は [Authoring/Mansion_Horror_v04](../Mansion_Horror_v04) にあります。

2026-09-15。v03を基にした別バージョンです。v03のBlendと全OBJはSHA-256一致を確認し、変更していません。

## 外観

既存の外向きの壁面へ古びた左官材・くすんだ板張りを割り当て、屋根、妻壁、軒まわり、玄関庇、柱、外側の窓枠を追加しました。外壁を同じ場所に重ねる方式は使っていません。

窓枠16か所は既存の窓メッシュの位置・幅・高さから生成しています。正面玄関、裏口、2階の床高さ3.96m、4本のダクトはv03の配置を維持しています。煙突は `GEO_Fireplace_v03` の中心位置（Blender座標の約X=-18.49、Y=12.65）に合わせています。屋根は主棟の切妻、玄関上の切妻、小屋裏点検区画、低い別棟部分を組み合わせています。

## ちらつきの調査結果

実際に面の重なりと近接した二重面がありました。代表例は次のとおりです。

| 元のオブジェクト | 相手のオブジェクト | 確認した問題 |
|---|---|---|
| `GEO_Duct_F1_BathLaundry_Floor01_v03` | `GEO_Floor_Bathroom_v03` | Z=0の同一平面にダクト床と浴室床が重複 |
| `GEO_Duct_F1_StoreBreaker_Floor03_v03` | `GEO_Floor_Storage_v03` | 倉庫の床とダクト床が重複 |
| `GEO_Duct_F1_StoreBreaker_Floor01_v03` | `GEO_Floor_BreakerRoom_v03` | ブレーカー室の床とダクト床が重複 |
| `GEO_F2DoorFrame_MasterHall-1_v03` | `GEO_F2Wall_006_0_v03` | 扉枠側面と開口部の壁側面が同一平面で重複 |
| `GEO_DoorFrame_Front_v03` | `GEO_Wall_016_v03` | 玄関の扉枠と壁側面の距離が約1.077mm |
| `GEO_DoorFrame_StudyBedroom_v03` | `GEO_Wall_063_v03` | 書斎・寝室側の扉枠と壁側面の距離が約1.077mm |
| `GEO_F2Floor_MasterBedroom_v03` | `GEO_Ceiling_Living_v03` | Z=3.0で2階床下面と1階天井が重複。天井を表示した場合に問題になる |
| `GEO_Wall_025_v03` | `GEO_Wainscot_025_v03` | 床際の底面が同一平面。内部に隠れる接合面も整理対象にした |

重複領域をポリゴンから切り取り、扉枠・ダクト・天井など必要な仕上げ面を残しました。UVは元の配置を補間して引き継いでいます。接合部の不要な内部面も削除しました。DepthBiasやカメラのクリップ距離変更で隠す処理は入れていません。

同一平面の調査後に、さらに0.05～2mm離れた同じ向きの面を確認し、48組の近接面を修正しました。修正後の軸平行面の検査では、面積0.00001㎡を超える同一・近接面の重なりは0件です。浮動小数点による共有辺付近の微小な判定は別記しています（最大約0.00000222㎡）。この数値は壁・床などの軸平行面の検査結果であり、全形状の動的カメラ試験を意味しません。

詳細データ：

- `audit_source_v03.json`：元モデルの面ペアとオブジェクト境界。
- `near_surface_before_repair_v04.json`：追加修正前の48組の近接面。
- `surface_repairs_v04.json`：面番号、相手オブジェクト、重複面積、距離、修正対象一覧。
- `surface_audit_v04.json` / `near_surface_audit_v04.json`：修正後の再検査。

### 二重描画・COL表示

保存されていた `Json/TestScene.json` では、描画モデルは `mansion_render_v03` の1個で、旧版との同時描画はありませんでした。`StageCollider` のMeshRendererは `Enable=false`、MeshColliderの `DrawCollider=false` / `DrawMeshEdges=false` でした。`GameObject::DrawComponents` もEnableを確認しており、この設定ではCOLを通常描画しません。

Blender側でもCOLオブジェクトは全てレンダー非表示です。描画OBJへのCOL混入もありません。旧モデルの重複投入より、同じモデル内の重複面とテクスチャ縮小の問題が確認された原因です。実行中のエディタで設定を変更した場合の状態までは、保存JSONだけでは断定できません。

## 遠距離の床テクスチャ

`Source/System/Image/Texture.cpp` の `Texture::Load` と `Texture::LoadFromMemory` は、いずれも `MipLevels=1` で縮小画像を生成していませんでした。

`Renderer.cpp` のSamplerStateは既に `D3D11_FILTER_ANISOTROPIC`、異方性4、MinLOD=0、MaxLOD上限なしです。フィルタ設定は維持し、テクスチャを全ミップ確保・最上位転送・`GenerateMips` の順に変更しました。モデル用シェーダーは通常の `Sample` を使っており、LOD=0への固定もありません。

ファイル画像と埋め込み画像の両方について、D3D11 WARPで256×256画像が9段のミップを持つことを確認しました。最小の1×1レベルをCPUへ読み戻し、画素が生成済みであることも検証しています。不正な画像入力の拒否も確認済みです。試験コードは `tests/TextureMipSmokeTest.cpp` とそのRenderer接続用ヘッダーです。

既に起動しているゲームで読み込み済みのテクスチャへは遡って反映されないため、更新した実行ファイルでゲームを再起動してください。

## 使用ファイル

| ファイル | 用途 |
|---|---|
| `mansion_horror_v04.blend` | 外観・室内・COLを含む編集ファイル |
| `mansion_render_v04.obj` | 屋根・天井・外観・室内・開いた扉を含む一括描画 |
| `mansion_static_v04.obj` | 上記から動く扉を除いた描画 |
| `mansion_interior_v04.obj` / `mansion_exterior_v04.obj` | 室内外を別々に表示する場合の分割ファイル |
| `mansion_collision_v04.obj` | 天井・屋根も含む専用COL |
| `nav_input_v04.obj` | 検証したNavMesh入力 |
| `doors/` | ヒンジ基準の個別扉と個別COL |
| `mansion_v04.mtl` / `textures/` | 外部テクスチャ参照 |

**一括描画モデルに、分割版や旧版を重ねて読み込まないでください。** v04の一括モデルは天井・屋根も含むため、v03の天井を追加する必要はありません。

`TestScene.json` の描画とCOLの参照キーをv04へ更新しました。元JSONは `TestScene_before_v04.json` に保存しています。キャラクターやステージのTransformは変更していません。表示側Y=-5.1、COL側Y=-5.0という既存の0.1差は残っていますが、COL非描画のため今回確認した二重面の原因ではありません。

単位・座標変換・扉ヒンジはv03と同じです。OBJは右手系Y上、Assimpで左手系変換後はX東・Y上・Z北。テクスチャの検索基準はこのv04フォルダーです。

## 検証範囲

- Assimp：全66 OBJの読み込み、三角形、法線、UV、テクスチャ参照を確認。
- Recast/Detour：通常姿勢38/38、しゃがみ姿勢42/42。2階とダクト4経路の通り抜けを維持。
- MipMap：ファイル・メモリ読み込みともD3D11 WARP試験成功。
- エンジン：Debug x64ビルド成功。
- 旧v03：BlendおよびOBJのハッシュ不変。
- 外観正面・裏側・室内の静止プレビューを確認。ゲーム内でカメラを動かした最終目視試験は未実施。

窓、屋根、玄関の位置はプレビューで確認できます。Blenderの `Roof_GEO_v04` と描画用天井コレクションを隠すと内部を確認できます。扉開閉・しゃがみ姿勢の切り替え・梯子昇降は引き続きゲーム側の処理です。
