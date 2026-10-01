# プレハブ基盤（保存・生成・インスタンス更新）解説資料

## 1. この資料の範囲

コミット `1f32069 プレファブの基盤作成` で追加した保存・生成の仕組みと、④-b で追加したインスタンスの記録・更新を説明する。

| 段階 | 内容 | 状態 |
|---|---|---|
| 下準備 | Awake削除、ロッカーの外部参照削除、プレイヤー検索のTag化 | 実装済み（付録参照） |
| ④-a | プレハブの保存・生成のコア処理 | 実装済み |
| **④-b** | **インスタンスの記録（PrefabInstance）と一括更新** | **実装済み** |
| ④-c | エディタGUI（保存・生成・更新ボタン） | 実装済み |

Edit モードではヒエラルキーとインスペクタから保存・生成・更新できる。Play / Pause 中はプレハブ操作を無効にする。

## 2. 一言でいうと

**「GameObjectの階層をシーンと同じ形式のJSONに保存し、インスタンスごとの UUID 対応表を使って生成・更新する」** 仕組み。

```text
【保存】 シーン上の Locker 階層 ──SavePrefab──▶ Json/Prefabs/Locker.prefab.json
                                    └─ 保存元のルートもインスタンスとして記録

【生成】 Locker.prefab.json ──InstantiatePrefab──▶ シーンに Locker の複製と対応表

【更新】 Locker.prefab.json ──UpdateAllInstances──▶ 同じプレハブのインスタンスを再生成
```

各オブジェクトの保存・読込には既存の `SaveGameObject` / `LoadGameObject` を使う。インスタンスの名前と UUID 対応表だけを、ルートの `PrefabInstance` Component に保存する。

## 3. ファイルと関数の関係

```text
Source/Prefab/PrefabUtility.h/.cpp（namespace PrefabUtility）

  ファイル版（GUI・ゲームコードから呼ぶ）
  ├─ SavePrefab(root, name) ────────▶ BuildPrefabJson(root) → ファイルへ書き出し → LinkToPrefab
  ├─ InstantiatePrefab(name) ───────▶ ファイル読込 → InstantiatePrefabJson(json, name)
  ├─ UpdateInstance(root) ──────────▶ 記録されたプレハブ名のファイルを読んで更新
  ├─ UpdateAllInstances(name) ──────▶ ファイルを読んで同名のインスタンスをすべて更新
  ├─ GetPrefabNames()                  Json/Prefabs/*.prefab.json の名前一覧
  ├─ PrefabFileExists(name)            保存ファイルの有無を確認
  ├─ CanSaveAsPrefab(root)              入れ子にならず保存できるかを確認
  ├─ IsValidPrefabName(name)            プレハブ名に使える文字かを確認
  ├─ UnlinkFromPrefab(root)             ルートの紐付けを解除
  └─ DeletePrefab(name)                ファイルを削除し、シーン内の紐付けを解除

  コア関数（テストから直接呼ぶ）
  ├─ BuildPrefabJson(root)             階層 → プレハブJSON（既存のLocalIdを維持）
  ├─ InstantiatePrefabJson(json, name) 新UUIDの対応表を作る → InstantiateWithUuidMap
  ├─ LinkToPrefab(root, name)          保存元をインスタンスとして記録
  ├─ UpdateInstanceFromJson(root, json) 指定したインスタンスを更新
  └─ UpdateAllInstancesFromJson(name, json) 同名のインスタンスをすべて更新

  補助関数
  ├─ InstantiateWithUuidMap(json, 対応表, name) UUIDを置き換えてシーンへ追加・記録
  ├─ ReplaceStringsInJson(json, 対応表)       JSON内の文字列を完全一致で置き換え
  ├─ FindInstances(name)                     同名のインスタンスのルートを列挙
  └─ FindInstanceRoot(object)                自分・祖先からインスタンスのルートを探す

Source/Prefab/PrefabInstance.h/.cpp（Component）
  └─ ルートにプレハブ名と LocalId → シーンUUID の対応表を保存

Source/System/Debug/PrefabEditorPanel.h/.cpp（GUI）
  ├─ DrawPrefabList(selectedObject)     一覧の読込・生成・削除を表示
  └─ DrawInspector(selectedObject)     保存・復元・一括更新・紐付け解除を表示
```

