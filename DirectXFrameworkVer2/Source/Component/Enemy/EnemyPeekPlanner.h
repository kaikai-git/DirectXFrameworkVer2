#pragma once
#include "Component.h"
#include "Property/EnumUtility.h"
#include <array>
#include <cstddef>
#include <optional>
#include <string>

class PeekPointComponent;

/**
 * @brief 覗き場所ごとに敵どこにどちらを向いて立ち、どのクリップで覗くかを決める
 *
 * 敵に付けて使う。立ち位置は覗き込みクリップの寸法と敵の縮尺で決まるため、覗き場所ではなく敵側で計算する。
 * 付いていない敵は覗き込みを行わない。
 */
class EnemyPeekPlanner : public Component
{
	DECLARE_COMPONENT(EnemyPeekPlanner)

public:
	/**
	 * @brief 覗き込みに使うクリップと、そのクリップで手をつける高さ
	 *Wardenの縮尺を変えても、この設定を直さずに済むようにするため
	 * 長さはすべてモデルの単位（cm）で持ち、使うときにTransformの縮尺を掛けてゲーム内の長さにする。
	 */
	struct PeekClipSlot
	{
		std::string animationKey;															///< 再生するクリップのキー。空の枠は使わない
		DirectX::SimpleMath::Vector3 contactOffset = DirectX::SimpleMath::Vector3::Zero;	///< 手をつく点。足元から見た右・上・前で、右と前は手首の位置、上は手をつく面の高さ
		float minPalmHeight = 0.0f;															///< 床から掌の点までの高さの下限。これより低い家具には腕のIKでも届かない
		float maxPalmHeight = 0.0f;															///< 床から掌の点までの高さの上限
		// 手の動きの時刻（クリップの先頭からの秒）。腕のIKは手が家具に触れている間だけ効かせ、手を伸ばす途中と戻す途中は少しずつ効かせ方を変える。
		float reachStartTime = 0.0f;	///< 手を伸ばし始める時刻。ここから腕のIKを効かせ始める
		float contactTime = 0.0f;		///< 手を家具に置く時刻。ここで腕のIKを効かせ切る
		float releaseTime = 0.0f;		///< 手を離し始める時刻。ここから腕のIKを弱め始める
		float returnTime = 0.0f;		///< 手を戻し終える時刻。ここで腕のIKをやめる
	};

	/**
	 * @brief クリップの枠の種類。どの高さの家具に手をつくクリップを入れる枠かを表す
	 *
	 * 値を足すだけで、その枠のInspectorの項目・JSONのキー・先読み・クリップ選びの候補が増える。
	 * 識別子の名前がJSONのキー（"Peek" + 名前 + "Animation"など）になるため、既存の値をリネームすると保存済みのシーンの設定が読めなくなる。
	 * 値の番号をそのまま配列の番号に使うため、値に番号を指定せず0から順に並べる。
	 */
	enum class PeekClipHeight
	{
		High,	///< 高い家具用
		Low		///< 低い家具用
	};

	/** @brief 覗き込みの計画が立ったか、立たなかった理由 */
	enum class PeekPlanStatus
	{
		Ready,			///< 立ち位置とクリップが決まった
		PointUnusable,	///< 覗き場所が使えない（外されている・家具が壊れた・向きが決まらない）
		NoNavMesh,		///< NavMeshがまだ無く、立ち位置に立てるかを調べられない
		OutsideNavMesh,	///< 立ち位置の真下にNavMeshが無い（壁や家具の中に立つことになる）
		NoMatchingClip	///< 掌の点の高さに合うクリップが無い
	};

	/** @brief 覗き場所を使うときに、どこにどちらを向いて立ち、どのクリップを使うか */
	struct PeekPlan
	{
		PeekPlanStatus status = PeekPlanStatus::PointUnusable;
		PeekClipSlot clip;	///< 使うクリップ。statusがReadyのときだけ意味を持つ
		DirectX::SimpleMath::Vector3 standPosition = DirectX::SimpleMath::Vector3::Zero;	///< 立つ位置。高さは敵の足元の高さ。高さに合うクリップが無いときは、クリップの入った最初の枠で求めた目安の位置
		DirectX::SimpleMath::Vector3 facing = DirectX::SimpleMath::Vector3::UnitZ;			///< 向く方向（水平な単位ベクトル）
		DirectX::SimpleMath::Vector3 palmPosition = DirectX::SimpleMath::Vector3::Zero;		///< 左の掌を置く点（ワールド座標）。腕のIKで手を合わせる先
		DirectX::SimpleMath::Vector3 lookPosition = DirectX::SimpleMath::Vector3::Zero;		///< 覗いて確かめる位置（ワールド座標）。覗き込む間、顔を向ける先
		float palmHeight = 0.0f;															///< 床から掌の点までの高さ
	};

private:
	// AIが覗き込みを始めてから終えるまでの計画。覗き込んでいない間は空。
	// 立ち位置へ向かう判断はAIが、クリップの再生と腕のIKはEnemyAnimatorが行うため、両方が同じ計画を見られるようここに置く。
	std::optional<PeekPlan> mActivePeek;

	// クリップの枠を、PeekClipHeightの値の順に並べる。
	// 枠ごとに別のメンバにすると、枠を足すたびに登録・先読み・クリップ選びのそれぞれへ書き足す必要があるため、配列にまとめてループで扱う。
	// 既定値はコンストラクターで入れる。
	std::array<PeekClipSlot, EnumUtility::GetCount<PeekClipHeight>()> mPeekClips;

