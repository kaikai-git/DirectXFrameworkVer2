# 削除した未使用モデル 131件

最初の整理で削除した FBX は表の131件（計29.52 MiB）。基準コミットは `057c2418`。制作元・検証用の136件は Authoring に移動した。現在使っていない旧版や当たり判定モデルも対象なので、将来再利用したいものは個別に戻す必要がある。

## フォルダ整理後の構成

- Mesh に残るのはゲーム用の138件。屋敷、監禁部屋、森、タイトル画面の窓は、それぞれのフォルダに部品と共有画像をまとめた。
- Warden のテストはゲームと同じ Warden_Mesh を使う。最初の整理でテスト用に残した目のない旧モデルと専用のリグは、今回のフォルダ整理で削除した。
- 窓の比較に使うガラスなしの家と画像は [テスト用フォルダ](../tests/Fixtures/WindowGlass/Mesh) に移動した。DebugScene の家にはガラスがあるため、両方のデータを残している。

## 復元方法

ゲームが読み込まない `DirectXFrameworkVer2/assets/Authoring` は、フォルダ整理後に制作ファイル550件とともに削除した。制作を再開する場合は、リポジトリ直下で `git restore --source=43e76a5b --worktree -- DirectXFrameworkVer2/assets/Authoring` を実行すると、削除直前の状態に戻せる。個別のファイルやフォルダを指定してもよい。

リポジトリ直下で `git restore --source=057c2418 --worktree -- "DirectXFrameworkVer2/assets/Mesh/フォルダ/ファイル.fbx"` を実行する。パスは表の対象に合わせる。復元先に同名ファイルがある場合は、先に退避する。

ゲームで再利用する場合は、末尾の「ゲーム用モデルの変更前後」で画像の移動先を確認する。例えば `AntiqueSideTable_v06` の画像は `AntiqueSideTable` にある。復元した FBX の相対パスで画像を読めるように配置し、既存のキーと重複しない名前で保存する。

今回のフォルダ整理直前の Mesh と変更対象のスクリプトは `x64/ModelCleanup/folders/before.zip` に退避した。画像のファイル名も変更しているため、整理前の FBX を戻す場合は、対応する画像も同じ ZIP から取り出す。

最初の整理では `x64/ModelCleanup/originals.zip` に移行前の267件を保存し、削除した131件の SHA-256 を照合した。ZIPはビルド用フォルダの整理で消えることがある。

## 対象一覧

パスの起点は `DirectXFrameworkVer2/assets/Mesh/` 。

