# J-1　モデルとアニメーションクリップの削除候補

2026-12-13　H 完了後の `00a19184` を調査。以下の件数と分類は削除前の記録。

## 確認後に削除した6件

全442件のうち、現行の保存データ・コード・テストに参照が見つからなかったのは280件（96.08 MiB）。
制作時の参照や元モデルなど274件を保留し、下記の6件（6.75 MiB）だけを削除候補とした。
いずれもメッシュを含まず、アニメーションが1本入った追跡済みのFBX。対応するイベントJSONと外部テクスチャ参照はない。
削除後の登録数はモデル407件とクリップ29件の計436件。6シーンと36件のPrefabの読み込み・描画ログは、処理時間を除き削除前後で一致した。

全パスは `DirectXFrameworkVer2/assets/` からの相対パス。

| 番号 | ファイル | MiB |
|---|---|---:|
| 1 | `Animation/Enemy/Warden_v26/Warden_Door_Burst_v26.fbx` | 1.65 |
| 2 | `Animation/Enemy/Warden_v26/Warden_Door_Enter_v26.fbx` | 1.33 |
| 3 | `Animation/Enemy/Warden_v26/Warden_Door_Push_v26.fbx` | 1.18 |
| 4 | `Animation/Enemy/Warden_v26/Warden_Frenzy_v45.fbx` | 1.06 |
| 5 | `Animation/Enemy/Warden_v26/Warden_Run_v26.fbx` | 0.72 |
| 6 | `Animation/Enemy/Warden_v26/Warden_WindowVault_v43.fbx` | 0.82 |

## 判定の内訳

各ファイルは1行分だけ集計した。保存値、コード、テストの順に優先し、残りを制作上の用途などで分類した。

| 分類 | モデル | クリップ | 判定理由 |
|---|---:|---:|---|
| 候補 | 0 | 6 | ゲーム、テスト、制作データにキーやファイル名の一致なし。今後の使用予定を確認する。 |
| 旧シーン | 1 | 4 | TestScene_before_v04.json に BagMan のモデルとクリップが保存されている。 |
| Blenderのアクション | 0 | 1 | CivilianWoman_v01.blend に同名のアクションがある。外部FBXを読む証拠とは区別して保留する。 |
| イベント・リグ | 1 | 2 | 対応する .events.json または .rig.json が存在する。 |
| 破片の生成元 | 24 | 0 | 制作スクリプトが名前を組み立てて旧版の破片を読み込む。 |
| 屋敷の出力一式 | 112 | 0 | 屋敷のマニフェストに掲載。制作時の検証や当たり判定用のデータを含む。 |
| 制作時の一括検証 | 28 | 0 | 各フォルダの verify スクリプトが *.fbx を列挙する。個別に必須とは限らない。 |
| 元モデル・別版など | 101 | 0 | 元モデル、別バージョン、当たり判定用など。原本の有無や今後の利用を判断できないため保留する。 |
| テスト | 2 | 5 | テストがキーまたはパスを明示している。 |
| コード | 36 | 0 | BreakableTableBehaviour が v09 の破片を生成する。 |
| 保存済み | 102 | 17 | シーンまたは Prefab の保存値に一致する。 |
| 合計 | 407 | 35 | 442件 |

## 調査範囲と注意点

- AssetRegistry のキーとパスをHの移行記録と照合した。6シーンと36 Prefab のモデル・テクスチャのキー956件とアニメーションのキー44件はすべて解決できた。同じキーの重複を含む。
- コード、テスト、比較用ZIP内のJSON、設定、制作スクリプト、資料でキーと拡張子付きのファイル名を調べた。PlayerBodyTests が組み立てる Captive の6キーも照合した。Inspector での未保存の選択や、リポジトリ外の作業は対象外。
- 机の破片は v07 の6件から v08 の18件を作り、v08 からゲーム用の v09 を作る。屋敷は2つのマニフェストに計113件あり、うち1件は Door.prefab.json が使用する。残り112件のうち、検証スクリプトの直接の読み込み対象は92件。
- Blender ファイル81件とバックアップ3件を展開して、名前とパスの文字列を調べた。Blender 上で全スクリプトを実行したわけではない。
- H で取得した Assimp の解析結果をファイルの SHA-256 と照合した。OBJ の MTL 参照118件、外部テクスチャ参照3,963件、リグ・イベントの対応15件を確認した。外部ファイルとして解決しない既存の Warden_Greatsword_Surface.png は6候補とは無関係。画像、MTL、JSON は削除対象外。
- [元モデルを残す規約](../DirectXFrameworkVer2/assets/Mesh/AGENTS.md)に従い、モデルは全件保持する。この判定は未使用の断定ではない。
- [実装仕様書のフェーズJ](AnimationImplementationSpec.md) に従って、J-2 で .blend 81件と .py 75件などを [Authoring](../DirectXFrameworkVer2/assets/Authoring/README.md) に移した。Blender の相対パスを維持するため、参照が解決できた画像151件を制作側にも配置した。J-3 の削除は独立した変更として扱う。

