# プレハブ基盤（保存・生成） 解説資料

## 1. この資料の範囲

コミット `1f32069 プレファブの基盤作成` で追加した、プレハブの **保存** と **生成** の仕組みを説明する。

| 段階 | 内容 | 状態 |
|---|---|---|
| 下準備 | Awake削除、ロッカーの外部参照削除、プレイヤー検索のTag化 | 実装済み（付録参照） |
| **④-a** | **プレハブの保存・生成のコア処理（この資料）** | **実装済み** |
| ④-b | インスタンスの記録（PrefabInstance）と一括更新 | 未実装 |
| ④-c | エディタGUI（保存・生成・更新ボタン） | 未実装 |

現時点ではGUIが無いため、プレハブはコード（またはテスト）からのみ扱える。

## 2. 一言でいうと

**「GameObjectの階層をシーンと同じ形式のJSONに書き出し、読み込むときにUUIDだけを新しく振り直して複製する」** 仕組み。

```text
【保存】 シーン上の Locker 階層 ──BuildPrefabJson──▶ Json/Prefabs/Locker.prefab.json

【生成】 Locker.prefab.json ──InstantiatePrefabJson──▶ シーンに Locker の複製（UUIDは全部新品）
```

既存の `SaveGameObject` / `LoadGameObject` をそのまま使っているため、Component側にプレハブ用の処理は一切追加していない。

## 3. ファイルと関数の関係

```text
Source/Prefab/PrefabUtility.h/.cpp（namespace PrefabUtility）

  ファイル版（GUI・ゲームコードから呼ぶ）
  ├─ SavePrefab(root, name) ────────▶ BuildPrefabJson(root)  ──▶ ファイルへ書き出し
  ├─ InstantiatePrefab(name) ───────▶ ファイル読込 ──▶ InstantiatePrefabJson(json)
  └─ GetPrefabNames()                  Json/Prefabs/*.prefab.json の名前一覧

  JSON版（テストから直接呼ぶ）
  ├─ BuildPrefabJson(root)             階層 → プレハブJSON
  └─ InstantiatePrefabJson(json)       新UUIDの対応表を作る ──▶ InstantiateWithUuidMap

  内部の部品（④-b の一括更新でも再利用する）
  ├─ InstantiateWithUuidMap(json, 対応表)  UUIDを置き換えてシーンへ追加
  └─ ReplaceStringsInJson(json, 対応表)    JSON内の文字列を完全一致で置き換え

既存コードの変更
  ├─ GameObject::GenerateUUID()        static関数を公開（新UUIDを作るため）
  └─ Scene::LoadGameObjectFromJson()   シーン読込の「1オブジェクト分」を切り出し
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
シーンに置くときはこの値をそのまま使わず、必ず新しいUUIDへ置き換える。

## 5. 保存の流れ（BuildPrefabJson）

TestScene の `Locker` を保存する場合を例にする。

```text
Locker            (ac44be10)   ← ルート
├─ LockerBody     (2ca118f)
├─ LockerDoor     (ac49e3f9)   LockerBehaviour.LockerCamTObj = "1b53bcfa"
└─ LockerCameraPos(1b53bcfa)
```

### 手順1：階層を集める
`CollectHierarchy` がルートから `GetChildren()` を再帰的にたどり、**親→子の順（行きがけ順）** で並べる。
ルートが必ず配列の先頭になるので、生成時に「先頭＝ルート」と判断できる。

### 手順2：各オブジェクトを JSON にする
既存の `GameObject::SaveGameObject()` をそのまま呼ぶ。シーン保存と同じ内容になる。

### 手順3：外部参照を空にする（ClearExternalReferences）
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

### 手順4：ルートの親を外す
ルートの Transform（UIなら RectTransform）の `ParentUUID` を空にする。
どのシーンにもトップレベルのオブジェクトとして置けるようにするため。

> 注：現在は手順3の後に手順4を行っているため、ルートに親がいると「外部参照を削除: ParentUUID -> 親の名前」という警告が出る。
> 結果は正しい。④-b で順番を入れ替える予定。

## 6. 生成の流れ（InstantiatePrefabJson）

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

## 8. ファイル版の関数

| 関数 | 動作 |
|---|---|
| `SavePrefab(root, name)` | `Json/Prefabs/` が無ければ作り、`BuildPrefabJson` の結果を `std::setw(4)` で書き出す |
| `InstantiatePrefab(name)` | ファイルを読み、`InstantiatePrefabJson` を呼ぶ。JSONが壊れていれば `nullptr` |
| `GetPrefabNames()` | `*.prefab.json` の名前（拡張子なし）を昇順で返す |

名前は `IsValidName` で確認し、空・`.`・`..`・`\` `/` `:` を含むものは拒否する。
`Json/Prefabs` の外にファイルを書かせないため。

## 9. 既存コードへの変更

| 変更 | 内容 | 挙動への影響 |
|---|---|---|
| `GameObject::GenerateUUID()` | cpp 内の static 関数を public static として公開 | なし |
| `Scene::LoadGameObjectFromJson()` | `LoadSceneFromJson` のループ内にあった「Name・Layer・Space を判定して Instantiate → LoadGameObject」を関数に切り出し | なし（シーン読込も同じ関数を使う） |

Component / PropertyRegistry / GameObject のライフサイクルには変更を入れていない。

## 10. コードからの使い方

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
```

## 11. テスト（tests/PrefabTests.cpp）

ファイルを書かず、JSON 版の関数だけで確認する。
作業ディレクトリを `x64/PrefabTests/fixture` に移すため、既存のシーンファイルも読まない。

テスト専用の `PrefabProbe` Component（GameObject 参照 `Target` と float 値 `Value` を Property 登録）を使う。

| # | 確認内容 |
|---|---|
| 1 | 親＋子2つ（子Aの Target が子B）を保存し、2回生成する<br>・元3つ＋複製6つ＝9個の UUID がすべて異なる<br>・複製の子の親が、同じ複製のルートになっている<br>・複製の子Aの Target が、同じ複製の子Bを指す<br>・float 値も復元されている |
| 2 | 階層の外を Target にしていると、保存時にその参照が空になる |
| 3 | ルートに親がいても、保存したルートの ParentUUID は空になる |

実行方法（Debug x64 でビルドした後、リポジトリ直下で）：

```powershell
powershell -ExecutionPolicy Bypass -File tests/RunPrefabTests.ps1
```

## 12. 現時点の制限・注意点

| 項目 | 内容 |
|---|---|
| プレハブとのつながり | 生成した時点で切れる。プレハブを直しても置いたものは変わらない（④-b で対応予定） |
| GUI | まだ無い（④-c で対応予定） |
| 生成位置 | 保存したときと同じ位置に出る |
| 入れ子プレハブ | 非対応 |
| 日本語のプレハブ名 | ファイル名が文字化けする可能性がある。英数字を使う（④-c で入力を制限予定） |
| 保存時の警告 | ルートに親がいると ParentUUID についての警告が出る（結果は正しい。④-b で解消予定） |

## 13. 今後の予定

- **④-b**：生成したルートに `PrefabInstance` Component を付け、「どのプレハブから作ったか」と「LocalId ↔ シーンUUID」の対応を記録する。これを使って、シーン内の同じプレハブのインスタンスを丸ごと作り直す「一括更新」を実装する。更新してもルートの位置・親・名前と全オブジェクトの UUID は残る。
- **④-c**：インスペクタとヒエラルキーに「Save as Prefab」「Instantiate」「Revert This Instance」「Update All Instances In Scene」を追加する。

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
