#include "WeaponHitbox.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "DebugDraw.h"
#include "GameObject.h"
#include "Physics/CollisionMath.h"
#include "SkeletalMeshRenderer.h"
#include "Transform.h"
#include <iostream>

using namespace DirectX::SimpleMath;

WeaponHitbox::WeaponHitbox(GameObject* owner, int updateOrder) : Component(owner, updateOrder)
{
	RegisterStringProperty("BoneName", "追従する骨", mBoneName);
}

const SkeletalMeshRenderer* WeaponHitbox::FindRenderer() const
{
	const GameObject* parent = mOwner->GetParent();
	if (!parent) return nullptr;
	const auto* skin = parent->GetComponent<SkeletalMeshRenderer>();
	return skin && skin->IsEnabled() ? skin : nullptr;
}

/** @brief 親モデルの骨を基準に、Inspectorで編集した箱と攻撃区間を読み取る
 * @details 子のローカル位置・回転・スケールを骨に対する調整値として合成する。
 * 箱は攻撃専用の形状として明示的に使用し、通常の物理問い合わせには登録しない。
 * 同じ描画姿勢の再生時刻を用いることで、シーク中も表示と判定が一致する。
 */
bool WeaponHitbox::TryGetDisplayBox(DirectX::BoundingOrientedBox& box, bool& active) const
{
	active = false;
	const auto* skin = FindRenderer();
	const auto* shape = mOwner->GetComponent<BoxCollider>();
	Matrix boneToWorld;
	if (!IsEnabled() || !mOwner->IsActive() || !shape || !skin ||
		!skin->TryGetPosedNodeWorldMatrix(mBoneName, boneToWorld)) return false;

	const Matrix boxToBone = Matrix::CreateScale(mTransform->GetLocalScale()) *
		Matrix::CreateFromQuaternion(mTransform->GetLocalRotation()) *
		Matrix::CreateTranslation(mTransform->GetLocalPosition());
	const Matrix boxToWorld = boxToBone * boneToWorld;
	box = shape->GetWorldBox(boxToWorld);
	const auto& track = skin->GetPoseRecord().currentClipTime;
	active = track && !track->isLooping && track->hitboxRange &&
		track->hitboxRange->start <= track->clipTime && track->clipTime < track->hitboxRange->end;
	return true;
}

/** @brief 刃と同じ描画姿勢から、遮蔽判定の光線を始める胸の位置を求める */
bool WeaponHitbox::TryGetPosedChest(float modelHeight, Vector3& chest) const
{
	const auto* skin = FindRenderer();
	if (!IsEnabled() || !mOwner->IsActive() || !skin || !skin->GetPoseRecord().serial) return false;
	chest = Vector3::Transform(Vector3(0, modelHeight, 0), skin->GetPoseRecord().modelToWorld);
	return true;
}

/** @brief 攻撃開始時にすでに表示されている姿勢を、新しい振りの判定から除く */
void WeaponHitbox::ResetSwing()
{
	const auto* skin = FindRenderer();
	mLastSerial = skin ? skin->GetPoseRecord().serial : 0;
	mWarnedRange = false;
}

/** @brief 現在の刃の箱と、攻撃対象のカプセルまたは箱との接触点を求める
 * @details 区間内に描画された姿勢を一度だけ使い、フレーム間は補間しない。
 * 相手の形状と重なった位置を、攻撃側の遮蔽・ダメージ判定へ渡す。
 */
bool WeaponHitbox::TryGetContact(GameObject* target, Vector3& position)
{
	DirectX::BoundingOrientedBox blade;
	bool active;
	if (!TryGetDisplayBox(blade, active)) return false;
	const auto& pose = FindRenderer()->GetPoseRecord();
	if (pose.serial == mLastSerial) return false;
	mLastSerial = pose.serial;
	if (!active)
	{
		const auto& track = pose.currentClipTime;
		if (!mWarnedRange && (!track || track->isLooping || !track->hitboxRange))
		{
			std::cerr << "WeaponHitbox: no usable Hitbox interval for this swing\n";
			mWarnedRange = true;
		}
		return false;
	}
	if (!target || !target->IsActive() || target->IsDestroyed()) return false;

	const auto* capsule = target->GetComponent<CapsuleCollider>();
	Vector3 normal;
	if (capsule && capsule->IsEnabled() &&
		CollisionMath::CapsuleOverlapsBox(capsule->GetWorldCapsule(), blade, normal, position)) return true;

	const auto* collider = target->GetComponent<BoxCollider>();
	if (!collider || !collider->IsEnabled()) return false;
	const auto targetBox = collider->GetWorldBox();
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
