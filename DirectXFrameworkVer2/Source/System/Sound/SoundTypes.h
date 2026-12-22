#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include "Property/EnumUtility.h"

enum class BGMLabel
{
	Environment,	//仮の環境音（BGM_Test）。ゲーム中はGameを流すため現在は再生しない
	TitleA,	// タイトル画面用BGM A
	TitleB,	// タイトル画面用BGM B
	TitleC,	// タイトル画面用BGM C
	Chase,		// 敵の追跡用BGM。発見時はSELabel::Discoveryを鳴らす形に変えたためゲーム中では再生しない
	Game,		// ゲーム中に流すBGM。枯れた森を風が吹き抜けるホラーの環境音
};

// 識別子の名前はEnumUtility::GetNameでSoundDatabase.jsonやアニメーションイベントへ保存されるため、
// 既存の値はリネームしない。リネームすると保存済みのデータが別のSEや未設定として読まれる。
/** @brief 再生する効果音を識別するため、足音や操作音、環境音などをSoundDatabase.jsonの登録順で区別する */
enum class SELabel
{
	Squat,	///< しゃがみ音
	Walk,	///< 歩き音
	Dash,	///< 走り音
	SquatWalk,	///< しゃがみ歩き音。しゃがみ歩きは無音にしたため鳴らさないが、SoundDatabase.jsonの並び順を保つため残す
	EnemyWalk,	///< 敵が歩くときの足音
	EnemyDash,	///< 敵が走るときの足音
	Cancel,	///< メニューのキャンセル音
	Decide,	///< メニューの決定音
	Select,	///< メニューの選択音
	ItemChange,	///< 所持アイテムの切り替え音
	ItemPickUp,	///< アイテムの取得音
	ItemDrop,	///< アイテムを置く音
	GlassCrack,	///< ガラスが割れる音
	DoorCreakA,	///< ドアの軋み音A
	DoorCreakB,	///< ドアの軋み音B
	DoorCreakC,	///< ドアの軋み音C
	LighterOpen,	///< ライターの点火音
	LighterClose,	///< ライターの消火音
	ClockChime,	///< 古時計の取付時と定期的な鐘の音
	TV,	///< テレビの点灯中に鳴る音
	// SoundDatabase.jsonは並び順で各SEへ対応付けるため、新しいSEは必ず末尾へ追加する
	LightSwitch,	///< 壁スイッチを切り替える音
	CuttingA,	///< 調理中の敵が鉈をまな板へ振り下ろす音A。Bと交互に鳴らして同じ音の繰り返しに聞こえにくくする
	CuttingB,	///< 調理中の敵が鉈をまな板へ振り下ろす音B
	Discovery,	///< 敵がプレイヤーを発見して追跡を始めたときに鳴らす音
	VentCover,	///< 通気口のカバーを外している間に鳴らす作業音
	TypeWrite,	///< 文字送りの進行中にだけ鳴らす演出音
	// 敵の移動状態に合わせて自然な足音と重い足音を選べるよう、素材ごとにラベルを分ける。
	EnemyFootstep01,	///< 敵の足音のバリエーション01
	EnemyFootstep02,	///< 敵の足音のバリエーション02
	EnemyFootstep03,	///< 敵の足音のバリエーション03
	EnemyFootstep04,	///< 敵の足音のバリエーション04
	EnemyFootstep05,	///< 敵の足音のバリエーション05
	EnemyFootstep06,	///< 敵の足音のバリエーション06
	EnemyFootstep07,	///< 敵の足音のバリエーション07
	EnemyFootstep08,	///< 敵の足音のバリエーション08
	// 歩行アニメーションのFootstepイベントに重ねる、鉈を引きずる音のバリエーション。
	EnemyWeaponDrag01,	///< 敵が鉈を引きずる音のバリエーション01
	EnemyWeaponDrag02,	///< 敵が鉈を引きずる音のバリエーション02
	EnemyWeaponDrag03,	///< 敵が鉈を引きずる音のバリエーション03
	EnemyWeaponDrag04,	///< 敵が鉈を引きずる音のバリエーション04
	EnemyWeaponDrag05,	///< 敵が鉈を引きずる音のバリエーション05
	EnemyWeaponDrag06,	///< 敵が鉈を引きずる音のバリエーション06
	EnemyWeaponDrag07,	///< 敵が鉈を引きずる音のバリエーション07
	TableBreak,	///< テーブルが壊れる音
	WomanShut,	///< 監禁部屋の扉が開くときに一度だけ再生する女性の悲鳴
	Jumpscare,	///< 顔が迫る瞬間の衝撃音と金属音
};


enum class SoundEventType
{
	Footstep,
	Running,
	ObjectImpact,
	Door,
	PlayerAction,
};

/**
 * @brief EnumUtility::GetNameが返す名前（識別子）からSELabelを求める
 *
 * アニメーションイベントのように、SEを名前で保存するデータから読み戻すために使う。
 * 番号で保存すると、SEの並びが変わったときに別の音が鳴ってしまうため名前で対応付ける。
 * @param name SELabelの識別子の名前
 * @return 対応するSELabel。削除・改名などで見つからない場合は空
 */
inline std::optional<SELabel> FindSELabel(std::string_view name)
{
	return EnumUtility::FromName<SELabel>(name);
}
