#pragma once

#include <cstddef>
#include <string_view>

enum class BGMLabel
{
	Environment,	//仮の環境音（BGM_Test）。ゲーム中はGameを流すため現在は再生しない
	TitleA,	// タイトル画面用BGM A
	TitleB,	// タイトル画面用BGM B
	TitleC,	// タイトル画面用BGM C
	Chase,		// 敵の追跡用BGM。発見時はSELabel::Discoveryを鳴らす形に変えたためゲーム中では再生しない
	Game,		// ゲーム中に流すBGM。枯れた森を風が吹き抜けるホラーの環境音
	Max
};

enum class SELabel
{
	Squat,		//しゃがみ音
	Walk,		//歩き音
	Dash,		//走り音
	SquatWalk,	//しゃがみ歩き音。しゃがみ歩きは無音にしたため鳴らさないが、SoundDatabase.jsonの並び順を保つため残す
	EnemyWalk,
	EnemyDash,	
	CloseLocker,
	OpenLocker,
	Cancel,
	Decide,
	Select,
	ItemChange,   //所持アイテムの切り替え音
	ItemPickUp,  //アイテムの取得音
	ItemDrop,     //アイテムを置く音
	GlassCrack,
	DoorCrack,	   //ドアの軋み音A
	DoorCrackB,	//ドアの軋み音B
	DoorCrackC,	//ドアの軋み音C
	LighterOpen,	//ライターの点火音
	LighterClose,	//ライターの消火音
	ClockChime,	//古時計の取付時と定期的な鐘の音
	TV,			//テレビの点灯中に鳴る音
	// SoundDatabase.jsonは並び順で各SEへ対応付けるため、新しいSEは必ず末尾へ追加する
	LightSwitch,	//壁スイッチを切り替える音
	CuttingA,	//調理中の敵が鉈をまな板へ振り下ろす音A。Bと交互に鳴らして同じ音の繰り返しに聞こえにくくする
	CuttingB,	//調理中の敵が鉈をまな板へ振り下ろす音B
	Discovery,	//敵がプレイヤーを発見して追跡を始めたときに鳴らす音
	VentCover,	//通気口のカバーを外している間に鳴らす作業音
	TypeWrite,	//文字送りの進行中にだけ鳴らす演出音
	// 敵の移動状態に合わせて自然な足音と重い足音を選べるよう、素材ごとにラベルを分ける。
	EnemyFootstep01,
	EnemyFootstep02,
	EnemyFootstep03,
	EnemyFootstep04,
	EnemyFootstep05,
	EnemyFootstep06,
	EnemyFootstep07,
	EnemyFootstep08,
	// 歩行アニメーションのFootstepイベントに重ねる、鉈を引きずる音のバリエーション。
	EnemyWeaponDrag01,
	EnemyWeaponDrag02,
	EnemyWeaponDrag03,
	EnemyWeaponDrag04,
	EnemyWeaponDrag05,
	EnemyWeaponDrag06,
	EnemyWeaponDrag07,
	Max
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
inline constexpr const char* SoundEventTypeNames[] =
{
	"Footstep",
	"Running",
	"Object Impact",
	"Door",
	"Player Action"
};

//enumと表示名の追加数が一致しない場合はコンパイルエラーにする
static_assert(
	(sizeof(SoundEventTypeNames) / sizeof(SoundEventTypeNames[0])) ==
	static_cast<std::size_t>(SoundEventType::Count));

inline const char* GetLabelName(SELabel label)
{
	switch (label)
	{
	case SELabel::Squat: return "Squat";
	case SELabel::Walk:  return "Walk";
	case SELabel::Dash:  return "Dash";
	case SELabel::SquatWalk:  return "SquatWalk";
	case SELabel::EnemyWalk:  return "EnemyWalk";
	case SELabel::EnemyDash:  return "EnemyDash";
	case SELabel::CloseLocker:  return "CloseLocker";
	case SELabel::OpenLocker:  return "OpenLocker";
	case SELabel::Cancel:  return "Cancel";
	case SELabel::Decide:  return "Decide";
	case SELabel::Select:  return "Select";
	case SELabel::ItemChange:  return "ItemChange";
	case SELabel::ItemPickUp: return "ItemPickUp";
	case SELabel::ItemDrop:    return "ItemDrop";
	case SELabel::GlassCrack:  return "GlassCrack";
	case SELabel::DoorCrack:   return "DoorCreakA";
	case SELabel::DoorCrackB: return "DoorCreakB";
	case SELabel::DoorCrackC: return "DoorCreakC";
	case SELabel::LighterOpen: return "LighterOpen";
	case SELabel::LighterClose: return "LighterClose";
	case SELabel::ClockChime: return "ClockChime";
	case SELabel::TV: return "TV";
	case SELabel::LightSwitch: return "LightSwitch";
	case SELabel::CuttingA: return "CuttingA";
	case SELabel::CuttingB: return "CuttingB";
	case SELabel::Discovery: return "Discovery";
	case SELabel::VentCover: return "VentCover";
	case SELabel::TypeWrite: return "TypeWrite";
	case SELabel::EnemyFootstep01: return "EnemyFootstep01";
	case SELabel::EnemyFootstep02: return "EnemyFootstep02";
	case SELabel::EnemyFootstep03: return "EnemyFootstep03";
	case SELabel::EnemyFootstep04: return "EnemyFootstep04";
	case SELabel::EnemyFootstep05: return "EnemyFootstep05";
	case SELabel::EnemyFootstep06: return "EnemyFootstep06";
	case SELabel::EnemyFootstep07: return "EnemyFootstep07";
	case SELabel::EnemyFootstep08: return "EnemyFootstep08";
	case SELabel::EnemyWeaponDrag01: return "EnemyWeaponDrag01";
	case SELabel::EnemyWeaponDrag02: return "EnemyWeaponDrag02";
	case SELabel::EnemyWeaponDrag03: return "EnemyWeaponDrag03";
	case SELabel::EnemyWeaponDrag04: return "EnemyWeaponDrag04";
	case SELabel::EnemyWeaponDrag05: return "EnemyWeaponDrag05";
	case SELabel::EnemyWeaponDrag06: return "EnemyWeaponDrag06";
	case SELabel::EnemyWeaponDrag07: return "EnemyWeaponDrag07";


	default:              return "Unknown";
	}
}

/**
 * @brief GetLabelNameが返す名前からSELabelを求める
 *
 * アニメーションイベントのように、SEを名前で保存するデータから読み戻すために使う。
 * 番号で保存すると、SEの並びが変わったときに別の音が鳴ってしまうため名前で対応付ける。
 * @param name GetLabelNameが返す名前
 * @return 対応するSELabel。見つからない場合はSELabel::Max
 */
inline SELabel FindSELabel(std::string_view name)
{
	for (int index = 0; index < static_cast<int>(SELabel::Max); ++index)
	{
		const SELabel label = static_cast<SELabel>(index);
		if (name == GetLabelName(label))
		{
			return label;
		}
	}
	return SELabel::Max;
}

inline const char* GetEventTypeName(SoundEventType eventType)
{
	const std::size_t index = static_cast<std::size_t>(eventType);
	if (index >= static_cast<std::size_t>(SoundEventType::Count))
	{
		return "Unknown";
	}

	return SoundEventTypeNames[index];
}
