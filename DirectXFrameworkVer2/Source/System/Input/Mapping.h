#pragma once
#include <vector>
#include <unordered_map>
#include <variant>

enum class GamePadButton : unsigned short
{
    A = 0x1000,
    B = 0x2000,
    X = 0x4000,
    Y = 0x8000,

    UP = 0x0001,
    DOWN = 0x0002,
    LEFT_BUTTON = 0x0004,
    RIGHT_BUTTON = 0x0008,

    START = 0x0010,
    BACK = 0x0020,

    LEFT_THUMB = 0x0040, // 左スティック押し込み
    RIGHT_THUMB = 0x0080, // 右スティック押し込み

    LEFT_SHOULDER = 0x0100, // LB
    RIGHT_SHOULDER = 0x0200, // RB
};


enum class MouseButton : unsigned char
{
    LEFT,
    RIGHT,
    MIDDLE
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
    LEFT_KEY =  0x25,
    UP_KEY   =  0x26,
    RIGHT_KEY = 0x27,
    DOWN_KEY  = 0x28,
    SPACE_KEY = 0x20,
    ENTER_KEY = 0x0D,
    BACK_KEY =  0x08,
    TAB_KEY = 0x09,
    ESCAPE_KEY = 0x1B,
    SHIFT_KEY = 0x10
};

enum class GamePadAnalogCode : int
{
    XINPUT_LEFT_STICK_X,
    XINPUT_LEFT_STICK_Y,
    XINPUT_RIGHT_STICK_X,
    XINPUT_RIGHT_STICK_Y,
    XINPUT_LEFT_TRIGGER,
    XINPUT_RIGHT_TRIGGER
};

enum class GamePadAnalogCodeType
{
    STICK,
    TRIGGER
};


enum  ActionMap
{
    PLAYER,
    UI,
};
enum ActionType
{
    BUTTON,
    AXIS,
    VECTOR2,
};
enum  Action
{
    //ゲーム部分のキャラ操作
    MOVE,
    DASH,
    LOOK,
	MOUSE_LOOK,
    SQUAT,
    INTERACT,
	USE_ITEM,
	DROP_ITEM,
	SELECT_ITEM_SLOT,

    //UIの操作
    CLOSE_OPTION,
    UI_CLICK,           //マウスポインターでの決定
    DECIDE,             //決定
    CANCEL,             //戻る
    SELECT_VERTICAL,    //横軸の選択
    SELECT_HORIZONTAL, //横軸の選択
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