## 残すファイルの明細

下表の手掛かりは代表例。制作データ内の同名のオブジェクトや出力名も含む。

### 旧シーン（5件）

| ファイル | 手掛かり |
|---|---|
| `Animation/Enemy/BagMan_Attack.fbx` | 旧シーン　`TestScene_before_v04.json` |
| `Animation/Enemy/BagMan_Idle.fbx` | 旧シーン　`TestScene_before_v04.json` |
| `Animation/Enemy/BagMan_Run.fbx` | 旧シーン　`TestScene_before_v04.json` |
| `Animation/Enemy/BagMan_Walk.fbx` | 旧シーン　`TestScene_before_v04.json` |
| `Mesh/Enemy/BagMan_Mesh_Tpose.fbx` | 旧シーン　`TestScene_before_v04.json` |

### Blenderのアクション（1件）

| ファイル | 手掛かり |
|---|---|
| `Animation/NPC/CivilianWoman_v01/CivilianWoman_AnkleDrag_v01.fbx` | 制作内の同名データ　`CivilianWoman_v01.blend` |

### イベント・リグ（3件）

| ファイル | 手掛かり |
|---|---|
| `Animation/Enemy/Warden_v26/Warden_HorizontalSweep_v42.fbx` | 付属　`Warden_HorizontalSweep_v42.events.json` |
| `Animation/Enemy/Warden_v26/Warden_StompTantrum_v44.fbx` | 付属　`Warden_StompTantrum_v44.events.json` |
| `Mesh/Enemy/Warden_v26/Warden_Greatsword_Mesh_v31.fbx` | 付属　`Warden_Greatsword_Mesh_v31.rig.json` |

### 破片の生成元（24件）

| ファイル | 手掛かり |
|---|---|
| `Mesh/RusticShelfTableBreak_v07/GEO_RusticShelfTableLeg1_007.fbx` | 制作入力　`RusticShelfTableBreak_v08/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v07/GEO_RusticShelfTableLeg2_007.fbx` | 制作入力　`RusticShelfTableBreak_v08/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v07/GEO_RusticShelfTableLeg3_007.fbx` | 制作入力　`RusticShelfTableBreak_v08/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v07/GEO_RusticShelfTableLeg4_007.fbx` | 制作入力　`RusticShelfTableBreak_v08/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v07/GEO_RusticShelfTableTop1_007.fbx` | 制作入力　`RusticShelfTableBreak_v08/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v07/GEO_RusticShelfTableTop2_007.fbx` | 制作入力　`RusticShelfTableBreak_v08/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableLeg10_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableLeg11_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableLeg12_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableLeg1_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableLeg2_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableLeg3_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableLeg4_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableLeg5_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableLeg6_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableLeg7_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableLeg8_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableLeg9_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableTop1_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableTop2_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableTop3_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableTop4_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableTop5_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |
| `Mesh/RusticShelfTableBreak_v08/GEO_RusticShelfTableTop6_008.fbx` | 制作入力　`RusticShelfTableBreak_v09/build_fragments.py` |

### 屋敷の出力一式（112件）

| ファイル | 手掛かり |
|---|---|
| `Mesh/Mansion_Horror_002/doors/COL_Door_BathroomHall_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_BedroomCloset_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_BedroomHall_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_BreakerWest_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_DiningNorthEast_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_DiningNorthWest_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_DiningSouth_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_Front_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_KitchenEast_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_KitchenNorth_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_LaundryBack_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_LaundryHall_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_LivingHall_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_Rear_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_ServiceHall_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_StorageWest_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_StudyBedroom_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_StudyWest_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_ToiletCloset_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/COL_Door_ToiletWest_002.obj` | マニフェスト　`stage_manifest_002.json` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_BathroomHall_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_BedroomCloset_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_BedroomHall_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_BreakerWest_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_DiningNorthEast_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_DiningNorthWest_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_DiningSouth_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_Front_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_KitchenEast_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_LaundryBack_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_LaundryHall_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_LivingHall_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_Rear_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_ServiceHall_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_StorageWest_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_StudyBedroom_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_StudyWest_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_ToiletCloset_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_ToiletWest_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/mansion_ceiling_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/mansion_ceiling_collision_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/mansion_collision_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/mansion_door_collision_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/mansion_doors_open_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/mansion_render_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_002/mansion_static_002.obj` | 制作検証　`verify_horror_002.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_BathroomHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_BedroomCloset_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_BedroomHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_BreakerWest_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_DiningNorthEast_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_DiningNorthWest_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_DiningSouth_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_Front_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_KitchenEast_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_KitchenNorth_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_LaundryBack_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_LaundryHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_LivingHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_Rear_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_ServiceHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_StorageWest_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_StudyBedroom_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_StudyWest_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_ToiletCloset_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_Door_ToiletWest_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_F2Door_AtticHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_F2Door_ChildHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_F2Door_Closet_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_F2Door_ClosetGuest_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_F2Door_GuestChild_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_F2Door_GuestHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_F2Door_MasterHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_F2Door_StoreAttic_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_F2Door_StoreHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/COL_F2Door_ToiletHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_BathroomHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_BedroomCloset_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_BedroomHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_BreakerWest_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_DiningNorthEast_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_DiningNorthWest_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_DiningSouth_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_Front_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_KitchenEast_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_KitchenNorth_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_LaundryBack_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_LaundryHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_LivingHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_Rear_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_ServiceHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_StorageWest_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_StudyBedroom_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_StudyWest_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_ToiletCloset_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_Door_ToiletWest_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_F2Door_AtticHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_F2Door_ChildHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_F2Door_Closet_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_F2Door_ClosetGuest_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_F2Door_GuestChild_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_F2Door_GuestHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_F2Door_MasterHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_F2Door_StoreAttic_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_F2Door_StoreHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/doors/GIMMICK_F2Door_ToiletHall_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/mansion_collision_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/mansion_exterior_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/mansion_interior_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/mansion_render_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/mansion_static_v04.obj` | 制作検証　`verify_assimp_v04.py` |
| `Mesh/Mansion_Horror_v04/nav_input_v04.obj` | 制作検証　`verify_assimp_v04.py` |