| クラス | 役割 |
|---|---|
| `PrefabUtility` | ImGuiに依存しない保存・生成・更新・削除処理 |
| `PrefabInstance` | インスタンスの記録 |
| `PrefabEditorPanel` | プレハブの一覧・ボタン・確認画面・メッセージ |
| `Debugger` | 画面全体をまとめ、`PrefabEditorPanel`を呼び出す |

既存コードの変更

```text
  ├─ GameObject::GenerateUUID()        static関数を公開（新UUIDを作るため）
  ├─ Scene::LoadGameObjectFromJson()   シーン読込の「1オブジェクト分」を切り出し
  ├─ GameObject::Destroy()            子孫も含めて破棄予定にし、シーンから一括解放
  └─ ComponentFactory::RegisterComponents()  PrefabInstanceを登録
```

## 4. 保存形式

保存先は `DirectXFrameworkVer2/Json/Prefabs/<名前>.prefab.json`。
中身は **シーンJSONと同じ形式** で、`Objects` 配列の **先頭がルート**。

```json
{
    "Objects": [
        { "Name": "Locker",          "Uuid": "ac44be10-...", "Components": [ ... ] },
        { "Name": "LockerBody",      "Uuid": "2ca118f-...",  "Components": [ ... ] },
        { "Name": "LockerDoor",      "Uuid": "ac49e3f9-...", "Components": [ ... ] },
        { "Name": "LockerCameraPos", "Uuid": "1b53bcfa-...", "Components": [ ... ] }
    ]
}
```

ファイル内の各 `"Uuid"` は、プレハブの中でオブジェクトを見分けるための ID（**LocalId**）として扱う。
新規生成時はこの値をそのまま使わず、新しいシーンUUIDへ置き換える。更新時は条件に応じて既存のシーンUUIDを再利用する。

インスタンスのルートには `PrefabInstance` Component を1つ付け、シーンJSONに次の情報を保存する。プレハブファイルの `Components` には `PrefabInstance` を入れない。

```json
{
    "Type": "PrefabInstance",
    "PrefabName": "Locker",
    "Objects": [
        { "LocalId": "ac44be10-...", "Uuid": "7f01aa2c-..." },
        { "LocalId": "2ca118f-...", "Uuid": "3b9e0d71-..." }
    ]
}
```

この対応表があるため、シーン保存・読込や Play / Stop の復元後も、どのオブジェクトがプレハブ内のどの LocalId に対応するか分かる。プレハブ名が空の `PrefabInstance` を手で追加しても、ゲーム中に特別な処理は起きない。

## 5. 保存の流れ（BuildPrefabJson）

TestScene の `Locker` を保存する場合を例にする。

```text
Locker            (ac44be10)   ← ルート
├─ LockerBody     (2ca118f)
├─ LockerDoor     (ac49e3f9)   LockerBehaviour.LockerCamTObj = "1b53bcfa"
└─ LockerCameraPos(1b53bcfa)
```

### 手順1：入れ子チェック

root の祖先、または root 以外の子孫に `PrefabInstance` があれば、入れ子プレハブとなるため保存を中止する。警告を出して null の JSON を返し、ファイル版の `SavePrefab` は `false` を返す。

### 手順2：階層を集める
`CollectHierarchy` がルートから `GetChildren()` を再帰的にたどり、**親→子の順（行きがけ順）** で並べる。
ルートが必ず配列の先頭になるので、生成時に「先頭＝ルート」と判断できる。

### 手順3：各オブジェクトを JSON にする
既存の `GameObject::SaveGameObject()` をそのまま呼ぶ。シーン保存と同じ内容になる。

### 手順4：PrefabInstance を除く

保存した各オブジェクトの JSON から `"Type": "PrefabInstance"` の Component を取り除く。プレハブはインスタンスの記録を持たず、生成または保存元との紐付け時に新しい記録を作るため。

### 手順5：ルートの親を外す

ルートの Transform（UIなら RectTransform）の `ParentUUID` を空にする。どのシーンにもトップレベルのオブジェクトとして置けるようにするため。外部参照の検査より先に空にするので、保存元の親について不要な警告も出ない。

