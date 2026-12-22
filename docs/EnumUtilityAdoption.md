# enumの変換をEnumUtilityへそろえた記録

AGENTS.mdの命名規約では、enumの値の数は`EnumUtility::GetCount<T>()`で求め、全部の値を回すときは`EnumUtility::GetValues<T>()`を使うと決めている。
ソース全体を調べると、この決まりに沿わず、enumを番号として手で扱っている箇所が残っていたため、`EnumUtility`経由に置き換えた。
コミットはしていない（作業日：2026-12-11）。

---

## 1. EnumUtilityに追加した関数

| 関数 | 動作 | 使う場面 |
|---|---|---|
| `TryFromSavedValue<Enum>(long long savedValue)` | 番号が定義されている値なら、その値を返す。定義に無ければ空（`std::nullopt`）を返す | 定義に無い番号を不正なデータとして扱い、読み込み自体をやめたい場合 |
| `FromSavedValue<Enum>(int savedValue, Enum fallback)`（既存） | 定義に無い番号を、定義されている値の範囲の端へ丸める | 不正な番号でも読み込みを続けたい場合（Propertyの読み込みなど） |

* `TryFromSavedValue`は、番号を`int`ではなく`long long`で比べる。JSONの大きな整数が`int`へ切り詰められ、たまたま定義済みの番号と一致してしまうのを防ぐため。
* `FromSavedValue`の中で番号を探す部分は、`TryFromSavedValue`を呼ぶ形にまとめた。

---

## 2. 置き換えた箇所

### 2.1 保存データの番号の確認

保存データの番号を確かめずに`static_cast`していた箇所。定義に無い番号が入っていると、そのまま不正な値になっていた。

| ファイル | 対象 | 変更後 |
|---|---|---|
| `Source/System/Animation/HumanoidRig.cpp`（`Load`） | `.rig.json`の役割番号（`HumanBone`） | `TryFromSavedValue`で判定し、定義に無い番号なら読み込みを中止する |
| `Source/GameObject/Base/GameObject.cpp`（`LoadGameObject`） | `Layer`、`Tag` | `FromSavedValue`で範囲の端へ丸める |
| `Source/System/Sound/SoundDataBase.cpp`（読み込み） | `SoundEventType` | `FromSavedValue`で範囲の端へ丸める。値が1つも定義されていない場合は、読み込み前の値を残す |

* `HumanoidRig::Load`は、上限を`Bone::RightLittleDistal`と手で書いて範囲を確かめていた。`HumanBone`に役割を足すたびにこの行も直す必要があり、直し忘れると新しい役割を書いた`.rig.json`が読めなくなるため、定義に含まれるかどうかで判定する形に変えた。
* ボーンマッピングは不正な行が1つでもあれば読み込み自体をやめる作りなので、端へ丸める`FromSavedValue`ではなく`TryFromSavedValue`を使う。
* `Layer`は`uint8_t`のため、以前は例えば300が44に切り詰められていた。

### 2.2 値の数の手書き

| ファイル | 変更前 | 変更後 |
|---|---|---|
| `Source/System/Input/MouseDevice.h` | `bool mButtonStates[3]`、`bool mPreviousButtonStates[3]` | 要素数を`EnumUtility::GetCount<MouseButton>()`から求める |
| `Source/System/Input/MouseDevice.cpp` | `constexpr int MouseButtonCount = 3;` | `EnumUtility::GetCount<MouseButton>()`から求める |

`MouseButton`に値を足したとき、配列の大きさと値の数がずれないようにするため。
ボタンの状態を読むループも`GetValues<MouseButton>()`で回す形にした。

### 2.3 全部の値を回すループ

`0`〜`GetCount`の番号を`static_cast`して全部の値を回していたループを、`GetValues`で値を直接回す形にした。
どれも値が0から連続していることに頼っていた。配列の大きさは`GetCount`から作っているため、今は不具合が無く、書き方をそろえるための変更である。

| ファイル | 箇所 | 回しているenum |
|---|---|---|
| `Source/System/Debug/Debugger.cpp` | デバッグ表示のカテゴリの表 | `DebugDrawCategory` |
| `Source/System/Sound/SoundManager.cpp` | `StopAllBGM`、`SwitchBGM`、`FadeOutAllBGM`、`Update` | `BGMLabel` |
| `Source/System/Sound/XAudio2Backend.cpp` | SEの初期化、`Update` | `SELabel` |
| `Source/System/Sound/SoundDataBase.cpp` | GUIの一覧、保存 | `SELabel` |

* 配列を引く箇所は、`static_cast<std::size_t>(label)`で値から番号を求めている。
* `Debugger.cpp`の`ImGui::PushID`は、ループの番号の代わりにenumの値（`static_cast<int>(category)`）を使う。

---

## 3. 置き換えなかった箇所

| ファイル | 内容 | 置き換えなかった理由 |
|---|---|---|
| `Source/Component/Common/SkeletalMeshRenderer.cpp` | `RigBodyRoleLabels`（体の役割15個の日本語の表示名の表） | 規約どおり表をやめると、ボーンマッピングの編集欄で「腰」「左前腕」などが`Hips`や`LeftLowerArm`のような識別子の表示に変わる。見た目が変わるため、置き換えるかどうかは別に決める |
| `Source/System/Input/MouseDevice.cpp` | `GetVirtualKey`の`switch` | 表示名ではなく、`MouseButton`からWindowsの仮想キーコードへの対応表のため |

名前を手書きした`switch`、選択肢の文字列の配列、値の数を表す定数のうち、enumに関わるものはほかに見つからなかった。

---

## 4. 確認結果

* Debug x64のビルド：警告・エラー無し
* テスト（`tests/Run〇〇Tests.ps1`）

| テスト | 結果 |
|---|---|
| HumanoidRig | 通過（1回目はLNK1104の一時的なロックでリンクできず、流し直して通過） |
| BGMFader | 通過 |
| ComponentSerialization | 通過 |
| SceneLoader | 通過 |
| Prefab | 通過 |
| DiscoverySound | 通過 |
| GameBGM | 失敗（「Game BGM must play at half volume」）。以前から失敗しているテスト。手前のSEをすべて読み込む初期化（書き換えたループ）は通っている |

* マウスの入力を直接確かめるテストは無く、実際の画面でのクリックの反応はまだ確かめていない。