### 制作時の一括検証（28件）

| ファイル | 手掛かり |
|---|---|
| `Mesh/AntiqueSideTable_v06/COL_AntiqueSideTable_006.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/BareBulbCeilingLamp_v01/COL_BareBulbCeilingLamp_001.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/Crowbar_v01/crowbar_v01_COL.fbx` | 一括検証　`verify_crowbar.py` |
| `Mesh/CRT_Television_v03/crt_television_v03_COL.fbx` | 一括検証　`verify_television.py` |
| `Mesh/CRT_Television_v03/crt_television_v03_GEO.fbx` | 一括検証　`verify_television.py` |
| `Mesh/Curtain_v01/COL_Curtain_001.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/DoorBarricadePlank_v03/COL_DoorBarricadePlank_003.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/GrandfatherClock_v04/clock_v04_Assembled_GEO.fbx` | 一括検証　`verify_clock.py` |
| `Mesh/GrandfatherClock_v04/clock_v04_Body_COL.fbx` | 一括検証　`verify_clock.py` |
| `Mesh/GrandfatherClock_v04/clock_v04_Body_GEO.fbx` | 一括検証　`verify_clock.py` |
| `Mesh/GrandfatherClock_v04/clock_v04_MinuteHand_COL.fbx` | 一括検証　`verify_clock.py` |
| `Mesh/GrandfatherClock_v04/clock_v04_Pendulum_GEO.fbx` | 一括検証　`verify_clock.py` |
| `Mesh/House_Floorplan_v08/house_floorplan_v08_COL.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/House_Floorplan_v08/house_floorplan_v08_ROOF.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/HouseDoor_v01/COL_HouseDoor_NorthRoom_001.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/HouseDoor_v01/COL_HouseDoor_Standard_001.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/HouseFurniture_v01/COL_BloodyFridge_001.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/HouseFurniture_v01/COL_DirtyBed_001.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/KitchenSink_v02/COL_KitchenSink_002.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/Lighter_Flip_v02/lighter_closed_v02_COL.fbx` | 一括検証　`verify_lighter.py` |
| `Mesh/Lighter_Flip_v02/lighter_open_v02_COL.fbx` | 一括検証　`verify_lighter.py` |
| `Mesh/Mannequin_v04/COL_Mannequin_004.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/MissingNotice_v01/COL_MissingNotice_001.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/MissingWomanNotice_v01/COL_MissingWomanNotice_001.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/VintageSofaSet_v01/COL_Sofa_OneSeat_001.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/VintageSofaSet_v01/COL_Sofa_TwoSeat_001.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/WallBracketLamp_v01/COL_WallBracketLamp_001.fbx` | 一括検証　`verify_assimp.py` |
| `Mesh/WallPowerSwitch_v05/COL_WallPowerSwitch_005.fbx` | 一括検証　`verify_assimp.py` |