### 手順6：外部参照を空にする（ClearExternalReferences）
JSON 全体の文字列をたどり、次の **両方** に当てはまるものを空文字 `""` にする。

1. シーン上に存在するオブジェクトの UUID である（`Scene::FindGameObjectByUUID` で見つかる）
2. 今回保存する階層の UUID ではない

**理由**：階層の外を指す UUID は、プレハブを別の場所・別のシーンに置いたとき意味を持たないため。
消した場合はキー名と参照先の名前が警告として出力される。

```text
PrefabUtility: 外部参照を削除: Target -> Outside
```

この判定は「JSONの文字列を見るだけ」で行うため、どの Component が参照を持っていても（Property登録でも独自保存でも）同じように扱える。

ロッカーの場合、`LockerCamTObj`（→LockerCameraPos）は階層の内側なので **残る**。

### 手順7：LocalId に戻す

ルートに `PrefabInstance` があれば、保存済みの対応表を逆引きした「シーンUUID → LocalId」の表を作り、`ReplaceStringsInJson` で JSON 内の文字列を置き換える。対応表に無い、後から追加された子などは、今のシーンUUIDをそのまま新しい LocalId にする。

これにより、**インスタンスからプレハブを上書き保存しても既存オブジェクトの LocalId が変わらない**。別のインスタンスの対応表にも同じ LocalId が残るため、一括更新でその UUID を引き継げる。

外部参照の削除を必ず先に行う。LocalId が元のオブジェクトのシーンUUIDと同じ場合、先に変換すると内部参照を外部参照と誤判定して消すおそれがある。

ファイル版の `SavePrefab` は書き出しに成功した後で `LinkToPrefab` を呼ぶ。最初に保存した元の階層もインスタンスとして記録され、一括更新の対象になる。JSON 版を直接使う場合は、必要に応じて `LinkToPrefab(root, name)` を呼ぶ。

## 6. 生成の流れ（InstantiatePrefabJson）

`InstantiatePrefabJson(json, prefabName)` は新しい対応表を作り、`InstantiateWithUuidMap(json, 対応表, prefabName)` に渡す。ファイル版の `InstantiatePrefab(name)` は、そのファイル名を `prefabName` として渡す。

### 手順1：新しいUUIDの対応表を作る
ファイル内の各 LocalId に `GameObject::GenerateUUID()` で新しい UUID を割り当てる。

| LocalId（ファイル内） | 新しいUUID（シーン） |
|---|---|
| ac44be10（Locker） | 7f01aa2c |
| 2ca118f（LockerBody） | 3b9e0d71 |
| ac49e3f9（LockerDoor） | e5c4128a |
| 1b53bcfa（LockerCameraPos） | 90d7f3b6 |

### 手順2：事前チェック（InstantiateWithUuidMap）
生成を始める前に、全オブジェクトについて次を確認する。1つでも不正なら **何も生成せず** `nullptr` を返す。

- `Uuid` / `Name` / `Components` があり、型が正しい
- LocalId が空でなく、重複していない
- 対応表にそのLocalIdの行き先がある
- 各 Component に `Type` がある

**理由**：途中まで生成してから失敗すると、中途半端なオブジェクトがシーンに残ってしまうため。

### 手順3：JSON内の文字列をまとめて置き換える（ReplaceStringsInJson）
JSON 全体をたどり、対応表の左側と **完全一致** する文字列をすべて右側に置き換える。

```text
置き換え前                                  置き換え後
"Uuid": "ac49e3f9"                    →   "Uuid": "e5c4128a"
"ParentUUID": "ac44be10"              →   "ParentUUID": "7f01aa2c"
"LockerCamTObj": "1b53bcfa"           →   "LockerCamTObj": "90d7f3b6"
```

オブジェクト自身の UUID、親の UUID、内部参照がこれだけで一緒に付け替わる。
UUID はランダムな一意の値なので、名前などの関係ない文字列を誤って置き換えることはない。

その結果、**複製したロッカーは「自分の」LockerCameraPos を指す**（元のロッカーや別の複製のものを指さない）。

