#pragma once

#include "Component.h"
#include "Animation/WeaponSweep.h"
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class SkeletalMeshRenderer;

/** @brief 判定対象の表面上で、武器と重なった接触 */
struct WeaponHitResult
{
	DirectX::SimpleMath::Vector3 position;
	DirectX::SimpleMath::Vector3 normal;
};

/** @brief 描画済みの姿勢を使い、攻撃区間内に武器が通った場所を調べる */
class WeaponHitbox : public Component
{
	DECLARE_COMPONENT(WeaponHitbox)
public:
	explicit WeaponHitbox(GameObject* owner, int updateOrder = 0);
	/** @brief EditやPauseのシークでも、判定履歴を消費せず現在の刃を取得する
	 * @param blade 評価済みの骨から求めたワールド空間の刃
	 * @param active 現在のクリップ秒が有効区間に入っている場合はtrue
	 * @return 表示できる姿勢があるか
	 */
	bool TryGetDisplayBlade(WeaponSweep::Blade& blade, bool& active) const;
	bool TryGetPosedChest(float modelHeight, DirectX::SimpleMath::Vector3& chest) const;
	void ResetSwingSample();
	std::vector<WeaponHitResult> SweepAgainst(GameObject* target);
	void DrawDebug(Renderer* renderer) override;
	DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::AI; }
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& json) override;

private:
	struct SwingSample
	{
		WeaponSweep::Blade blade;
		std::string clipKey;
		float time = 0.0f;
		std::uint64_t continuityId = 0;
	};
	const SkeletalMeshRenderer* FindRenderer() const;
	bool TryReadBlade(const SkeletalMeshRenderer& skin, WeaponSweep::Blade& blade) const;
	void CheckRadius(float previous);
	void WarnMissingBone();
	std::string mBoneName = "prop_cleaver";
	// Wardenの刃のメッシュで、刃元と刃先の断面の中心を骨のローカル座標で採った値。
	DirectX::SimpleMath::Vector3 mLocalBase{0.07990062f, 0.30861498f, 0.06583857f};
	DirectX::SimpleMath::Vector3 mLocalTip{0.06927485f, 1.07455986f, 0.06076688f};
	float mRadius = 0.5f;
	std::uint64_t mLastSerial = 0;
	std::optional<SwingSample> mPreviousSample;
	WeaponSweep::Samples mChecked{};
	std::array<bool, WeaponSweep::MaxSamples> mOverlaps{};
	bool mWarnedLimit = false;
	bool mWarnedShape = false;
	bool mWarnedBone = false;
	bool mWarnedRange = false;
};
