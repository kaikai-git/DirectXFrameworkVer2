# UI Button実装資料

## 1. この実装でできること

現在のUIシステムでは、UIオブジェクトに次の3コンポーネントを持たせることで、画像をボタンとして操作できます。

```text
UI GameObject
├─ RectTransform  表示位置・大きさ・当たり判定範囲
├─ Image          画像の描画・状態に応じた色変更
└─ Button         入力判定・状態遷移・クリック通知
```

実装済みの操作は次のとおりです。

- マウスカーソルがButtonの範囲内にあるか判定する
- マウスオーバー中に画像の色を変える
- 左ボタンを押している間、画像の色を変える
- Button内で押し、Button内で離した場合だけクリックを成立させる
- 選択中のButtonをEnterキーまたはゲームパッドAで決定する
- Buttonの設定をJSONへ保存・読み込みする
- ImGuiのInspectorから状態とクリック回数を確認する

## 2. 関連ファイル

| ファイル | 役割 |
|---|---|
| `Source/System/Input/MouseDevice.h/.cpp` | マウス位置とボタン状態を取得する |
| `Source/System/Input/IPointerInput.h` | UIが利用するポインター情報の抽象インターフェース |
| `Source/System/Input/KeyboardMouseDevice.h/.cpp` | キーボードとマウスを1つの入力デバイスとして扱う |
| `Source/System/Input/InputSystem.h/.cpp` | 入力デバイスの更新とアクティブデバイスの切り替えを行う |
| `Source/System/Input/Mapping.h` | `MouseButton`、`Action::UIClick`などの入力定義を持つ |
| `Source/System/Input/InputAction.cpp` | マウス・キーボード・ゲームパッドをアクションへ割り当てる |
| `Source/System/Window/WindowManager.h/.cpp` | フォーカス中のエンジンウィンドウを取得する |
| `Source/Component/UI/RectTransform.h/.cpp` | UIの矩形を計算する |
| `Source/Component/UI/Image.h/.cpp` | UI画像を描画し、色を変更する |
| `Source/Component/UI/Button.h/.cpp` | Buttonの状態、入力判定、クリック通知を管理する |
| `Source/Component/ComponentFactory.cpp` | GUIとJSONからButtonを生成できるように登録する |

## 3. 入力処理の全体像

1フレームの入力処理は次の順番です。

```text
Game::Update()
  │
  └─ InputSystem::Update()
       │
       ├─ GamePadDevice::Update()
       │
       └─ KeyboardMouseDevice::Update()
            ├─ KeyboardDevice::Update()
            └─ MouseDevice::Update()
                 ├─ フォーカス中のWindowManagerを取得
                 ├─ マウス位置をクライアント座標へ変換
                 ├─ UI描画座標へ拡大縮小
                 └─ マウスボタン状態を更新

Scene::Update()
  └─ GameObject::Update()
       └─ Button::Update()
            ├─ RectTransformで範囲判定
            ├─ InputActionでクリックを確認
            ├─ ButtonStateを更新
            └─ Imageの色を更新
```

Game側はマウス固有の処理を呼びません。Game側が呼ぶのは共通の入力更新だけです。

```cpp
inputSystem.Update();
```

## 4. キーボードとマウスの統合

入力デバイスの種類は次の2つです。

```cpp
enum class DeviceType
{
    GamePad,
    KeyboardMouse
};
```

`KeyboardMouseDevice`が、内部に2つの入力実装を所有します。

```cpp
class KeyboardMouseDevice : public IInputDevice
{
private:
    KeyboardDevice mKeyboard;
    MouseDevice mMouse;
};
```

この構成により、キーボードからマウスへ持ち替えてもアクティブデバイスは変わりません。ゲームパッドを操作した場合だけ、`DeviceType::GamePad`へ切り替わります。

`KeyboardMouseDevice`は`IPointerInput`も実装しています。Buttonは具体的な`MouseDevice`を取得せず、次の抽象インターフェースから位置、描画範囲、フォーカス状態を取得します。

