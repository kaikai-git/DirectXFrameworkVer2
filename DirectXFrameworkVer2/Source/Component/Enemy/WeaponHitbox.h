#pragma once

#include "Component.h"
#include <DirectXCollision.h>
#include <cstdint>

class SkeletalMeshRenderer;

/** @brief 子のBoxColliderを親モデルの骨に合わせ、描画された一姿勢で攻撃を判定する */
class WeaponHitbox : public Component
{
	DECLARE_COMPONENT(WeaponHitbox)
public:
	explicit WeaponHitbox(GameObject* owner, int updateOrder = 0);
	bool TryGetDisplayBox(DirectX::BoundingOrientedBox& box, bool& active) const;
	bool TryGetPosedChest(float modelHeight, DirectX::SimpleMath::Vector3& chest) const;
	void ResetSwing();
	bool TryGetContact(GameObject* target, DirectX::SimpleMath::Vector3& position);
	void DrawDebug(Renderer* renderer) override;
	DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::AI; }

private:
	const SkeletalMeshRenderer* FindRenderer() const;
	std::string mBoneName = "prop_cleaver";
	std::uint64_t mLastSerial = 0;  ///< 振り始め前の姿勢と二重判定を除くための描画番号
	bool mWarnedRange = false;
};
