#pragma once
#include "Component.h"
#include "Property/EnumUtility.h"
#include <array>
#include <cstddef>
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
		std::string animationKey;															///< 再生するクリップの登録名。空の枠は使わない
		DirectX::SimpleMath::Vector3 contactOffset = DirectX::SimpleMath::Vector3::Zero;	///< 手をつく点。足元から見た右・上・前で、右と前は手首の位置、上は手をつく面の高さ
		float minPalmHeight = 0.0f;															///< 床から掌の点までの高さの下限。これより低い家具には腕のIKでも届かない
		float maxPalmHeight = 0.0f;															///< 床から掌の点までの高さの上限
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
		float palmHeight = 0.0f;															///< 床から掌の点までの高さ
	};

private:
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
	 * @brief すべての覗き場所について、立つ位置を描く
	 *
	 * 立てる場所は緑、立てない場所（NavMeshの外・高さに合うクリップが無い）は赤で描き、
	 * 家具の配置やクリップの高さの範囲が合っているかをエディターで確かめられるようにする。
	 * 使えない覗き場所は覗き場所自身が灰色で描くため、立ち位置は描かない。
	 * @param renderer 描画中ウィンドウのRenderer
	 */
	void DrawDebug(Renderer* renderer) override;
	DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::AI; }
};