```cpp
const IPointerInput* pointer =
    InputSystem::GetCurrent()->GetPointerInput();
```

`InputSystem`は`DeviceType::KeyboardMouse`を検索して具体型へキャストしません。初期化時にポインター機能を`IPointerInput`として登録して保持します。

## 5. MouseDeviceの役割

### 5.1 対象ウィンドウの取得

`MouseDevice::Update()`は、`WindowManager::GetFocusedWindow()`からフォーカス中のエンジンウィンドウを取得します。

```cpp
WindowManager* focusedWindow = WindowManager::GetFocusedWindow();
```

Gameからウィンドウ情報を渡す必要はありません。また、ImGuiが生成した分離ウィンドウは`WindowManager`へ登録されていないため、ゲームUIの入力対象になりません。

### 5.2 マウス座標の変換

`GetCursorPos()`が返す値はスクリーン座標です。UIはウィンドウ左上を原点とした座標を使用するため、`ScreenToClient()`で変換します。

```cpp
POINT cursorPosition{};
GetCursorPos(&cursorPosition);
ScreenToClient(mWindowHandle, &cursorPosition);
```

クライアントサイズとRendererの描画サイズが異なる場合に備え、次の計算でUI座標へ補正します。

```cpp
uiX = clientX * viewportWidth / clientWidth;
uiY = clientY * viewportHeight / clientHeight;
```

これにより、ウィンドウサイズやDPIの影響で表示位置とクリック位置がずれる問題を抑えます。

### 5.3 ボタン状態

現在フレームと前フレームの状態を比較して、3種類の問い合わせに対応します。

| 関数 | 成立条件 |
|---|---|
| `IsPressed()` | 現在押されている |
| `IsTriggered()` | このフレームで押された |
| `IsReleased()` | このフレームで離された |

## 6. InputActionの割り当て

Button用入力は、マウスクリックと抽象的な決定操作を分離しています。

### Action::UIClick

```text
Action::UIClick
└─ マウス左ボタン
```

`Action::UIClick`は`ActionMap::Player`と`ActionMap::UI`の両アクションマップへ登録されています。そのため、通常ゲーム中のHUDとタイトル画面の両方でマウス操作できます。

### Action::Decide

```text
Action::Decide
├─ Enterキー
└─ ゲームパッドA
```

`Action::Decide`は`ActionMap::UI`アクションマップで有効です。タイトルシーンでは`ActionMap::UI`、通常のテストシーンでは`ActionMap::Player`へ切り替えています。

```cpp
InputAction::ChangeActionMap(ActionMap::UI);
InputAction::ChangeActionMap(ActionMap::Player);
```

ゲーム中にメニューを開く場合は、メニューを開いたタイミングで`ActionMap::UI`へ変更し、閉じたタイミングで`ActionMap::Player`へ戻します。

## 7. RectTransformの当たり判定

`ResolveRect()`は、位置、サイズ、Pivotから画面上の矩形を計算します。

```cpp
const UIRect rect = rectTransform->ResolveRect(
    viewportWidth,
    viewportHeight);
```

`UIRect::Contains()`が、マウス位置が矩形内にあるかを判定します。

```cpp
bool Contains(float x, float y) const
{
    return x >= left && x <= left + width &&
           y >= top  && y <= top + height;
}
```

判定範囲とImageの描画範囲は、同じ`RectTransform`から求められます。そのため、Imageを移動・拡大縮小するとButtonの反応範囲も一緒に変わります。

## 8. Buttonの状態

Buttonは4つの状態を持ちます。

```cpp
enum class ButtonState
{
    Normal,
    Hovered,
    Pressed,
    Disabled
};
```

```text
                    マウスが入る
       ┌─────────────────────────┐
       │                         ▼
    Normal                    Hovered
       ▲                         │
       │                         │ 左ボタンを押す
       │                         ▼
       └───────────────────── Pressed
          外へ出る／ボタンを離す

    Interactable = false → Disabled
```

状態に応じてImageへ次の色を設定します。