	/** @brief 枠の種類に対応する枠を取得する。PeekClipHeightは0から順に並ぶため、値の番号をそのまま配列の番号に使う */
	PeekClipSlot& GetClipSlot(PeekClipHeight height) { return mPeekClips[static_cast<std::size_t>(height)]; }

	/**
	 * @brief 覗き込みのクリップをゲーム進行前にキャッシュへ読み込む
	 */
	void PreloadAnimations();
	/**
	 * @brief モデルの単位の長さを、ゲーム内の長さへ直す倍率を求める
	 * @return Transformの縦方向の縮尺。Transformが無い場合は1
	 */
	float GetModelToWorldScale() const;

public:
	EnemyPeekPlanner(GameObject* owner, int updateOrder = 100);
	void LoadComponent(const nlohmann::json& compJson) override;
	void StartEditor() override;
	void StartRuntime() override;

	/**
	 * @brief 覗き場所の掌の高さに合うクリップを選び、立つ位置と向きを決める
	 *
	 * 立つ位置は、クリップの「足元から見て手をつく点がどこに来るか」（接触オフセット）を、覗き場所の向きで回して掌の点から戻した所。
	 * 手と足を別々に置くと、片方だけ動かしたときに腕が届かなくなるため、手の位置から逆算する。
	 * 床の高さには敵の今の足元の高さを使う。ステージの床は1つの平らな高さなので、覗き場所の前の床も同じ高さになる。
	 * 掌の高さに合うクリップが複数あれば、手をつく高さ（接触オフセットの上）が近い方を選ぶ。
	 * 選んだクリップの立ち位置の真下にNavMeshが無ければ、立てない（壁や家具の中）とする。
	 * @param point 覗き場所
	 * @param plan 計画の格納先。立たなかった場合も、理由と、分かった範囲の立ち位置が入る
	 * @return 立ち位置とクリップが決まった場合はtrue
	 */
	bool TryPlanPeek(const PeekPointComponent& point, PeekPlan& plan) const;

	/**
	 * @brief 捜索の行き先を確かめるのに使える覗き場所を探す
	 *
	 * 覗き場所の見る位置から反応する範囲（水平距離）の中に行き先があり、計画が立つ覗き場所のうち、見る位置が行き先にいちばん近いものを選ぶ。
	 * 行き先が家具の陰にあるとき、その場所まで歩いて回り込む代わりに、家具に手をついて覗き込んで確かめるために使う。
	 * @param destination 捜索の行き先（ワールド座標）
	 * @param point 見つかった覗き場所の格納先
	 * @param plan 見つかった覗き場所の計画の格納先
	 * @return 使える覗き場所が見つかった場合はtrue
	 */
	bool TryFindPeekForDestination(const DirectX::SimpleMath::Vector3& destination, PeekPointComponent*& point, PeekPlan& plan) const;

	/**
	 * @brief 覗き込みを始める。EnemyAnimatorはこの計画のクリップを再生し、腕のIKで手を掌の点へ合わせる
	 * @param plan 立ち位置に着いて向きを合わせ終えた覗き込みの計画
	 */
	void BeginPeek(const PeekPlan& plan) { mActivePeek = plan; }
	/** @brief 覗き込みを終える。EnemyAnimatorはAIの状態に合ったクリップへ戻る */
	void EndPeek() { mActivePeek.reset(); }
	/** @return 覗き込んでいる最中の計画。覗き込んでいなければ空 */
	const std::optional<PeekPlan>& GetActivePeek() const { return mActivePeek; }

	/**
	 * @brief 計画のクリップを最後まで再生するのにかかる時間を求める
	 * @param plan 覗き込みの計画
	 * @return クリップの長さ（秒）。クリップを読み込めない場合は、手を戻し終える時刻
	 */
	float GetPeekDuration(const PeekPlan& plan) const;

	/**
	 * @brief クリップの再生時刻での、腕のIKを効かせる割合を求める
	 *
	 * 手を伸ばし始めてから置くまでに0から1へ上げ、置いている間は1、離し始めてから戻し終えるまでに1から0へ下げる。
	 * 手が家具から離れている間に掌の点へ引き寄せると、腕が空中で不自然に曲がるため。
	 * @param clip 再生しているクリップの枠
	 * @param clipTime クリップの先頭からの時刻（秒）
	 * @return 腕のIKを効かせる割合（0～1）
	 */
	static float CalculateContactWeight(const PeekClipSlot& clip, float clipTime);

	/**
	 * @brief クリップが手をつく点から、実際の掌の点までのずれを、今の立ち位置と向きで求める
	 *
	 * 腕のIKで、アニメーションの手首をこのずれの分だけ動かせば、手が掌の点に来る。
	 * 立ち位置へ着いたときのわずかな位置のずれや、向きを合わせ切れなかったずれも、ここで今の姿勢から測り直して埋める。
	 * @param plan 覗き込みの計画
	 * @return 手首をずらす量（ワールド空間）。Transformが無い場合はゼロ
	 */
	DirectX::SimpleMath::Vector3 CalculateWristCorrection(const PeekPlan& plan) const;

	/**
	 * @brief すべての覗き場所について、立つ位置を描く
	 *
	 * 立てる場所は緑、立てない場所（NavMeshの外・高さに合うクリップが無い）は赤で描き、
	 * 家具の配置やクリップの高さの範囲が合っているかをエディターで確かめられるようにする。
	 * 使えない覗き場所は覗き場所自身が灰色で描くため、立ち位置は描かない。
	 * @param renderer 描画中ウィンドウのRenderer
	 */
	void DrawDebug(Renderer* renderer) override;
	DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::SmartObject; }
};
