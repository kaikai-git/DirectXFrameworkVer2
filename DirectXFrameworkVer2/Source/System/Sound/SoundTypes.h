#pragma once

#include <cstddef>

enum class BGM_LABEL
{
	ENVIROMENT,	//環境音
	TITLE_A,	// タイトル画面用BGM A
	TITLE_B,	// タイトル画面用BGM B
	TITLE_C,	// タイトル画面用BGM C
	CHASE,		// 敵の追跡中に再生するBGM
	MAX
};

enum class SE_LABEL
{
	Squat,		//しゃがみ音
	WALK,		//歩き音
	DASH,		//走り音
	SQUAT_WALK,	//しゃがみ歩き音
	ENEMY_WALK,
	ENEMY_DASH,	
	CLOSE_LOCKER,
	OPEN_LOCKER,
	CANCEL,
	DECIDE,
	SELECT,
	ITEM_CHANGE,   //所持アイテムの切り替え音
	ITEM_PICK_UP,  //アイテムの取得音
	ITEM_DROP,     //アイテムを置く音
	GLASS_CRACK,
	DOOR_CRACK,	   //ドアの軋み音A
	DOOR_CRACK_B,	//ドアの軋み音B
	DOOR_CRACK_C,	//ドアの軋み音C
	LIGHTER_OPEN,	//ライターの点火音
	LIGHTER_CLOSE,	//ライターの消火音
	CLOCK_CHIME,	//古時計の取付時と定期的な鐘の音
	TV,			//テレビの点灯中に鳴る音
	// SoundDatabase.jsonは並び順で各SEへ対応付けるため、新しいSEは必ず末尾へ追加する
	LIGHT_SWITCH,	//壁スイッチを切り替える音
	MAX
};


enum class SoundEventType
{
	Footstep,
	Running,
	ObjectImpact,
	Door,
	PlayerAction,
	Count
};

//SoundEventTypeとGUI表示名の対応表
inline constexpr const char* SOUND_EVENT_TYPE_NAMES[] =
{
	"Footstep",
	"Running",
	"Object Impact",
	"Door",
	"Player Action"
};

//enumと表示名の追加数が一致しない場合はコンパイルエラーにする
static_assert(
	(sizeof(SOUND_EVENT_TYPE_NAMES) / sizeof(SOUND_EVENT_TYPE_NAMES[0])) ==
	static_cast<std::size_t>(SoundEventType::Count));

inline const char* GetLabelName(SE_LABEL label)
{
	switch (label)
	{
	case SE_LABEL::Squat: return "Squat";
	case SE_LABEL::WALK:  return "Walk";
	case SE_LABEL::DASH:  return "Dash";
	case SE_LABEL::SQUAT_WALK:  return "SquatWalk";
	case SE_LABEL::ENEMY_WALK:  return "EnemyWalk";
	case SE_LABEL::ENEMY_DASH:  return "EnemyDash";
	case SE_LABEL::CLOSE_LOCKER:  return "CloseLocker";
	case SE_LABEL::OPEN_LOCKER:  return "OpenLocker";
	case SE_LABEL::CANCEL:  return "Cancel";
	case SE_LABEL::DECIDE:  return "Decide";
	case SE_LABEL::SELECT:  return "Select";
	case SE_LABEL::ITEM_CHANGE:  return "ItemChange";
	case SE_LABEL::ITEM_PICK_UP: return "ItemPickUp";
	case SE_LABEL::ITEM_DROP:    return "ItemDrop";
	case SE_LABEL::GLASS_CRACK:  return "GlassCrack";
	case SE_LABEL::DOOR_CRACK:   return "DoorCreakA";
	case SE_LABEL::DOOR_CRACK_B: return "DoorCreakB";
	case SE_LABEL::DOOR_CRACK_C: return "DoorCreakC";
	case SE_LABEL::LIGHTER_OPEN: return "LighterOpen";
	case SE_LABEL::LIGHTER_CLOSE: return "LighterClose";
	case SE_LABEL::CLOCK_CHIME: return "ClockChime";
	case SE_LABEL::TV: return "TV";
	case SE_LABEL::LIGHT_SWITCH: return "LightSwitch";


	default:              return "Unknown";
	}
}

inline const char* GetEventTypeName(SoundEventType eventType)
{
	const std::size_t index = static_cast<std::size_t>(eventType);
	if (index >= static_cast<std::size_t>(SoundEventType::Count))
	{
		return "Unknown";
	}

	return SOUND_EVENT_TYPE_NAMES[index];
}