| 状態 | 初期色 |
|---|---|
| Normal | `(1.0, 1.0, 1.0, 1.0)` |
| Hovered | `(0.85, 0.85, 0.85, 1.0)` |
| Pressed | `(0.65, 0.65, 0.65, 1.0)` |
| Disabled | `(0.5, 0.5, 0.5, 0.5)` |

色はButtonのInspectorから変更できます。

## 9. クリック成立条件

クリックは、単にマウスボタンを離しただけでは成立しません。

```text
1. Buttonの範囲内で左ボタンを押す
2. mPressedInsideをtrueにする
3. Buttonの範囲内で左ボタンを離す
4. クリックリスナーを呼び出す
```

押した後にカーソルをButtonの外へ移動し、外側で離した場合はクリックになりません。

```cpp
const bool pointerClicked =
    pointerReleased &&
    mPressedInside &&
    isPointerInside;
```

## 10. 選択中Buttonの管理

EnterキーとゲームパッドAは、選択されているButtonだけが受け取ります。

```cpp
button->SetSelected(true);
```

Buttonをマウスで押した場合、そのButtonが自動的に選択されます。選択対象は`Button::sSelectedButton`で1つだけ保持するため、複数のButtonが同時に決定されません。

## 11. クリック処理の登録

ゲーム固有の処理は、`AddOnClickListener()`で登録します。

```cpp
Button* button = uiObject->GetComponent<Button>();

button->AddOnClickListener([]()
{
    SceneManager::GetInstance().RequestChangeScene(TITLE);
});
```

メンバー関数を呼ぶ場合は、必要なオブジェクトをラムダ式でキャプチャします。

```cpp
button->AddOnClickListener([this]()
{
    OpenOptionMenu();
});
```

`std::function`の内容はJSONへ保存できません。現在、クリック処理はC++から登録する仕様です。

## 12. GUIからButtonを追加する手順

1. UI空間のGameObjectを作成する
2. 同じGameObjectへ`Image`を追加する
3. 同じGameObjectへ`Button`を追加する
4. `RectTransform`で位置とサイズを調整する
5. `Image`で表示画像を選択する
6. Buttonの各状態色を調整する
7. シーンを保存する

UI空間のGameObjectには`RectTransform`が自動追加されます。`Button`は`ComponentFactory`へ登録されているため、Inspectorのコンポーネント追加欄から選択できます。

## 13. 現在の動作確認方法

`Json/TestScene.json`の`UITest`には、次のコンポーネントが設定されています。

```text
UITest
├─ RectTransform
├─ Image
└─ Button
```

実行後、GameViewへフォーカスを移して画面中央の画像を操作します。

1. カーソルを重ねるとHovered色になる
2. 左ボタンを押すとPressed色になる
3. 範囲内で離すとクリック回数が増える
4. InspectorのButton欄で`State`と`Click Count`を確認する
5. `Interactable`を外すとDisabled色になり、クリックできなくなる

## 14. JSONへ保存される情報

Buttonは次の情報を保存します。

```json
{
    "Type": "Button",
    "Interactable": true,
    "NormalColor": [1.0, 1.0, 1.0, 1.0],
    "HoveredColor": [0.85, 0.85, 0.85, 1.0],
    "PressedColor": [0.65, 0.65, 0.65, 1.0],
    "DisabledColor": [0.5, 0.5, 0.5, 0.5]
}
```

選択状態とクリック回数は実行中だけの情報なので保存しません。

## 15. 現在の制限と次の実装候補

現在は「Buttonをマウスで操作し、C++の処理を呼べる」ところまでの最小構成です。次の機能はまだありません。

- 上下左右入力によるButton間の選択移動
- 最初に選択するButtonの自動設定
- 重なったUIで最前面のButtonだけを反応させる処理
- InspectorからGameObjectと関数を選択するUnity形式のOnClick
- UI階層と親RectTransformを使ったレイアウト
- ButtonのTransition方式をColor、Sprite、Animationから選ぶ機能
- Navigation設定

次に実装する場合は、複数Buttonの選択と上下移動を管理する`UIEventSystem`相当のクラスが候補です。