### 手順4：シーンに追加する
各オブジェクトを `Scene::LoadGameObjectFromJson` で追加し、先頭（ルート）を返す。

新規生成ではルート名をプレハブ名にする。保存元のオブジェクト名とは別に、シーン上でどのプレハブから作られたかを分かりやすくするためである。既存インスタンスの更新では、各ルートの現在の名前を保持する。

生成したルートには `PrefabInstance` を付け、プレハブ名と LocalId → 新しいシーンUUID の対応表を記録する。これにより後から同じプレハブのインスタンスを探し、既存 UUID を保って更新できる。

## 7. 親子関係が復元されるタイミング

生成した直後は、まだ親子関係はつながっていない。

```text
InstantiatePrefabJson
  └─ LoadGameObjectFromJson → GameObject::Instantiate → Scene の保留リストへ追加
                                                         （この時点では ParentUUID の文字列だけ持っている）
次のフレームの Scene::UpdateEditor / UpdateRuntime
  └─ StartEditor / StartRuntime
      └─ 保留リストのオブジェクトを全部シーンへ移す
      └─ Transform::StartEditor / StartRuntime → ResolveParent()
           └─ ParentUUID から親を探して SetParent
```

先に全オブジェクトをシーンへ移してから親を探すため、JSON 内の並び順に関係なく親子関係が復元される。
テストでも生成後に `scene->UpdateEditor(0.0f)` を1回呼んでから確認している。

## 8. インスタンスの更新

### 探し方

`FindInstances(prefabName)` は、シーン上の破棄予定でないオブジェクトを調べ、`PrefabInstance` に記録された名前が一致するルートを返す。`FindInstanceRoot(object)` は自分から親へたどり、最初の `PrefabInstance` を持つオブジェクトを返す。子を選んだ場合にもルートへ移れるようにするための関数で、GUI の Select Prefab Root から移動できる。

### 反映方式と残す値

`UpdateInstanceFromJson(instanceRoot, prefabJson)` は **Edit モードでのみ** 更新する。Play 中、またはルートに `PrefabInstance` が無い場合は何もせず `nullptr` を返す。

更新は既存の階層を丸ごと破棄し、プレハブ JSON から再生成する方式で、インスタンスごとの差分（Override）は管理しない。

ただし、root 以外の子孫に `PrefabInstance` があれば、何も破棄せず更新を中止する。入れ子のインスタンスは更新元のプレハブに含まれず、破棄すると再生成できないため。コンソールへ対象の子の名前を出し、`nullptr` を返す。

| 更新後も残すもの | プレハブの内容へ戻すもの |
|---|---|
| ルートの Transform の位置・回転・親、ルートの RectTransform 全体、ルートの Name と Active、対応する全オブジェクトの UUID | ルートの Transform の Scale、その他の Component、子の構成と値、各子の Name・Active・Transform など |

インスタンス側で手で追加した子は更新時に破棄される。子をプレハブへ追加したい場合は、その子を含むインスタンスから上書き保存する。

### 更新の順序

1. **破棄する前に**、階層全体、ルートの Transform / RectTransform の Component JSON、Name、Active、PrefabName、LocalId → シーンUUID の対応表を取得する。`Destroy` は親子関係や Transform の値を書き換えるため、後では元の配置を正確に取り出せない。
2. 新しいプレハブの LocalId ごとに、使うシーンUUIDを決める。旧対応表の UUID が現在もこのインスタンスの階層内にあるか、シーン上に存在しなければ、その UUID を再利用する。外へ移動したオブジェクトが同じ UUID を使っている場合や、新しい LocalId の場合は UUID を新規発行する。外部参照を保ちつつ、シーンに同じ UUID の生存オブジェクトを二つ作らないため。
3. 旧階層を**子から先に** `Destroy` する。行きがけ順の逆順なら、各オブジェクトを破棄するとき子が残っておらず、親子の付け替えやワールド座標への変換を避けられる。対応表に無い、手で追加した子を消すときは名前を警告に出す。
4. プレハブ JSON のルートに、退避した Transform / RectTransform の Component JSON、Name、Active を戻す。Transform の場合は位置・回転・ParentUUIDをインスタンスから保ち、Scaleだけプレハブの値を適用する。RectTransformは全体をインスタンスの値にする。
5. `InstantiateWithUuidMap` で新しい対応表を適用して再生成し、新しいルートを返す。新しいルートの `PrefabInstance` も更新した対応表を持つ。

