#pragma once

#include "Component.h"
#include <DirectXCollision.h>
#include <cstdint>

class Animator;

/** @brief 子のBoxColliderを親モデルのボーンに合わせ、計算済みの1つのポーズで攻撃を判定する */
class WeaponHitbox : public Component
{
	DECLARE_COMPONENT(WeaponHitbox)
public:
	explicit WeaponHitbox(GameObject* owner, int updateOrder = 0);
	/**
	 * @brief 親の最終ポーズに刃の箱を合わせ、攻撃区間内かどうかを取得する
	 * @param box 刃の箱の格納先（ワールド座標）
	 * @param active その姿勢が攻撃区間内なら true
	 * @return 刃の形状と計算済みのボーンがそろっていれば true
	 */
	bool TryGetDisplayBox(DirectX::BoundingOrientedBox& box, bool& active) const;
	/**
	 * @brief 刃と同じ最終ポーズから、遮蔽判定を始める胸の位置を求める
	 * @param modelHeight モデルの足元から胸までの高さ
	 * @param chest 胸の位置の格納先（ワールド座標）
	 * @return 対応する姿勢が評価済みなら true
	 */
	bool TryGetPosedChest(float modelHeight, DirectX::SimpleMath::Vector3& chest) const;
	/** @brief 現在の姿勢を新しい振りの判定から除き、警告の状態を初期化する */
	void ResetSwing();
	/**
	 * @brief 攻撃区間内の刃の箱に相手が触れていれば、その接触点を求める
	 * @param target 接触を調べる相手
	 * @param position 接触点の格納先（ワールド座標）
	 * @return 今回まだ調べていない姿勢で接触を見つけた場合は true
	 */
	bool TryGetContact(GameObject* target, DirectX::SimpleMath::Vector3& position);
	void DrawDebug(Renderer* renderer) override;
	DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::AI; }

private:
	/** @return 親に付いた有効な Animator。取得できないときは nullptr */
	const Animator* FindAnimator() const;
	std::string mBoneName = "prop_cleaver";
	std::uint64_t mLastSerial = 0;  ///< 振り始め前の姿勢と二重判定を除くための姿勢番号
	bool mWarnedRange = false;
};
