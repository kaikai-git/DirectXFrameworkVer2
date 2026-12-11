#pragma once

#include "System/Animation/TimeCurve.h"
#include <optional>
#include <string>
#include <vector>

struct AnimationClip;

/**
 * @brief クリップ内で足音を鳴らす時刻や、武器の当たり判定が有効な区間を指定する
 *
 * 足音などのイベントでは、再生が指定時刻を通過すると、Animatorが同じGameObjectのリスナーへ通知する。
 * UnityのAnimationEventに合わせてイベント名と文字列・小数・整数の引数を持ち、引数の意味はイベント名ごとにリスナーが決める。
 */
struct AnimationEvent
{
	float time = 0.0f;				///< クリップ先頭からの秒数
	std::string name;				///< リスナーが処理を選ぶための名前（"PlaySE"など）
	std::string stringParameter;	///< 文字列の引数。PlaySEでは鳴らすSEの名前
	float floatParameter = 0.0f;	///< 小数の引数
	int intParameter = 0;			///< 整数の引数
	bool alwaysFire = false;		///< クロスフェード中にウェイトが最大でないクリップからも発火させるか。攻撃の当たり判定など、鳴らし漏れると困るイベントに使う
	float duration = 0.0f;			///< クリップ内の秒で表す区間の長さ。点のイベントは0
	bool IsRange() const { return duration > 0.0f; }
};

/** @brief クリップ内の開始を含み、終了を含まない区間（秒） */
struct AnimationTimeRange
{
	float start = 0.0f;	///< 区間が始まる時刻（クリップ先頭からの秒数）。この時刻を含む
	float end = 0.0f;	///< 区間が終わる時刻（クリップ先頭からの秒数）。この時刻は区間外
};

/// 武器判定の有効区間。点の通知には使わない
inline constexpr const char* HitboxEventName = "Hitbox";

/// AnimationEventSoundが受け取る効果音イベントの名前。stringParameterで指定したSEを、そのGameObjectの位置で鳴らす
inline constexpr const char* PlaySEEventName = "PlaySE";

/// 足が床に着いた瞬間を表すイベントの名前。鳴らす音は、移動状態などを知っているリスナー（EnemyMoverなど）が決める
inline constexpr const char* FootstepEventName = "Footstep";

/// 振り下ろした刃物が相手に当たった瞬間を表すイベントの名前。斬った相手はリスナー（EnemyAttackのChop Target）が決める
inline constexpr const char* ChopEventName = "Chop";

/**
 * @brief 再生中に通過したイベントを、どのクリップから発火したかと一緒にリスナーへ渡す情報
 */
struct AnimationEventInfo
{
	AnimationEvent animationEvent;			///< 発火したイベント。通知中にエディターで一覧が編集されても影響しないよう複製を持つ
	const AnimationClip* clip = nullptr;	///< 発火したクリップ。通知の間だけ有効
	float weight = 0.0f;					///< 発火した時点のクリップのウェイト（0～1）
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
	 * @param clipDurationSeconds クリップの長さ。単独の点イベント一覧では省略できる
	 */
	explicit AnimationEventTable(std::string filePath = "", float clipDurationSeconds = 0.0f);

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
	void MarkDirty();
	const std::optional<TimeCurve>& GetTimeCurve() const { return mTimeCurve; }
	/**
	 * @brief ポーズの時刻と照合する武器の攻撃区間を取得する
	 * @param clipTime クリップ先頭からの秒数
	 * @return 現在の区間。区間外では次の区間、全区間の終了後は最後の区間。使用できる区間がなければnullptr
	 */
	const AnimationTimeRange* GetHitboxRange(float clipTime = 0.0f) const;
	const std::vector<size_t>& GetPointEventIndices() const { return mPointEventIndices; }
	/** @return 最後に読み込み・保存してから変更されたか */
	bool IsDirty() const { return mIsDirty; }

private:
	/** @brief 編集中のイベントを検証し、点イベントと武器の攻撃区間を再登録する */
	void RebuildHitboxRanges();
	std::optional<TimeCurve> mTimeCurve;	///< クリップ全体の緩急。指定がなければ等速で再生する
	float mClipDurationSeconds;	///< クリップ全体の長さ（秒）。イベントの終了時刻がクリップ内に収まるかを調べる
	std::vector<AnimationTimeRange> mHitboxRanges;	///< 連続攻撃の各振りに対応する、開始時刻順で互いに重ならない区間
	std::vector<size_t> mPointEventIndices;	///< 足音など、指定時刻に通知するイベントのmEvents内の添字。再生時はこれらのイベントだけを調べる
	std::string mFilePath;	///< このクリップのイベントを読み書きする.events.jsonのパス
	std::vector<AnimationEvent> mEvents;	///< このクリップの全イベント。エディターでの並びを保ち、保存時に時刻順で書き出す
	bool mIsDirty = false;	///< エディターで変更し、まだ保存していない場合はtrue
};