旧オブジェクトは破棄予定、新オブジェクトは追加保留のため、同じフレームだけ同じ UUID が一時的に共存する。`Scene::FindGameObjectByUUID` は破棄予定を無視する。新オブジェクトの親子関係は次の `StartEditor` で追加後に解決されるので、この期間に旧階層へ結び付くことはない。

`UpdateAllInstancesFromJson(prefabName, prefabJson)` は `FindInstances` で見つけたルートをそれぞれ更新し、新しいルートの一覧を返す。ファイル版の `UpdateInstance` と `UpdateAllInstances` は、保存したプレハブ名からファイルを読み、この JSON 版を呼ぶ。

## 9. ファイル版の関数

| 関数 | 動作 |
|---|---|
| `SavePrefab(root, name)` | `Json/Prefabs/` が無ければ作り、`BuildPrefabJson` の結果を `std::setw(4)` で書き出す。成功したら `LinkToPrefab` で保存元を紐付ける |
| `InstantiatePrefab(name)` | ファイルを読み、`InstantiatePrefabJson(json, name)` を呼ぶ。JSONが壊れていれば `nullptr` |
| `UpdateInstance(root)` | ルートの `PrefabInstance` にある名前のファイルを読み、このインスタンスを更新する |
| `UpdateAllInstances(name)` | 指定した名前のファイルを読み、シーン内の同名インスタンスをすべて更新する |
| `GetPrefabNames()` | `*.prefab.json` の名前（拡張子なし）を昇順で返す |
| `PrefabFileExists(name)` | 名前が有効で、通常ファイルとして保存されているかを返す |
| `CanSaveAsPrefab(root)` | 祖先または子孫に別のインスタンスが含まれず、プレハブとして保存できる場合に `true` |
| `IsValidPrefabName(name)` | 1文字以上の半角英数字・`_`・`-` だけで構成される名前を `true` とする |
| `UnlinkFromPrefab(root)` | ルートの `PrefabInstance` だけを外し、オブジェクトと子孫を残す |
| `DeletePrefab(name)` | Edit中にファイルを削除し、成功時は現在のシーンの同名インスタンスの紐付けを外す |

名前は `IsValidPrefabName` で確認し、1文字以上の半角英数字・`_`・`-` だけを許可する。
`Json/Prefabs` の外への書き込みと、Windowsのファイル名の文字化けを防ぐため。

## 10. 既存コードへの変更

| 変更 | 内容 | 挙動への影響 |
|---|---|---|
| `GameObject::GenerateUUID()` | cpp 内の static 関数を public static として公開 | なし |
| `Scene::LoadGameObjectFromJson()` | `LoadSceneFromJson` のループ内にあった「Name・Layer・Space を判定して Instantiate → LoadGameObject」を関数に切り出し | なし（シーン読込も同じ関数を使う） |
| `GameObject::Destroy()` | 子の配列をコピーし、子孫を先に破棄予定にしてから自身を破棄予定にする | 親の削除で階層全体を削除し、子をトップレベルに残さない |
| `ComponentFactory::RegisterComponents()` | `PrefabInstance` を登録する | シーン読込時にルートの対応表を復元できる |

Component 基底 / PropertyRegistry / GameObject のライフサイクルには変更を入れていない。

## 11. コードからの使い方

```cpp
#include "Prefab/PrefabUtility.h"

// 保存：選んだオブジェクトを子ごと Json/Prefabs/Locker.prefab.json に書き出す
PrefabUtility::SavePrefab(lockerObject, "Locker");

// 生成：シーンに複製を追加し、ルートを受け取る（Play中でも呼べる）
if (GameObject* locker = PrefabUtility::InstantiatePrefab("Locker"))
{
    // 生成位置は保存したときと同じなので、必要なら動かす
    locker->GetTransform()->SetLocalPosition(spawnPosition);
}

// 生成をScene::UpdateEditorで反映した後、Editモードで同名のインスタンスを更新する
PrefabUtility::UpdateAllInstances("Locker");

// 選んだ子からインスタンスのルートを探し、その1つだけ更新する
if (GameObject* root = PrefabUtility::FindInstanceRoot(selectedObject))
{
    PrefabUtility::UpdateInstance(root);
}
```

