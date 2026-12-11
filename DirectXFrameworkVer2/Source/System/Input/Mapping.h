#pragma once
#include <cstddef>
#include <vector>
#include <unordered_map>
#include <variant>

enum class GamePadButton : unsigned short
{
    A = 0x1000,
    B = 0x2000,
    X = 0x4000,
    Y = 0x8000,

    Up = 0x0001,
    Down = 0x0002,
    LeftButton = 0x0004,
    RightButton = 0x0008,

    Start = 0x0010,
    Back = 0x0020,

    LeftThumb = 0x0040, // 左スティック押し込み
    RightThumb = 0x0080, // 右スティック押し込み

    LeftShoulder = 0x0100, // LB
    RightShoulder = 0x0200, // RB
};


enum class MouseButton : unsigned char
{
    Left,
    Right,
    Middle
};

enum class MouseAxis : unsigned char
{
	Wheel,
	MoveX,
	MoveY
};




enum class KeyCode : int
{
    Num0 = 0x30,
    Num1 = 0x31,
    Num2 = 0x32,
    Num3 = 0x33,
    Num4 = 0x34,
    Num5 = 0x35,
    Num6 = 0x36,
    Num7 = 0x37,
    Num8 = 0x38,
    Num9 = 0x39,

    A = 0x41,
    B = 0x42,
    C = 0x43,
    D = 0x44,
    E = 0x45,
    F = 0x46,
    G = 0x47,
    H = 0x48,
    I = 0x49,
    J = 0x4A,
    K = 0x4B,
    L = 0x4C,
    M = 0x4D,
    N = 0x4E,
    O = 0x4F,
    P = 0x50,
    Q = 0x51,
    R = 0x52,
    S = 0x53,
    T = 0x54,
    U = 0x55,
    V = 0x56,
    W = 0x57,
    X = 0x58,
    Y = 0x59,
    Z = 0x5A,
    LeftKey =  0x25,
    UpKey   =  0x26,
    RightKey = 0x27,
    DownKey  = 0x28,
    SpaceKey = 0x20,
    EnterKey = 0x0D,
    BackKey =  0x08,
    TabKey = 0x09,
    EscapeKey = 0x1B,
    ShiftKey = 0x10
};

enum class GamePadAnalogCode : int
{
    LeftStickX,
    LeftStickY,
    RightStickX,
    RightStickY,
    LeftTrigger,
    RightTrigger
};

enum class GamePadAnalogCodeType
{
    Stick,
    Trigger
};


enum class ActionMap
{
    Player,
    UI,
};

enum class ActionType
{
    Button,
    Axis,
    Vector2,
};
/** @brief デバイスに依存せず入力を判定できるよう、プレイヤー操作とUI操作のアクションを区別する */
enum class Action
{
    // プレイヤーの操作
    Move,                   ///< キャラクターの移動方向
    Dash,                   ///< 押している間だけダッシュする
    StartDash,              ///< 移動入力が途切れるまで続くダッシュを開始する
    Look,                   ///< キーまたはスティックで視点を動かす
    MouseLook,              ///< マウスの移動量で視点を動かす
    Squat,                  ///< しゃがみ状態を切り替える
    Interact,               ///< 照準先のオブジェクトを調べる
    UseItem,                ///< 選択中のアイテムを使う
    AimItem,                ///< 押している間だけ瓶を構える
    ToggleLighter,          ///< 左手のライターを点火・消火する
    SelectItemSlot,         ///< ホイールの回転量で所持スロットを切り替える
    SelectPreviousItemSlot, ///< 押した瞬間に前の所持スロットへ切り替える
    SelectNextItemSlot,     ///< 押した瞬間に次の所持スロットへ切り替える
    Lean,                   ///< 左右へのリーン。負の値が左、正の値が右

    // UIの操作
    CloseOption,            ///< オプション画面を閉じる
    UIClick,                ///< マウスポインターでUI要素を押す
    Decide,                 ///< 選択中の項目を決定する
    Cancel,                 ///< 選択を取り消す、または前の画面へ戻る
    SelectVertical,         ///< 上下の項目を選ぶ
    SelectHorizontal,       ///< 左右の項目を選ぶ
    OpenPause,              ///< ポーズ画面を開く
    ClosePause,             ///< ポーズ画面を閉じる
};

//ボタン操作のバインディングの種類
using BindingType = std::variant
<
    KeyCode,
    GamePadButton,
    GamePadAnalogCode,
	MouseButton,
	MouseAxis
>;


//Axisにどのキーが対応するかのバインディング
struct ButtonBinding
{
    BindingType key;
};

//Axisにどのキーが対応するかのバインディング
struct AxisBinding
{
    BindingType negative;	//X-
    BindingType positive;	//X+
};

//Vector2にどのキーが対応するかのバインディング
struct Vector2Binding
{
    BindingType up;			//Y+
    BindingType down;		//Y-
    BindingType left;		//X-
    BindingType right;		//X+
};


using BindingValue = std::variant
<
    ButtonBinding,
    AxisBinding,
    Vector2Binding
>;