### 元モデル・別版など（101件）

| ファイル | 手掛かり |
|---|---|
| `Mesh/BloodPool_v01/GEO_BloodPool_001.fbx` | 制作内の同名データ　`blood_pool_v01.blend` |
| `Mesh/Curtain_v02/GEO_TitleCurtainWeathered_001.fbx` | 制作内の同名データ　`curtain_v02.blend` |
| `Mesh/Curtain_v03/GEO_TitleCurtainRod_001.fbx` | 制作内の同名データ　`curtain_v03.blend` |
| `Mesh/Duct_Iron_Grate_v03/COL_DuctLouver_v03.fbx` | 制作内の同名データ　`duct_louver_fitted_v03.blend` |
| `Mesh/Enemy/Warden_v26/Warden_Greatsword_v01.fbx` | 用途の確認待ち |
| `Mesh/Enemy/Warden_v26/Warden_Mesh_v26.fbx` | 用途の確認待ち |
| `Mesh/Enemy/Warden_v26/Warden_Mesh_v27.fbx` | 用途の確認待ち |
| `Mesh/Enemy/Warden_v26/Warden_Mesh_v28.fbx` | 用途の確認待ち |
| `Mesh/Enemy/Warden_v26/Warden_Mesh_v29.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v01/COL_Containment_v01.fbx` | 制作内の同名データ　`house_containment_v01.blend` |
| `Mesh/House_Containment_v01/GEO_CellCeiling_v01.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v01/GEO_CellOpenings_v01.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v01/GEO_CellSecurityDoor_v01.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v01/GEO_CellShell_v01.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v01/GEO_DuctCanopy_v01.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v01/GEO_DuctHatch_v01.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v01/GEO_DuctRun_v01.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v01/house_floorplan_v11_DuctRoof.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v02/COL_Containment_v02.fbx` | 制作内の同名データ　`house_containment_v02.blend` |
| `Mesh/House_Containment_v02/GEO_CellBulkhead_v02.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v02/GEO_CellCeiling_v02.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v02/GEO_CellConduit_v02.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v02/GEO_CellFrames_v02.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v02/GEO_CellOpenings_v02.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v02/GEO_CellPortal_v02.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v02/GEO_CellSecurityDoor_v02.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v02/GEO_CellShell_v02.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v04/COL_GroundWing_v04.fbx` | 制作内の同名データ　`house_containment_v04.blend` |
| `Mesh/House_Containment_v04/GEO_GroundCellShell_v04.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v04/GEO_GroundCellSouth_v04.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v04/GEO_GroundCellWest_v04.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v04/GEO_GroundDuctCasing_v04.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v04/GEO_GroundDuctCover_v04.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v04/GEO_GroundDuctDeck_v04.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v04/GEO_GroundDuctLining_v04.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v04/GEO_GroundDuctSoffit_v04.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v04/GEO_GroundSecurityDoor_v04.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v04/GEO_GroundServiceDoor_v04.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v04/GEO_GroundServiceEast_v04.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v04/GEO_GroundServiceShell_v04.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v04/GEO_GroundServiceWest_v04.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v05/COL_GroundWing_v05.fbx` | 制作内の同名データ　`duct_louver_fitted_v03.blend` |
| `Mesh/House_Containment_v05/GEO_GroundSecurityDoor_v05.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v06/GEO_GroundDoorDrawbolts_v06.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v06/GEO_GroundDoorKeepers_v06.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v06/GEO_GroundSecurityDoor_v06.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v06/house_floorplan_v11_GroundWing_BODY.fbx` | 用途の確認待ち |
| `Mesh/House_Containment_v07/COL_CellShroudedBody_v07.fbx` | 制作内の同名データ　`house_containment_v07.blend` |
| `Mesh/House_Containment_v07/GEO_CellShroudedBody_v07.fbx` | 制作内の同名データ　`house_containment_v07.blend` |
| `Mesh/House_Containment_v07/GEO_CellTallyMarks_v07.fbx` | 制作内の同名データ　`house_containment_v07.blend` |
| `Mesh/House_Containment_v07/GEO_CellWardPlate_v07.fbx` | 制作内の同名データ　`house_containment_v07.blend` |
| `Mesh/House_Floorplan_v13/house_floorplan_v13_Kitchen_BODY.fbx` | 用途の確認待ち |
| `Mesh/House_Floorplan_v13/house_floorplan_v13_Kitchen_ROOF.fbx` | 用途の確認待ち |
| `Mesh/House_Floorplan_v14/house_floorplan_v14_Kitchen_BODY.fbx` | 用途の確認待ち |
| `Mesh/MansionPaintings_v01/COL_PaintingLandscape_001.fbx` | 制作内の同名データ　`mansion_paintings_v01.blend` |
| `Mesh/MansionPaintings_v01/COL_PaintingPortrait_001.fbx` | 制作内の同名データ　`mansion_paintings_v01.blend` |
| `Mesh/MansionPaintings_v01/COL_PaintingStillLife_001.fbx` | 制作内の同名データ　`mansion_paintings_v01.blend` |
| `Mesh/MansionPaintings_v01/GEO_PaintingLandscape_001.fbx` | 制作内の同名データ　`mansion_paintings_v01.blend` |
| `Mesh/MansionPaintings_v01/GEO_PaintingPortrait_001.fbx` | 制作内の同名データ　`mansion_paintings_v01.blend` |
| `Mesh/MansionPaintings_v01/GEO_PaintingStillLife_001.fbx` | 制作内の同名データ　`mansion_paintings_v01.blend` |
| `Mesh/MansionPaintings_v02/COL_PaintingLandscape_002.fbx` | 制作内の同名データ　`mansion_paintings_v02.blend` |
| `Mesh/MansionPaintings_v02/COL_PaintingPortrait_002.fbx` | 制作内の同名データ　`mansion_paintings_v02.blend` |
| `Mesh/MansionPaintings_v02/COL_PaintingStillLife_002.fbx` | 制作内の同名データ　`mansion_paintings_v02.blend` |
| `Mesh/MansionPaintings_v02/GEO_PaintingLandscape_002.fbx` | 制作内の同名データ　`mansion_paintings_v02.blend` |
| `Mesh/MansionPaintings_v02/GEO_PaintingPortrait_002.fbx` | 制作内の同名データ　`mansion_paintings_v02.blend` |
| `Mesh/MansionPaintings_v02/GEO_PaintingStillLife_002.fbx` | 制作内の同名データ　`mansion_paintings_v02.blend` |
| `Mesh/MansionPaintings_v03/COL_PaintingLandscape_003.fbx` | 制作内の同名データ　`mansion_paintings_v03.blend` |
| `Mesh/MansionPaintings_v03/COL_PaintingPortrait_003.fbx` | 制作内の同名データ　`mansion_paintings_v03.blend` |
| `Mesh/MansionPaintings_v03/COL_PaintingStillLife_003.fbx` | 制作内の同名データ　`mansion_paintings_v03.blend` |
| `Mesh/MansionPaintings_v03/GEO_PaintingLandscape_003.fbx` | 制作内の同名データ　`mansion_paintings_v03.blend` |
| `Mesh/MansionPaintings_v03/GEO_PaintingPortrait_003.fbx` | 制作内の同名データ　`mansion_paintings_v03.blend` |
| `Mesh/MansionPaintings_v03/GEO_PaintingStillLife_003.fbx` | 制作内の同名データ　`mansion_paintings_v03.blend` |
| `Mesh/MansionPaintings_v04/COL_PaintingPortrait_004.fbx` | 制作内の同名データ　`painting_portrait_v04.blend` |
| `Mesh/MansionPaintings_v04/GEO_PaintingPortrait_004.fbx` | 制作コード　`build_portrait.py` |
| `Mesh/MansionPaintings_v05/COL_PaintingPortrait_005.fbx` | 制作内の同名データ　`painting_portrait_v05.blend` |
| `Mesh/MansionPaintings_v05/GEO_PaintingPortrait_005.fbx` | 制作コード　`build_portrait.py` |
| `Mesh/MansionPaintings_v06/COL_PaintingPortrait_006.fbx` | 制作内の同名データ　`painting_portrait_v06.blend` |
| `Mesh/MansionPaintings_v06/GEO_PaintingPortrait_006.fbx` | 制作コード　`build_portrait.py` |
| `Mesh/MansionPaintings_v07/COL_PaintingPortrait_007.fbx` | 制作内の同名データ　`painting_portrait_v07.blend` |
| `Mesh/MansionPaintings_v07/GEO_PaintingPortrait_007.fbx` | 制作コード　`build_portrait.py` |
| `Mesh/MansionPaintings_v08/COL_PaintingPortrait_008.fbx` | 制作内の同名データ　`painting_portrait_v08.blend` |
| `Mesh/MansionPaintings_v08/GEO_PaintingPortrait_008.fbx` | 制作コード　`build_portrait.py` |
| `Mesh/MansionPaintings_v09/COL_PaintingPortrait_009.fbx` | 制作内の同名データ　`painting_portrait_v09.blend` |
| `Mesh/MincedMeat_v01/COL_MincedMeat_001.fbx` | 制作コード　`build_minced_meat.py` |
| `Mesh/MountainForest_v01/GEO_ForestHemlock_v01.fbx` | 制作内の同名データ　`mountain_forest_v01.blend` |
| `Mesh/MountainForest_v01/GEO_ForestSnag_v01.fbx` | 制作内の同名データ　`mountain_forest_v01.blend` |
| `Mesh/MountainForest_v01/GEO_ForestSpruce_v01.fbx` | 制作内の同名データ　`mountain_forest_v01.blend` |
| `Mesh/MountainForest_v01/GEO_ForestTreeLine_v01.fbx` | 制作内の同名データ　`mountain_forest_v01.blend` |
| `Mesh/MountainForest_v02/GEO_ForestHemlock_v02.fbx` | 制作内の同名データ　`mountain_forest_v02.blend` |
| `Mesh/MountainForest_v02/GEO_ForestSpruce_v02.fbx` | 制作内の同名データ　`mountain_forest_v02.blend` |
| `Mesh/MountainForest_v02/GEO_ForestTreeLine_v02.fbx` | 制作内の同名データ　`mountain_forest_v02.blend` |
| `Mesh/RusticShelfTable_v06/COL_RusticShelfTable_006.fbx` | 制作コード　`build_table_v06.py` |
| `Mesh/TitleWindowSetting_v01/GEO_TitleNightSky_001.fbx` | 制作内の同名データ　`title_window_setting_v01.blend` |
| `Mesh/TitleWindowSetting_v01/GEO_TitleWindowJoinery_001.fbx` | 制作内の同名データ　`title_window_setting_v01.blend` |
| `Mesh/TitleWindowSetting_v02/GEO_TitleWindowJoinery_002.fbx` | 制作内の同名データ　`title_window_setting_v02.blend` |
| `Mesh/TitleWindowSetting_v03/GEO_TitleWindowJoinery_003.fbx` | 制作内の同名データ　`title_window_setting_v03.blend` |
| `Mesh/WornDresser_v01/COL_WornDresser_001.fbx` | 制作コード　`build_dresser.py` |
| `Mesh/WornDresser_v01/GEO_WornDresser_001.fbx` | 制作コード　`build_dresser.py` |
| `Mesh/WornDresser_v02/COL_WornDresser_002.fbx` | 制作コード　`build_dresser.py` |
| `Mesh/WornDresser_v03/COL_WornDresser_003.fbx` | 制作内の同名データ　`worn_dresser_v03.blend` |
| `Mesh/WornDresser_v03/GEO_WornDresser_003.fbx` | 制作内の同名データ　`worn_dresser_v03.blend` |