インスタンスの変更をプレハブに反映するときは、そのルートを `SavePrefab(root, "Locker")` に渡して上書き保存する。その後 `UpdateAllInstances("Locker")` を呼べば、ほかのインスタンスにも反映できる。

## 12. テスト（tests/PrefabTests.cpp）

ファイルを書かず、JSON 版の関数と `LinkToPrefab` で確認する。
作業ディレクトリを `x64/PrefabTests/fixture` に移すため、既存のシーンファイルも読まない。

テスト専用の `PrefabProbe` Component（GameObject 参照 `Target` と float 値 `Value` を Property 登録）を使う。

| # | 確認内容 |
|---|---|
| ④-a | 親＋子2つの保存と2回生成、9個の UUID の一意性、親子関係・内部参照・float 値の復元、外部参照の削除、ルートの ParentUUID の消去 |
| ④-b: 紐付け | 元のルートに `PrefabInstance` が付き、LocalId とシーンUUID の対応が記録される |
| ④-b: プレハブから反映 | 元の子の値を変えて全インスタンスを更新すると、3つの値がそろい、各 UUID・ルート位置・インスタンス内参照が保たれる |
| ④-b: インスタンスから反映 | 複製側から上書き保存しても LocalId の集合が変わらず、その値を元と別の複製へ反映できる |
| ④-b: 外部からの参照 | シーン側の別オブジェクトが子を参照していても、更新後の同じ UUID の子へ解決される |
| ④-b: 子の増減 | 手で追加した子は更新で消え、追加した子を保存元に含めれば他のインスタンスにも生成される |
| ④-b: 制限と安全性 | 入れ子の保存を拒否し、Play 中の更新を止める。子と孫を持つ親を Destroy すると階層全体がシーンから削除され、2回呼んでも安全。ルートの ParentUUID について不要な警告を出さない |
| ④-c: 事前修正 | 子孫に別インスタンスがある場合の更新を拒否し、両方の階層を維持する。日本語名による保存は書き込み前に拒否する |

実行方法（Debug x64 でビルドした後、リポジトリ直下で）：

```powershell
powershell -ExecutionPolicy Bypass -File tests/RunPrefabTests.ps1
```

## 13. 現時点の制限・注意点

| 項目 | 内容 |
|---|---|
| 更新方式 | 丸ごと置き換え。個別の Override は残らず、インスタンスに手で追加した子も消える |
| UUID の維持 | 既存の LocalId に対応し、UUID の再利用が安全なオブジェクトだけ維持する。新しい子や、階層外へ移動されたオブジェクトの UUID は新しくなる |
| 更新できるモード | `UpdateInstanceFromJson` は Edit モードのみ。Play 中の更新は行わない |
| GUI | Edit中のみ保存・生成・復元・一括更新が可能。Play / Pause中は無効 |
| 生成位置 | 保存したときと同じ位置に出る |
| 入れ子プレハブ | 非対応。祖先または root 以外の子孫に `PrefabInstance` があれば保存を拒否する。子孫にインスタンスがあるルートの更新も、破棄前に拒否する |
| プレハブ名 | 半角英数字・`_`・`-`のみ。日本語や空白を含む名前は保存前に拒否する |
| 保存時の警告 | 外部参照を削除したときは警告を出す。ルートの親は先に ParentUUID を空にするため、警告の対象にならない |

## 14. 今後の予定

| 項目 | 状態 |
|---|---|
| ④-c：保存・生成・復元・一括更新GUI | 実装済み |
| 個別Override・入れ子プレハブ対応 | 今回の対象外。引き続き非対応 |

## 15. エディタでの使い方