| 番号 | FBX | KiB |
|---:|---|---:|
| 1 | `AntiqueSideTable_v06/COL_AntiqueSideTable_006.fbx` | 18.7 |
| 2 | `BareBulbCeilingLamp_v01/COL_BareBulbCeilingLamp_001.fbx` | 11.7 |
| 3 | `BloodPool_v01/GEO_BloodPool_001.fbx` | 17.1 |
| 4 | `Crowbar_v01/crowbar_v01_COL.fbx` | 18.2 |
| 5 | `CRT_Television_v03/crt_television_v03_COL.fbx` | 11.0 |
| 6 | `CRT_Television_v03/crt_television_v03_GEO.fbx` | 29.4 |
| 7 | `Curtain_v01/COL_Curtain_001.fbx` | 11.5 |
| 8 | `Curtain_v02/GEO_TitleCurtainWeathered_001.fbx` | 20.6 |
| 9 | `Curtain_v03/GEO_TitleCurtainRod_001.fbx` | 19.5 |
| 10 | `DoorBarricadePlank_v03/COL_DoorBarricadePlank_003.fbx` | 11.7 |
| 11 | `Duct_Iron_Grate_v03/COL_DuctLouver_v03.fbx` | 11.4 |
| 12 | `Enemy/BagMan_Mesh_Tpose.fbx` | 82.2 |
| 13 | `Enemy/Warden_v26/Warden_Greatsword_Mesh_v31.fbx` | 5100.5 |
| 14 | `Enemy/Warden_v26/Warden_Greatsword_v01.fbx` | 100.1 |
| 15 | `Enemy/Warden_v26/Warden_Mesh_v26.fbx` | 5586.2 |
| 16 | `Enemy/Warden_v26/Warden_Mesh_v27.fbx` | 5204.6 |
| 17 | `Enemy/Warden_v26/Warden_Mesh_v28.fbx` | 5288.2 |
| 18 | `Enemy/Warden_v26/Warden_Mesh_v29.fbx` | 5244.8 |
| 19 | `GrandfatherClock_v04/clock_v04_Assembled_GEO.fbx` | 51.3 |
| 20 | `GrandfatherClock_v04/clock_v04_Body_COL.fbx` | 11.6 |
| 21 | `GrandfatherClock_v04/clock_v04_Body_GEO.fbx` | 43.2 |
| 22 | `GrandfatherClock_v04/clock_v04_MinuteHand_COL.fbx` | 11.6 |
| 23 | `GrandfatherClock_v04/clock_v04_Pendulum_GEO.fbx` | 19.9 |
| 24 | `House_Containment_v01/COL_Containment_v01.fbx` | 13.1 |
| 25 | `House_Containment_v01/GEO_CellCeiling_v01.fbx` | 18.0 |
| 26 | `House_Containment_v01/GEO_CellOpenings_v01.fbx` | 36.8 |
| 27 | `House_Containment_v01/GEO_CellSecurityDoor_v01.fbx` | 22.1 |
| 28 | `House_Containment_v01/GEO_CellShell_v01.fbx` | 29.6 |
| 29 | `House_Containment_v01/GEO_DuctCanopy_v01.fbx` | 20.8 |
| 30 | `House_Containment_v01/GEO_DuctHatch_v01.fbx` | 21.7 |
| 31 | `House_Containment_v01/GEO_DuctRun_v01.fbx` | 23.9 |
| 32 | `House_Containment_v01/house_floorplan_v11_DuctRoof.fbx` | 122.8 |
| 33 | `House_Containment_v02/COL_Containment_v02.fbx` | 14.9 |
| 34 | `House_Containment_v02/GEO_CellBulkhead_v02.fbx` | 24.2 |
| 35 | `House_Containment_v02/GEO_CellCeiling_v02.fbx` | 17.9 |
| 36 | `House_Containment_v02/GEO_CellConduit_v02.fbx` | 21.2 |
| 37 | `House_Containment_v02/GEO_CellFrames_v02.fbx` | 25.9 |
| 38 | `House_Containment_v02/GEO_CellOpenings_v02.fbx` | 25.2 |
| 39 | `House_Containment_v02/GEO_CellPortal_v02.fbx` | 21.5 |
| 40 | `House_Containment_v02/GEO_CellSecurityDoor_v02.fbx` | 24.4 |
| 41 | `House_Containment_v02/GEO_CellShell_v02.fbx` | 29.7 |
| 42 | `House_Containment_v04/COL_GroundWing_v04.fbx` | 15.3 |
| 43 | `House_Containment_v04/GEO_GroundCellShell_v04.fbx` | 29.8 |
| 44 | `House_Containment_v04/GEO_GroundCellSouth_v04.fbx` | 25.5 |
| 45 | `House_Containment_v04/GEO_GroundCellWest_v04.fbx` | 22.3 |
| 46 | `House_Containment_v04/GEO_GroundDuctCasing_v04.fbx` | 20.3 |
| 47 | `House_Containment_v04/GEO_GroundDuctCover_v04.fbx` | 20.4 |
| 48 | `House_Containment_v04/GEO_GroundDuctDeck_v04.fbx` | 18.9 |
| 49 | `House_Containment_v04/GEO_GroundDuctLining_v04.fbx` | 20.3 |
| 50 | `House_Containment_v04/GEO_GroundDuctSoffit_v04.fbx` | 19.0 |
| 51 | `House_Containment_v04/GEO_GroundSecurityDoor_v04.fbx` | 32.1 |
| 52 | `House_Containment_v04/GEO_GroundServiceDoor_v04.fbx` | 25.3 |
| 53 | `House_Containment_v04/GEO_GroundServiceEast_v04.fbx` | 25.0 |
| 54 | `House_Containment_v04/GEO_GroundServiceShell_v04.fbx` | 29.2 |
| 55 | `House_Containment_v04/GEO_GroundServiceWest_v04.fbx` | 22.6 |
| 56 | `House_Containment_v05/COL_GroundWing_v05.fbx` | 15.1 |
| 57 | `House_Containment_v05/GEO_GroundSecurityDoor_v05.fbx` | 32.1 |
| 58 | `House_Containment_v06/GEO_GroundDoorDrawbolts_v06.fbx` | 30.8 |
| 59 | `House_Containment_v06/GEO_GroundDoorKeepers_v06.fbx` | 28.4 |
| 60 | `House_Containment_v06/GEO_GroundSecurityDoor_v06.fbx` | 42.0 |
| 61 | `House_Containment_v06/house_floorplan_v11_GroundWing_BODY.fbx` | 265.2 |
| 62 | `House_Containment_v07/COL_CellShroudedBody_v07.fbx` | 11.8 |
| 63 | `House_Containment_v07/GEO_CellShroudedBody_v07.fbx` | 25.1 |
| 64 | `House_Containment_v07/GEO_CellTallyMarks_v07.fbx` | 20.2 |
| 65 | `House_Containment_v07/GEO_CellWardPlate_v07.fbx` | 21.6 |
| 66 | `House_Floorplan_v08/house_floorplan_v08_COL.fbx` | 77.9 |
| 67 | `House_Floorplan_v08/house_floorplan_v08_ROOF.fbx` | 114.7 |
| 68 | `House_Floorplan_v13/house_floorplan_v13_Kitchen_BODY.fbx` | 277.8 |
| 69 | `House_Floorplan_v13/house_floorplan_v13_Kitchen_ROOF.fbx` | 121.8 |
| 70 | `House_Floorplan_v14/house_floorplan_v14_Kitchen_BODY.fbx` | 279.2 |
| 71 | `HouseDoor_v01/COL_HouseDoor_NorthRoom_001.fbx` | 18.2 |
| 72 | `HouseDoor_v01/COL_HouseDoor_Standard_001.fbx` | 18.2 |
| 73 | `HouseFurniture_v01/COL_BloodyFridge_001.fbx` | 18.2 |
| 74 | `HouseFurniture_v01/COL_DirtyBed_001.fbx` | 18.2 |
| 75 | `KitchenSink_v02/COL_KitchenSink_002.fbx` | 18.2 |
| 76 | `Lighter_Flip_v02/lighter_closed_v02_COL.fbx` | 11.7 |
| 77 | `Lighter_Flip_v02/lighter_open_v02_COL.fbx` | 13.9 |
| 78 | `Mannequin_v04/COL_Mannequin_004.fbx` | 11.5 |
| 79 | `MansionPaintings_v01/COL_PaintingLandscape_001.fbx` | 18.3 |
| 80 | `MansionPaintings_v01/COL_PaintingPortrait_001.fbx` | 18.2 |
| 81 | `MansionPaintings_v01/COL_PaintingStillLife_001.fbx` | 18.3 |
| 82 | `MansionPaintings_v01/GEO_PaintingLandscape_001.fbx` | 19.3 |
| 83 | `MansionPaintings_v01/GEO_PaintingPortrait_001.fbx` | 19.3 |
| 84 | `MansionPaintings_v01/GEO_PaintingStillLife_001.fbx` | 19.1 |
| 85 | `MansionPaintings_v02/COL_PaintingLandscape_002.fbx` | 18.3 |
| 86 | `MansionPaintings_v02/COL_PaintingPortrait_002.fbx` | 18.2 |
| 87 | `MansionPaintings_v02/COL_PaintingStillLife_002.fbx` | 18.3 |
| 88 | `MansionPaintings_v02/GEO_PaintingLandscape_002.fbx` | 19.3 |
| 89 | `MansionPaintings_v02/GEO_PaintingPortrait_002.fbx` | 19.3 |
| 90 | `MansionPaintings_v02/GEO_PaintingStillLife_002.fbx` | 19.1 |
| 91 | `MansionPaintings_v03/COL_PaintingLandscape_003.fbx` | 18.3 |
| 92 | `MansionPaintings_v03/COL_PaintingPortrait_003.fbx` | 18.2 |
| 93 | `MansionPaintings_v03/COL_PaintingStillLife_003.fbx` | 18.3 |
| 94 | `MansionPaintings_v03/GEO_PaintingLandscape_003.fbx` | 19.3 |
| 95 | `MansionPaintings_v03/GEO_PaintingPortrait_003.fbx` | 19.3 |
| 96 | `MansionPaintings_v03/GEO_PaintingStillLife_003.fbx` | 19.1 |
| 97 | `MansionPaintings_v04/COL_PaintingPortrait_004.fbx` | 18.4 |
| 98 | `MansionPaintings_v04/GEO_PaintingPortrait_004.fbx` | 19.4 |
| 99 | `MansionPaintings_v05/COL_PaintingPortrait_005.fbx` | 18.4 |
| 100 | `MansionPaintings_v05/GEO_PaintingPortrait_005.fbx` | 19.4 |
| 101 | `MansionPaintings_v06/COL_PaintingPortrait_006.fbx` | 18.4 |
| 102 | `MansionPaintings_v06/GEO_PaintingPortrait_006.fbx` | 19.4 |
| 103 | `MansionPaintings_v07/COL_PaintingPortrait_007.fbx` | 18.4 |
| 104 | `MansionPaintings_v07/GEO_PaintingPortrait_007.fbx` | 19.4 |
| 105 | `MansionPaintings_v08/COL_PaintingPortrait_008.fbx` | 18.4 |
| 106 | `MansionPaintings_v08/GEO_PaintingPortrait_008.fbx` | 19.4 |
| 107 | `MansionPaintings_v09/COL_PaintingPortrait_009.fbx` | 18.4 |
| 108 | `MincedMeat_v01/COL_MincedMeat_001.fbx` | 18.5 |
| 109 | `MissingNotice_v01/COL_MissingNotice_001.fbx` | 10.8 |
| 110 | `MissingWomanNotice_v01/COL_MissingWomanNotice_001.fbx` | 10.8 |
| 111 | `MountainForest_v01/GEO_ForestHemlock_v01.fbx` | 20.8 |
| 112 | `MountainForest_v01/GEO_ForestSnag_v01.fbx` | 21.4 |
| 113 | `MountainForest_v01/GEO_ForestSpruce_v01.fbx` | 20.8 |
| 114 | `MountainForest_v01/GEO_ForestTreeLine_v01.fbx` | 20.4 |
| 115 | `MountainForest_v02/GEO_ForestHemlock_v02.fbx` | 23.5 |
| 116 | `MountainForest_v02/GEO_ForestSpruce_v02.fbx` | 23.6 |
| 117 | `MountainForest_v02/GEO_ForestTreeLine_v02.fbx` | 22.0 |
| 118 | `RusticShelfTable_v06/COL_RusticShelfTable_006.fbx` | 11.9 |
| 119 | `TitleWindowSetting_v01/GEO_TitleNightSky_001.fbx` | 17.8 |
| 120 | `TitleWindowSetting_v01/GEO_TitleWindowJoinery_001.fbx` | 19.6 |
| 121 | `TitleWindowSetting_v02/GEO_TitleWindowJoinery_002.fbx` | 19.4 |
| 122 | `TitleWindowSetting_v03/GEO_TitleWindowJoinery_003.fbx` | 19.2 |
| 123 | `VintageSofaSet_v01/COL_Sofa_OneSeat_001.fbx` | 11.7 |
| 124 | `VintageSofaSet_v01/COL_Sofa_TwoSeat_001.fbx` | 11.7 |
| 125 | `WallBracketLamp_v01/COL_WallBracketLamp_001.fbx` | 11.6 |
| 126 | `WallPowerSwitch_v05/COL_WallPowerSwitch_005.fbx` | 18.3 |
| 127 | `WornDresser_v01/COL_WornDresser_001.fbx` | 18.3 |
| 128 | `WornDresser_v01/GEO_WornDresser_001.fbx` | 20.1 |
| 129 | `WornDresser_v02/COL_WornDresser_002.fbx` | 18.2 |
| 130 | `WornDresser_v03/COL_WornDresser_003.fbx` | 18.2 |
| 131 | `WornDresser_v03/GEO_WornDresser_003.fbx` | 19.4 |