### テスト（7件）

| ファイル | 手掛かり |
|---|---|
| `Animation/Enemy/Warden_v26/Warden_Cross_Roar_v37.fbx` | テスト　`AssetRegistryTests.cpp` |
| `Animation/Enemy/Warden_v26/Warden_Cross_Roar_v38.fbx` | テスト　`BreakableTableBehaviourTests.cpp` |
| `Animation/Enemy/Warden_v26/Warden_Ledge_Peek_v39.fbx` | テスト　`PeekPlanTests.cpp` |
| `Animation/Enemy/Warden_v26/Warden_LongStride_v26.fbx` | テスト　`SkeletalMeshTests.cpp` |
| `Animation/Enemy/Warden_v26/Warden_Walk_v26.fbx` | テスト　`SkeletalMeshTests.cpp` |
| `Mesh/Enemy/Warden_v26/Warden_Mesh_v30.fbx` | テスト　`AnimationBaselineTests.cpp` |
| `Mesh/House_Floorplan_v10/house_floorplan_v10_BODY.fbx` | テスト　`WindowGlassTests.cpp` |

### コード（36件）

| ファイル | 手掛かり |
|---|---|
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg10_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg11_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg12_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg13_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg14_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg15_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg16_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg17_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg18_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg19_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg1_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg20_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg21_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg22_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg23_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg24_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg2_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg3_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg4_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg5_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg6_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg7_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg8_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg9_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableTop10_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableTop11_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableTop12_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableTop1_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableTop2_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableTop3_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableTop4_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableTop5_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableTop6_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableTop7_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableTop8_009.fbx` | コード　`BreakableTableBehaviour.cpp` |
| `Mesh/RusticShelfTableBreak_v09/GEO_RusticShelfTableTop9_009.fbx` | コード　`BreakableTableBehaviour.cpp` |

### 保存済み（119件）

| ファイル | 手掛かり |
|---|---|
| `Animation/Enemy/Warden_v26/Warden_DragStride_v30.fbx` | 保存　`AlphaScene.json RunAnimation` |
| `Animation/Enemy/Warden_v26/Warden_DragWalk_v30.fbx` | 保存　`AlphaScene.json WalkAnimation` |
| `Animation/Enemy/Warden_v26/Warden_GreatSwordSlash_A.fbx` | 保存　`DebugScene.json PlayerAttackAnimation1` |
| `Animation/Enemy/Warden_v26/Warden_GreatSwordSlash_B.fbx` | 保存　`DebugScene.json PlayerAttackAnimation2` |
| `Animation/Enemy/Warden_v26/Warden_Idle_v26.fbx` | 保存　`AlphaScene.json IdleAnimation` |
| `Animation/Enemy/Warden_v26/Warden_Kitchen_Work_Loop_v26.fbx` | 保存　`AlphaScene.json AnimationPass` |
| `Animation/Enemy/Warden_v26/Warden_Ledge_Peek_v40.fbx` | 保存　`AlphaScene.json PeekHighAnimation` |
| `Animation/Enemy/Warden_v26/Warden_Low_Peek_v41.fbx` | 保存　`AlphaScene.json PeekLowAnimation` |
| `Animation/Enemy/Warden_v26/Warden_OneHandSwordCombo.fbx` | 保存　`DebugScene.json PlayerAttackAnimation3` |
| `Animation/Enemy/Warden_v26/Warden_Player_Overhead_v26.fbx` | 保存　`AlphaScene.json AttackAnimation` |
| `Animation/NPC/CivilianWoman_v01/CivilianWoman_HuddleShiver_v01.fbx` | 保存　`CivilianWomanPrefab.prefab.json AnimationPass` |
| `Animation/Player/Captive_v01/Captive_CrouchIdle_v01.fbx` | 保存　`AlphaScene.json CrouchIdleAnimation` |
| `Animation/Player/Captive_v01/Captive_CrouchWalk_v01.fbx` | 保存　`AlphaScene.json CrouchWalkAnimation` |
| `Animation/Player/Captive_v01/Captive_Idle_v01.fbx` | 保存　`AlphaScene.json AnimationPass` |
| `Animation/Player/Captive_v01/Captive_Lower_v01.fbx` | 保存　`AlphaScene.json CrouchTransitionAnimation` |
| `Animation/Player/Captive_v01/Captive_Run_v01.fbx` | 保存　`AlphaScene.json RunAnimation` |
| `Animation/Player/Captive_v01/Captive_Walk_v01.fbx` | 保存　`AlphaScene.json WalkAnimation` |
| `Mesh/AntiqueSideTable_v06/GEO_AntiqueSideTable_006.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/Balloon/Balloon.obj` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/BareBulbCeilingLamp_v01/GEO_BareBulbCeilingLamp_001.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/BloodPool_v02/GEO_BloodPool_002.fbx` | 保存　`TitleScene.json ModelPass` |
| `Mesh/Bottle_v02/GEO_Bottle_002.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/Crowbar_v01/crowbar_v01_GEO.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/CRT_Television_v03/crt_television_v03_BODY.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/CRT_Television_v03/crt_television_v03_SCREEN.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/Curtain_v01/GEO_Curtain_001.fbx` | 保存　`AlphaScene.json ModelKey` |
| `Mesh/Curtain_v03/GEO_TitleCurtainRing_001.fbx` | 保存　`TitleScene.json ModelPass` |
| `Mesh/Curtain_v03/GEO_TitleCurtainWeathered_002.fbx` | 保存　`TitleScene.json ModelKey` |
| `Mesh/Default/Default.obj` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/DoorBarricadePlank_v03/GEO_DoorBarricadePlank_003.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/Duct_Iron_Grate_v03/GEO_DuctLouver_v03.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/Enemy/Warden_v26/Warden_Mesh_v31.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/GrandfatherClock_v04/clock_v04_MinuteHand_GEO.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/GrandfatherClock_v04/clock_v04_MissingMinuteHand_GEO.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v04/GEO_GroundCellCollar_v04.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v04/GEO_GroundCellLamp_v04.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v04/GEO_GroundCellPortal_v04.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v04/GEO_GroundCellRoof_v04.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v04/GEO_GroundServiceCollar_v04.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v04/GEO_GroundServicePortal_v04.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v04/GEO_GroundServiceRoof_v04.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v05/GEO_GroundCellShell_v05.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v05/GEO_GroundCellSouth_v05.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v05/GEO_GroundCellWest_v05.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v05/GEO_GroundServiceEast_v05.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v05/GEO_GroundServiceShell_v05.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v05/GEO_GroundServiceWest_v05.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v06/GEO_GroundDoorHinges_v06.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v07/GEO_CellChainPair_v07.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v07/GEO_CellIronCuff_v07.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v08/COL_CellFallenBody_v08.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v08/GEO_CellBentAnchor_v08.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v08/GEO_CellFallenBody_v08.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v08/GEO_CellScuffedDeck_v08.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v08/GEO_GroundDoorDrawbolts_v08.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v08/GEO_GroundDoorKeepers_v08.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Containment_v08/GEO_GroundSecurityDoor_v08.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v08/house_floorplan_v08_BODY.fbx` | 保存　`DebugScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/COL_Wing_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/DuctCasing_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/DuctCover_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/DuctDeck_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/DuctLining_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/DuctSoffit_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_Bedroom_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_BedroomFront_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_Collision_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_Entry_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_Floor_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_Foundation_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_HallEast_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_HallNorth_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_HallSouth_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_HallWest_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_InteriorNorth_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_Kitchen_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_KitchenFront_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_KitchenWindowFrame_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_LivingEast_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_LivingSouth_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_LivingWest_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_Roof_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/House_Floorplan_v15/House_Storage_v15.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/HouseDoor_v01/GEO_HouseDoor_NorthRoom_001.fbx` | 保存　`HouseDoor_NorthRoom_v01.prefab.json ModelPass` |
| `Mesh/HouseDoor_v01/GEO_HouseDoor_Standard_001.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/HouseFurniture_v01/GEO_BloodyFridge_001.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/HouseFurniture_v01/GEO_DirtyBed_001.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/KitchenSink_v02/GEO_KitchenSink_002.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/Lighter_Flip_v02/lighter_closed_v02_GEO.fbx` | 保存　`AlphaScene.json ClosedModelKey` |
| `Mesh/Lighter_Flip_v02/lighter_open_v02_GEO.fbx` | 保存　`AlphaScene.json OpenModelKey` |
| `Mesh/Locker/lockerbody.obj` | 保存　`LockerPrefab.prefab.json ModelPass` |
| `Mesh/Locker/lockerdoor.obj` | 保存　`LockerPrefab.prefab.json ModelPass` |
| `Mesh/Mannequin_v04/GEO_Mannequin_004.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/Mansion_Horror_002/doors/GIMMICK_Door_KitchenNorth_002.obj` | 保存　`Door.prefab.json ModelPass` |
| `Mesh/MansionPaintings_v09/GEO_PaintingPortrait_009.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/MincedMeat_v01/GEO_MincedMeat_001.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/MissingNotice_v01/GEO_MissingNotice_001.fbx` | 保存　`MissingNoticePrefab.prefab.json ModelPass` |
| `Mesh/MissingWomanNotice_v01/GEO_MissingWomanNotice_001.fbx` | 保存　`MissingWomanNoticePrefab.prefab.json ModelPass` |
| `Mesh/MountainForest_v01/GEO_ForestFloor_v01.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/MountainForest_v02/GEO_ForestSnag_v02.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/MountainForest_v03/GEO_ForestHemlock_v03.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/MountainForest_v03/GEO_ForestSpruce_v03.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/MountainForest_v03/GEO_ForestTreeLine_v03.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/NPC/CivilianWoman_v01/CivilianWoman_Mesh_v01.fbx` | 保存　`CivilianWomanPrefab.prefab.json ModelPass` |
| `Mesh/ParticleTestFloor/ParticleTestFloor.obj` | 保存　`ParticleScene.json ModelPass` |
| `Mesh/Player/Captive_v01/Captive_Mesh_v01.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/RusticShelfTable_v06/GEO_RusticShelfTable_006.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/TitleWindowSetting_v03/GEO_TitleCurtainRod_002.fbx` | 保存　`TitleScene.json ModelPass` |
| `Mesh/TitleWindowSetting_v03/GEO_TitleKitchenCeiling_001.fbx` | 保存　`TitleScene.json ModelPass` |
| `Mesh/TitleWindowSetting_v04/GEO_TitleWindowJoinery_004.fbx` | 保存　`TitleScene.json ModelPass` |
| `Mesh/TitleWindowSetting_v05/GEO_TitleNightSky_002.fbx` | 保存　`TitleScene.json ModelPass` |
| `Mesh/TVStand_v02/COL_TVStand_002.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/TVStand_v02/GEO_TVStand_002.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/VintageSofaSet_v01/GEO_Sofa_OneSeat_001.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/VintageSofaSet_v01/GEO_Sofa_TwoSeat_001.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/WallBracketLamp_v01/GEO_WallBracketLamp_001.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/WallPowerSwitch_v05/GEO_WallSwitchBody_005.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/WallPowerSwitch_v05/GEO_WallSwitchButton_005.fbx` | 保存　`AlphaScene.json ModelPass` |
| `Mesh/WornDresser_v02/GEO_WornDresser_002.fbx` | 保存　`AlphaScene.json ModelPass` |
