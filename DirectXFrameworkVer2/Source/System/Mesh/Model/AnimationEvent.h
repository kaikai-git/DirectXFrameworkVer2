#pragma once

#include <string>
#include <vector>

struct AnimationClip;

/**
 * @brief アニメーションクリップの特定の時刻に置く印
 *
 * 再生がこの時刻を通過すると、SkeletalMeshRendererが同じGameObjectの受け取り側へ通知する。
 * UnityのAnimationEventに合わせてイベント名と文字列・小数・整数の引数を持ち、引数の意味はイベント名ごとに受け取り側が決める。
 */
struct AnimationEvent
{
	float time = 0.0f;				///< クリップ先頭からの秒数
	std::string name;				///< 受け取り側が処理を選ぶための名前（"PlaySE"など）
	std::string stringParameter;	///< 文字列の引数。PlaySEでは鳴らすSEの名前
	float floatParameter = 0.0f;	///< 小数の引数
	int intParameter = 0;			///< 整数の引数
	bool alwaysFire = false;		///< クロスフェード中に重みが最大でないクリップからも発火させるか。攻撃の当たり判定など、鳴らし漏れると困るイベントに使う
};

/// SkeletalMeshRendererが自分で処理する組み込みイベントの名前。stringParameterで指定したSEを、そのGameObjectの位置で鳴らす
inline constexpr const char* PlaySEEventName = "PlaySE";
/// 足が床に着いた瞬間を表すイベントの名前。鳴らす音は、移動状態などを知っている受け取り側（EnemyMoverなど）が決める
inline constexpr const char* FootstepEventName = "Footstep";
/// 振り下ろした刃物が相手に当たった瞬間を表すイベントの名前。斬った相手は受け取り側（EnemyAttackのChop Target）が決める
inline constexpr const char* ChopEventName = "Chop";

/**
 * @brief 再生中に通過したイベントを、どのクリップから発火したかと一緒に受け取り側へ渡す情報
 */
struct AnimationEventInfo
{
	AnimationEvent animationEvent;			///< 発火したイベント。通知中にエディターで一覧が編集されても影響しないよう複製を持つ
	const AnimationClip* clip = nullptr;	///< 発火したクリップ。通知の間だけ有効
	float weight = 0.0f;					///< 発火した時点のクリップの重み（0～1）
};

/**
 * @brief 1つのクリップに置いたイベントの一覧と、その保存先
 *
 * イベントはクリップの性質なので、同じクリップを使う全キャラクターで共有する。
 * FBXには書き込めないため、クリップの隣の「クリップ名.events.json」に保存する。
 * 一覧の並びは時刻順とは限らない。発火側は通過したイベントを時刻順に並べ直し、保存時は時刻順に書き出す。
 */
class AnimationEventTable
{
public:
	/**
	 * @brief 保存先を指定して空の一覧を作る
	 * @param filePath 読み書きするJSONのパス。空の場合は保存しない
	 */
	explicit AnimationEventTable(std::string filePath = "");

	/**
	 * @brief クリップのファイルパスから、イベントの保存先のパスを求める
	 * @param clipPath アニメーションクリップのファイルパス
	 * @return 拡張子を「.events.json」に置き換えたパス
	 */
	static std::string MakeFilePath(const std::string& clipPath);

	/**
	 * @brief 保存先のJSONからイベントを読み込み、現在の一覧を置き換える
	 * @return 読み込めた場合はtrue。ファイルが無い場合や壊れている場合は一覧を空にしてfalse
	 */
	bool Load();

	/**
	 * @brief 現在の一覧を時刻順に並べて保存先のJSONへ書き出す
	 * @return 書き出せた場合はtrue
	 */
	bool Save();

	/** @return 編集用のイベント一覧。変更した場合はMarkDirtyを呼ぶ */
	std::vector<AnimationEvent>& GetEvents() { return mEvents; }
	/** @return イベント一覧 */
	const std::vector<AnimationEvent>& GetEvents() const { return mEvents; }
	/** @return 保存先のパス */
	const std::string& GetFilePath() const { return mFilePath; }

	/** @brief 保存していない変更があることを記録する */
	void MarkDirty() { mIsDirty = true; }
	/** @return 最後に読み込み・保存してから変更されたか */
	bool IsDirty() const { return mIsDirty; }

private:
	std::string mFilePath;
	std::vector<AnimationEvent> mEvents;
	bool mIsDirty = false;
};
