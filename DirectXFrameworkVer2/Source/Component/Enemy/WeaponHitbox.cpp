#include "WeaponHitbox.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "DebugDraw.h"
#include "GameObject.h"
#include "Physics/CollisionMath.h"
#include "Animation/Animator.h"
#include "Transform.h"
#include <iostream>

using namespace DirectX::SimpleMath;

WeaponHitbox::WeaponHitbox(GameObject* owner, int updateOrder) : Component(owner, updateOrder)
{
	RegisterStringProperty("BoneName", "追従するボーン", mBoneName);
}

const Animator* WeaponHitbox::FindAnimator() const
{
	const GameObject* parent = mOwner->GetParent();
	if (!parent) return nullptr;
	const Animator* animator = parent->GetComponent<Animator>();
	return animator && animator->IsEnabled() ? animator : nullptr;
}

/**
 * @details
 * - 有効な形状と親の最終ポーズがそろっていなければ終了する
 * - 子の配置をボーンへの調整として合成し、攻撃専用の箱をワールド空間に移す
 * - ボーンと同じポーズに記録されたクリップ時刻で攻撃区間を確認する
 */
bool WeaponHitbox::TryGetDisplayBox(DirectX::BoundingOrientedBox& box, bool& active) const
{
	active = false;
	const Animator* animator = FindAnimator();
	const BoxCollider* shape = mOwner->GetComponent<BoxCollider>();
	Matrix boneToWorld;
	if (!IsEnabled() || !mOwner->IsActive() || !shape || !animator ||
		!animator->TryGetNodeWorldMatrix(mBoneName, boneToWorld, true)) return false;

	// 子の配置はボーンに対する調整なので、箱からボーンへ変換してからボーンのワールド行列を掛ける。
	const Matrix boxToBone = Matrix::CreateScale(mTransform->GetLocalScale()) *
		Matrix::CreateFromQuaternion(mTransform->GetLocalRotation()) *
		Matrix::CreateTranslation(mTransform->GetLocalPosition());
	const Matrix boxToWorld = boxToBone * boneToWorld;
	box = shape->GetWorldBox(boxToWorld);
	const std::optional<PosedClipTime>& track = animator->GetPoseRecord().currentClipTime;
	active = track && !track->isLooping && track->hitboxRange &&
		track->hitboxRange->start <= track->clipTime && track->clipTime < track->hitboxRange->end;
	return true;
}

/**
 * @details
 * - 評価済みの姿勢がない場合は終了する
 * - 刃と同じ配置を使って胸の高さをワールド座標へ変換する
 */
bool WeaponHitbox::TryGetPosedChest(float modelHeight, Vector3& chest) const
{
	const Animator* animator = FindAnimator();
	if (!IsEnabled() || !mOwner->IsActive() || !animator || !animator->GetPoseRecord().serial) return false;
	chest = Vector3::Transform(Vector3(0, modelHeight, 0), animator->GetPoseRecord().modelToWorld);
	return true;
}

/**
 * @details
 * - 振り始めの姿勢の番号を記録し、前の振りの姿勢を新しい攻撃の検査対象から外す
 * - 攻撃区間が使えない場合の警告を、この振りで出せるようにする
 */
void WeaponHitbox::ResetSwing()
{
	const Animator* animator = FindAnimator();
	mLastSerial = animator ? animator->GetPoseRecord().serial : 0;
	mWarnedRange = false;
}

/**
 * @details
 * - 新しい姿勢の箱が取れない場合や、攻撃区間外なら終了する
 * - 有効な相手のカプセルを調べ、重なっていれば接触点を返す
 * - 箱の相手と重なっていれば、遮蔽判定に渡す最も近い点を求める
 */
bool WeaponHitbox::TryGetContact(GameObject* target, Vector3& position)
{
	DirectX::BoundingOrientedBox blade;
	bool active;
	if (!TryGetDisplayBox(blade, active)) return false;
	const PoseRecord& pose = FindAnimator()->GetPoseRecord();
	if (pose.serial == mLastSerial) return false;
	mLastSerial = pose.serial;
	if (!active)
	{
		const std::optional<PosedClipTime>& track = pose.currentClipTime;
		if (!mWarnedRange && (!track || track->isLooping || !track->hitboxRange))
		{
			std::cerr << "WeaponHitbox: no usable Hitbox interval for this swing\n";
			mWarnedRange = true;
		}
		return false;
	}
	if (!target || !target->IsActive() || target->IsDestroyed()) return false;

	const CapsuleCollider* capsule = target->GetComponent<CapsuleCollider>();
	Vector3 normal;
	if (capsule && capsule->IsEnabled() &&
		CollisionMath::CapsuleOverlapsBox(capsule->GetWorldCapsule(), blade, normal, position)) return true;

	const BoxCollider* collider = target->GetComponent<BoxCollider>();
	if (!collider || !collider->IsEnabled()) return false;
	const DirectX::BoundingOrientedBox targetBox = collider->GetWorldBox();
	if (!blade.Intersects(targetBox)) return false;
	// 家具のローカル空間で刃の中心に最も近い点を選び、遮蔽光線をそこまでに限定する。
	const Matrix rotation = Matrix::CreateFromQuaternion(Quaternion(targetBox.Orientation));
	const Vector3 center(targetBox.Center), extents(targetBox.Extents);
	const Vector3 local = Vector3::TransformNormal(Vector3(blade.Center) - center, rotation.Transpose());
	Vector3 closest;
	CollisionMath::PointAABBDistanceSquared(local, -extents, extents, &closest);
	position = center + Vector3::TransformNormal(closest, rotation);
	return true;
}

/** @brief 命中判定と同じ箱をEdit・Pauseでも描き、有効なフレームを純赤で示す */
void WeaponHitbox::DrawDebug(Renderer* renderer)
{
	DirectX::BoundingOrientedBox box;
	bool active;
	if (!renderer || !TryGetDisplayBox(box, active)) return;
	const Matrix world = Matrix::CreateFromQuaternion(Quaternion(box.Orientation)) *
		Matrix::CreateTranslation(Vector3(box.Center));
	const Vector3 color = active ? Vector3(1, 0, 0) : Vector3(1, 0.30f, 0.32f);
	const Vector3 size = Vector3(box.Extents) * 2.0f;
	DebugDraw::AddBox(Vector3::Zero, size, world, color);
}