1. **保存**：Edit モードで TestScene の `Locker`（`LockerDoor` の親）を選び、Inspector 下部の `Prefab Name` を `Locker` にして `Save as Prefab` を押す。成功すると `Json/Prefabs/Locker.prefab.json` ができ、保存元にも `Prefab: Locker` が表示される。名前の初期値は所属プレハブ名、未所属ならオブジェクト名。選択が変わるまで入力を維持する。
2. **生成・削除**：Hierarchy の `Save GameObject` 付近で `Prefabs` を初めて開くと、一覧が自動で読み込まれる。`Refresh` で再取得でき、名前の横の `Instantiate` で生成する。生成したルートはプレハブ名になり選択されるので、ギズモで位置を変える。`Delete` を押すと確認が出て、ファイルを削除し、シーン内の同名インスタンスはオブジェクトを残したまま紐付けだけを外す。一覧はRefreshと保存・削除成功時に更新する。
3. **子の変更を保存**：`LockerDoor` の Open Angle などを編集する。子に表示される `Select Prefab Root` からルートへ戻り、同じ名前で保存する。既存名なら「上書きすると、このオブジェクトの内容がプレハブ全体に反映されます。」を確認して `Confirm` を押す。`Cancel` で中止できる。
4. **全体へ反映**：`Update All Instances In Scene (N)` を押して確認する。保存元を含めて同名のインスタンスを更新する。ルートの位置・回転・親は保ち、Scaleと子の値・構成は保存内容に戻る。複製側を保存元にしても同様。更新後も同じUUIDのルートを選択する。
5. **1つだけ戻す**：個別に変更したインスタンスのルートで `Revert This Instance` を押して確認する。プレハブファイルの内容へ戻し、新しいルートを選択する。
6. **シーンへ記録**：`Save GameObject` で保存すると、プレハブ名とUUID対応表もシーンに保存される。シーンの再読込や Play / Stop の復元後もインスタンスとして扱える。
7. **ファイルが無いインスタンス**：選択時にファイルが見つからない場合は `Prefab: <名前>（ファイルがありません）` と表示する。`Revert This Instance` と一括更新は使えず、`Unlink` でオブジェクトを残したまま紐付けを外せる。

結果は操作欄に表示する。不正な名前・入れ子の保存・書き込み失敗は理由を表示し、更新失敗の詳細はコンソールで確認する。一括更新で一部だけ成功した場合は「N 個中 M 個を更新しました（詳細はコンソール）」と表示する。子孫に別インスタンスがあるルートは更新を拒否するが、独立して更新できる他のルートの処理は続ける。

`Door` も同じ手順で保存・複製・更新できる。Play / Pause 中は保存・生成・更新・削除・紐付け解除を無効にする。ファイルの有無は選択変更、保存、削除時に更新し、毎フレームは調べない。Prefabs一覧は初めて開いた時に一度読み込み、その後は `Refresh` で再取得する。日本語表示には Windows のメイリオを利用する。

## 付録：プレハブの下準備として行った変更

| コミット | 変更 | プレハブとの関係 |
|---|---|---|
| `3fd1d38` | 未使用の `Awake` を削除 | ライフサイクルが「LoadComponent → StartEditor / StartRuntime」だけになり、生成時の初期化順が単純になった |
| `6501682` / `241eb84` | ロッカーが保存していたプレイヤーカメラの参照（`PlayerCamObj`）を削除し、調べたプレイヤー（interactor）から取得するように変更 | 階層の外を指す参照が無くなり、ロッカーをそのままプレハブにできるようになった |
| `ee85feb` | ロッカーの `LockerCamTObj` の読み書きを Property 登録に一本化 | 参照の保存方法の整理 |
| `3902d3e` | `Scene::FindGameObjectWithTag` を追加し、名前（"Player" / "Camera0" など）による検索を Tag と親子関係による検索に置き換え | 複製してオブジェクト名が変わっても、プレイヤーやカメラを見つけられるようにした |

### 参照の考え方（全段階共通のルール）

| 参照の種類 | 例 | 扱い |
|---|---|---|
| プレハブの内側を指す | ロッカー → LockerCameraPos | 保存する。生成時に UUID を付け替える |
| プレハブの外側を指す | シーン上の特定オブジェクト | 保存時に空にする |
| 実行時に決まるもの | ロッカー → プレイヤーのカメラ | 保存しない。interactor や Tag 検索で取得する |