## ゲーム用モデルの変更前後

次のパスは `DirectXFrameworkVer2/assets/Mesh/` を基準とする。

| 変更前 | 変更後 |
|---|---|
| `AntiqueSideTable_v06/GEO_AntiqueSideTable_006.fbx` | `AntiqueSideTable/GEO_AntiqueSideTable.fbx` |
| `BareBulbCeilingLamp_v01/GEO_BareBulbCeilingLamp_001.fbx` | `BareBulbCeilingLamp/GEO_BareBulbCeilingLamp.fbx` |
| `BloodPool_v02/GEO_BloodPool_002.fbx` | `BloodPool/GEO_BloodPool.fbx` |
| `Bottle_v02/GEO_Bottle_002.fbx` | `Bottle/GEO_Bottle.fbx` |
| `Crowbar_v01/crowbar_v01_GEO.fbx` | `Crowbar/crowbar_GEO.fbx` |
| `CRT_Television_v03/crt_television_v03_BODY.fbx` | `CRT_Television/crt_television_BODY.fbx` |
| `CRT_Television_v03/crt_television_v03_SCREEN.fbx` | `CRT_Television/crt_television_SCREEN.fbx` |
| `Curtain_v01/GEO_Curtain_001.fbx` | `Curtain/GEO_Curtain.fbx` |
| `Curtain_v03/GEO_TitleCurtainRing_001.fbx` | `TitleCurtain/GEO_TitleCurtainRing.fbx` |
| `Curtain_v03/GEO_TitleCurtainWeathered_002.fbx` | `TitleCurtain/GEO_TitleCurtainWeathered.fbx` |
| `DoorBarricadePlank_v03/GEO_DoorBarricadePlank_003.fbx` | `DoorBarricadePlank/GEO_DoorBarricadePlank.fbx` |
| `Duct_Iron_Grate_v03/GEO_DuctLouver_v03.fbx` | `Duct_Iron_Grate/GEO_DuctLouver.fbx` |
| `Enemy/Warden_v26/Warden_Mesh_v30.fbx` | 削除。テストは現行の Warden_Mesh を使用 |
| `Enemy/Warden_v26/Warden_Mesh_v31.fbx` | `Enemy/Warden/Warden_Mesh.fbx` |
| `GrandfatherClock_v04/clock_v04_MinuteHand_GEO.fbx` | `GrandfatherClock/clock_MinuteHand_GEO.fbx` |
| `GrandfatherClock_v04/clock_v04_MissingMinuteHand_GEO.fbx` | `GrandfatherClock/clock_MissingMinuteHand_GEO.fbx` |
| `House_Containment_v04/GEO_GroundCellCollar_v04.fbx` | `House_Containment/GEO_GroundCellCollar.fbx` |
| `House_Containment_v04/GEO_GroundCellLamp_v04.fbx` | `House_Containment/GEO_GroundCellLamp.fbx` |
| `House_Containment_v04/GEO_GroundCellPortal_v04.fbx` | `House_Containment/GEO_GroundCellPortal.fbx` |
| `House_Containment_v04/GEO_GroundCellRoof_v04.fbx` | `House_Containment/GEO_GroundCellRoof.fbx` |
| `House_Containment_v04/GEO_GroundServiceCollar_v04.fbx` | `House_Containment/GEO_GroundServiceCollar.fbx` |
| `House_Containment_v04/GEO_GroundServicePortal_v04.fbx` | `House_Containment/GEO_GroundServicePortal.fbx` |
| `House_Containment_v04/GEO_GroundServiceRoof_v04.fbx` | `House_Containment/GEO_GroundServiceRoof.fbx` |
| `House_Containment_v05/GEO_GroundCellShell_v05.fbx` | `House_Containment/GEO_GroundCellShell.fbx` |
| `House_Containment_v05/GEO_GroundCellSouth_v05.fbx` | `House_Containment/GEO_GroundCellSouth.fbx` |
| `House_Containment_v05/GEO_GroundCellWest_v05.fbx` | `House_Containment/GEO_GroundCellWest.fbx` |
| `House_Containment_v05/GEO_GroundServiceEast_v05.fbx` | `House_Containment/GEO_GroundServiceEast.fbx` |
| `House_Containment_v05/GEO_GroundServiceShell_v05.fbx` | `House_Containment/GEO_GroundServiceShell.fbx` |
| `House_Containment_v05/GEO_GroundServiceWest_v05.fbx` | `House_Containment/GEO_GroundServiceWest.fbx` |
| `House_Containment_v06/GEO_GroundDoorHinges_v06.fbx` | `House_Containment/GEO_GroundDoorHinges.fbx` |
| `House_Containment_v07/GEO_CellChainPair_v07.fbx` | `House_Containment/GEO_CellChainPair.fbx` |
| `House_Containment_v07/GEO_CellIronCuff_v07.fbx` | `House_Containment/GEO_CellIronCuff.fbx` |
| `House_Containment_v08/COL_CellFallenBody_v08.fbx` | `House_Containment/COL_CellFallenBody.fbx` |
| `House_Containment_v08/GEO_CellBentAnchor_v08.fbx` | `House_Containment/GEO_CellBentAnchor.fbx` |
| `House_Containment_v08/GEO_CellFallenBody_v08.fbx` | `House_Containment/GEO_CellFallenBody.fbx` |
| `House_Containment_v08/GEO_CellScuffedDeck_v08.fbx` | `House_Containment/GEO_CellScuffedDeck.fbx` |
| `House_Containment_v08/GEO_GroundDoorDrawbolts_v08.fbx` | `House_Containment/GEO_GroundDoorDrawbolts.fbx` |
| `House_Containment_v08/GEO_GroundDoorKeepers_v08.fbx` | `House_Containment/GEO_GroundDoorKeepers.fbx` |
| `House_Containment_v08/GEO_GroundSecurityDoor_v08.fbx` | `House_Containment/GEO_GroundSecurityDoor.fbx` |
| `House_Floorplan_v08/house_floorplan_v08_BODY.fbx` | `House_Floorplan/house_floorplan_BODY.fbx` |
| `House_Floorplan_v10/house_floorplan_v10_BODY.fbx` | [テスト用の家](../tests/Fixtures/WindowGlass/Mesh/house_floorplan_BODY_WithoutGlass.fbx) |
| `House_Floorplan_v15/COL_Wing_v15.fbx` | `House_Floorplan/COL_Wing.fbx` |
| `House_Floorplan_v15/DuctCasing_v15.fbx` | `House_Floorplan/DuctCasing.fbx` |
| `House_Floorplan_v15/DuctCover_v15.fbx` | `House_Floorplan/DuctCover.fbx` |
| `House_Floorplan_v15/DuctDeck_v15.fbx` | `House_Floorplan/DuctDeck.fbx` |
| `House_Floorplan_v15/DuctLining_v15.fbx` | `House_Floorplan/DuctLining.fbx` |
| `House_Floorplan_v15/DuctSoffit_v15.fbx` | `House_Floorplan/DuctSoffit.fbx` |
| `House_Floorplan_v15/House_Bedroom_v15.fbx` | `House_Floorplan/House_Bedroom.fbx` |
| `House_Floorplan_v15/House_BedroomFront_v15.fbx` | `House_Floorplan/House_BedroomFront.fbx` |
| `House_Floorplan_v15/House_Collision_v15.fbx` | `House_Floorplan/House_Collision.fbx` |
| `House_Floorplan_v15/House_Entry_v15.fbx` | `House_Floorplan/House_Entry.fbx` |
| `House_Floorplan_v15/House_Floor_v15.fbx` | `House_Floorplan/House_Floor.fbx` |
| `House_Floorplan_v15/House_Foundation_v15.fbx` | `House_Floorplan/House_Foundation.fbx` |
| `House_Floorplan_v15/House_HallEast_v15.fbx` | `House_Floorplan/House_HallEast.fbx` |
| `House_Floorplan_v15/House_HallNorth_v15.fbx` | `House_Floorplan/House_HallNorth.fbx` |
| `House_Floorplan_v15/House_HallSouth_v15.fbx` | `House_Floorplan/House_HallSouth.fbx` |
| `House_Floorplan_v15/House_HallWest_v15.fbx` | `House_Floorplan/House_HallWest.fbx` |
| `House_Floorplan_v15/House_InteriorNorth_v15.fbx` | `House_Floorplan/House_InteriorNorth.fbx` |
| `House_Floorplan_v15/House_Kitchen_v15.fbx` | `House_Floorplan/House_Kitchen.fbx` |
| `House_Floorplan_v15/House_KitchenFront_v15.fbx` | `House_Floorplan/House_KitchenFront.fbx` |
| `House_Floorplan_v15/House_KitchenWindowFrame_v15.fbx` | `House_Floorplan/House_KitchenWindowFrame.fbx` |
| `House_Floorplan_v15/House_LivingEast_v15.fbx` | `House_Floorplan/House_LivingEast.fbx` |
| `House_Floorplan_v15/House_LivingSouth_v15.fbx` | `House_Floorplan/House_LivingSouth.fbx` |
| `House_Floorplan_v15/House_LivingWest_v15.fbx` | `House_Floorplan/House_LivingWest.fbx` |
| `House_Floorplan_v15/House_Roof_v15.fbx` | `House_Floorplan/House_Roof.fbx` |
| `House_Floorplan_v15/House_Storage_v15.fbx` | `House_Floorplan/House_Storage.fbx` |
| `HouseDoor_v01/GEO_HouseDoor_NorthRoom_001.fbx` | `HouseDoor/GEO_HouseDoor_NorthRoom.fbx` |
| `HouseDoor_v01/GEO_HouseDoor_Standard_001.fbx` | `HouseDoor/GEO_HouseDoor_Standard.fbx` |
| `HouseFurniture_v01/GEO_BloodyFridge_001.fbx` | `HouseFurniture/GEO_BloodyFridge.fbx` |
| `HouseFurniture_v01/GEO_DirtyBed_001.fbx` | `HouseFurniture/GEO_DirtyBed.fbx` |
| `KitchenSink_v02/GEO_KitchenSink_002.fbx` | `KitchenSink/GEO_KitchenSink.fbx` |
| `Lighter_Flip_v02/lighter_closed_v02_GEO.fbx` | `Lighter_Flip/lighter_closed_GEO.fbx` |
| `Lighter_Flip_v02/lighter_open_v02_GEO.fbx` | `Lighter_Flip/lighter_open_GEO.fbx` |
| `Mannequin_v04/GEO_Mannequin_004.fbx` | `Mannequin/GEO_Mannequin.fbx` |
| `Mansion_Horror_002/doors/GIMMICK_Door_KitchenNorth_002.obj` | `Mansion_Horror/doors/GIMMICK_Door_KitchenNorth.obj` |
| `MansionPaintings_v09/GEO_PaintingPortrait_009.fbx` | `MansionPaintings/GEO_PaintingPortrait.fbx` |
| `MincedMeat_v01/GEO_MincedMeat_001.fbx` | `MincedMeat/GEO_MincedMeat.fbx` |
| `MissingNotice_v01/GEO_MissingNotice_001.fbx` | `MissingNotice/GEO_MissingNotice.fbx` |
| `MissingWomanNotice_v01/GEO_MissingWomanNotice_001.fbx` | `MissingWomanNotice/GEO_MissingWomanNotice.fbx` |
| `MountainForest_v01/GEO_ForestFloor_v01.fbx` | `MountainForest/GEO_ForestFloor.fbx` |
| `MountainForest_v02/GEO_ForestSnag_v02.fbx` | `MountainForest/GEO_ForestSnag.fbx` |
| `MountainForest_v03/GEO_ForestHemlock_v03.fbx` | `MountainForest/GEO_ForestHemlock.fbx` |
| `MountainForest_v03/GEO_ForestSpruce_v03.fbx` | `MountainForest/GEO_ForestSpruce.fbx` |
| `MountainForest_v03/GEO_ForestTreeLine_v03.fbx` | `MountainForest/GEO_ForestTreeLine.fbx` |
| `NPC/CivilianWoman_v01/CivilianWoman_Mesh_v01.fbx` | `NPC/CivilianWoman/CivilianWoman_Mesh.fbx` |
| `Player/Captive_v01/Captive_Mesh_v01.fbx` | `Player/Captive/Captive_Mesh.fbx` |
| `RusticShelfTable_v06/GEO_RusticShelfTable_006.fbx` | `RusticShelfTable/GEO_RusticShelfTable.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg10_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg10.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg11_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg11.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg12_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg12.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg13_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg13.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg14_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg14.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg15_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg15.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg16_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg16.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg17_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg17.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg18_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg18.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg19_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg19.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg1_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg1.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg20_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg20.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg21_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg21.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg22_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg22.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg23_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg23.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg24_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg24.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg2_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg2.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg3_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg3.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg4_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg4.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg5_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg5.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg6_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg6.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg7_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg7.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg8_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg8.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableLeg9_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableLeg9.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableTop10_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableTop10.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableTop11_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableTop11.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableTop12_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableTop12.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableTop1_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableTop1.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableTop2_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableTop2.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableTop3_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableTop3.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableTop4_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableTop4.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableTop5_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableTop5.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableTop6_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableTop6.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableTop7_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableTop7.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableTop8_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableTop8.fbx` |
| `RusticShelfTableBreak_v09/GEO_RusticShelfTableTop9_009.fbx` | `RusticShelfTableBreak/GEO_RusticShelfTableTop9.fbx` |
| `TitleWindowSetting_v03/GEO_TitleCurtainRod_002.fbx` | `TitleWindowSetting/GEO_TitleCurtainRod.fbx` |
| `TitleWindowSetting_v03/GEO_TitleKitchenCeiling_001.fbx` | `TitleWindowSetting/GEO_TitleKitchenCeiling.fbx` |
| `TitleWindowSetting_v04/GEO_TitleWindowJoinery_004.fbx` | `TitleWindowSetting/GEO_TitleWindowJoinery.fbx` |
| `TitleWindowSetting_v05/GEO_TitleNightSky_002.fbx` | `TitleWindowSetting/GEO_TitleNightSky.fbx` |
| `TVStand_v02/COL_TVStand_002.fbx` | `TVStand/COL_TVStand.fbx` |
| `TVStand_v02/GEO_TVStand_002.fbx` | `TVStand/GEO_TVStand.fbx` |
| `VintageSofaSet_v01/GEO_Sofa_OneSeat_001.fbx` | `VintageSofaSet/GEO_Sofa_OneSeat.fbx` |
| `VintageSofaSet_v01/GEO_Sofa_TwoSeat_001.fbx` | `VintageSofaSet/GEO_Sofa_TwoSeat.fbx` |
| `WallBracketLamp_v01/GEO_WallBracketLamp_001.fbx` | `WallBracketLamp/GEO_WallBracketLamp.fbx` |
| `WallPowerSwitch_v05/GEO_WallSwitchBody_005.fbx` | `WallPowerSwitch/GEO_WallSwitchBody.fbx` |
| `WallPowerSwitch_v05/GEO_WallSwitchButton_005.fbx` | `WallPowerSwitch/GEO_WallSwitchButton.fbx` |
| `WornDresser_v02/GEO_WornDresser_002.fbx` | `WornDresser/GEO_WornDresser.fbx` |
