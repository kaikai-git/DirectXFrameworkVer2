# Prefab V1の利用と実装

## Editorでの操作

Debug起動のEdit Modeで、HierarchyからScene直下のWorld Objectを選択する。`Prefabs`ウィンドウで名前を入力し、`Create Prefab From Selected`を押す。RootとWorldの子孫が`assets/Prefabs/<名前>.prefab.json`へ保存され、生成元はUUIDと参照を保ったままInstanceになる。

- 一覧の`Instantiate`で同じPrefabを配置する。新しいInstanceには独立したScene UUIDを割り当てる。
- InspectorまたはGizmoで登録Propertyを編集する。Overrideには`*`を表示する。RootのPosition・RotationはScene固有の配置、ScaleはOverrideになる。
- Inspectorの`Apply`は適用可能なOverrideをAssetへ保存する。他Instanceの値はそのままなので、続けて一覧の`Reload Instances`でScene内の全Instanceを更新する。
- `Revert`は配置を維持してOverrideを取り除き、Asset値へ戻す。`Unpack`は現在のObject・Component・UUIDを維持して接続を解除する。
- 構造を変更する場合は`Unpack`して編集し、新しい名前でPrefabを作る。V1では接続中の構造変更や基本設定の編集を扱わない。
- `Ctrl+S`でSceneを保存する。通常Objectは完全データ、Prefabは接続RecordとOverrideを保存する。

これらの編集操作はフレーム末尾に実行する。Playと同じフレームでApplyを要求した場合も、Applyの結果を確定してからSnapshotを作る。Apply失敗時はOverrideを保持する。StopではAssetを読み直さずSnapshotから復元する。

## 参照と破棄

GameObject参照はPropertyRegistryへ登録する。Prefab内部はPrefabObjectIdでAssetへ保存し、Scene展開時にUUIDへ変換する。外部Scene参照はInstanceのOverrideに保存し、AssetへApplyしない。明示的なNoneもOverrideとして扱う。

全Instanceが共有するPlayerCameraなどの役割は`ReferenceUsage::RuntimeOnly`として登録し、Gameplay ComponentでRuntimeに解決する。PrefabManagerにはゲーム固有の探索処理を入れない。

RuntimeではTransform・Active・Enableなどの変更や内部の子の破棄を許可する。Overrideは増えない。Rootの通常の`GameObject::Destroy()`は、親子関係が変わっていてもInstanceIdが一致する全ObjectとRecordを破棄する。Runtime生成InstanceはSceneファイルに保存しない。

## Componentを追加するときの契約

標準型の登録関数は安定した保存Key、型、範囲、値の入出力、編集通知を持つ。独自GUIには次の対応が必要になる。

1. 保存する値をKeyと型付きで登録する。登録外のモデル・画像設定などはV1のReload対象外になる。
2. ユーザー操作で値が変わったときだけ`GetProperties().NotifyUserEdited(key)`を呼ぶ。通常SetterやLoadからは通知しない。
3. 複数値の制約は`ValidateProperties(finalValues, error)`で、全値を実体に書く前に検証する。
4. 派生値の更新は`OnPropertiesApplied(changedKeys, source)`で行う。Reload／Revertでは全値の書き込み後にComponentごとに一度呼ばれる。ファイル読み込みなどの失敗可能な処理は置かない。

同型Componentが複数あってもPrefabComponentIdで識別する。Component Typeや一覧の順番をOverrideの識別子に使わない。

## エラーと保存形式

AssetはPrefabVersion 1、SceneはSceneVersion 2を使用する。旧ObjectsのみのSceneも読める。Play Snapshotは完全展開したObjectsと全Recordを持ち、ディスクSceneとは別形式で保存する。

Reloadは構造SignatureとReload対象外データのSignatureを検証する。Object・Component・Hierarchy変更は`Structural Mismatch`、Active・Layer・Tag・Enable・モデルなどの変更は`Unsupported Prefab Change`として拒否する。全Instanceの最終値を検証してから一括更新するため、一つでも失敗すると全Instanceを維持する。

解決不能なOverrideはInvalid Overrideとして保存し、その項目を適用しない。Inspectorで明示的に削除できる。値の型・範囲・相互制約の不正は更新失敗として扱う。

Assetが見つからない場合は実Objectを生成せず、Missing PrefabのRecordをHierarchyとInspectorへ表示する。保存してもUUID対応とOverrideを保持する。Assetを戻してSceneを再ロードすると復旧する。V1ではMissing状態のHot Recoveryは扱わない。

Asset保存は一時ファイルへの書き込み、Close、再読込検証、Windowsのファイル置換の順で確定する。失敗時は元AssetとOverrideを維持する。

## 実装の配置

| 場所 | 役割 |
| --- | --- |
| `Source/Prefab/PrefabManager.*` | 作成・生成・編集・Reload、Property Policy、編集予約とUI |
| `Source/Prefab/PrefabSerializer.*` | Record保存形式、JSON形式検証、Atomicファイル保存 |
| `Source/Prefab/PrefabTypes.h` | Recordと操作結果、操作種別 |
| `Source/Prefab/PrefabPath.h` | UTF-8とWindowsのファイルパスの変換 |
| `Source/Component/Property/` | Propertyの型・範囲・読み書き・ユーザー編集通知 |
| `Source/Scene/Base/Scene.*` | Record所有、完全構築とLifecycle、Scene保存とSnapshot、Instance破棄 |
| `Source/Scene/Manager/SceneManager.cpp` | Prefab編集確定後のPlay開始、SnapshotによるStop復元 |
| `Source/System/Debug/Debugger.*` | HierarchyとInspectorの制限、操作モードごとのGizmo確定 |

表のパスは`DirectXFrameworkVer2`プロジェクト内を基準にしている。

## 検証の実行

Visual Studio 2022でエンジンをDebug x64ビルドした後、リポジトリ直下で実行する。

```powershell
& tests/RunPrefabTests.ps1
& tests/RunEditorStateTests.ps1
& tests/RunComponentSerializationTests.ps1
```

Prefabテストは実際のエンジンObjectをリンクして、作成、UUID、同型Component、内部／外部／Runtime参照、Gizmo、Batch適用、Atomic失敗、構造変更拒否、Runtime破棄、Scene保存、Missing復旧、ApplyとPlayの同時要求、日本語パスを検証する。生成ファイルは`x64/PrefabTests/fixture`の実行ごとの専用領域へ保存する。
