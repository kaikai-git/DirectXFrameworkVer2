#include "EnemyAttack.h"
#include "WeaponHitbox.h"
#include "CapsuleCollider.h"
#include <iostream>
#include "GameObject.h"
#include "Transform.h"
#include "Interact/IAttackable.h"
#include "Interact/IBreakable.h"
#include "Physics/CollisionMath.h"
#include "Physics/MathUtility.h"
#include "Physics/Physics.h"
#include <algorithm>
#include <cmath>
using DirectX::SimpleMath::Vector3;

namespace
{
	/**
	 * @brief GameObjectの足元の高さを求める
	 *
	 * プレイヤーのようにTransformの原点が足元に無いキャラクターもいるため、
	 * 最初のCapsuleCollider（移動の衝突判定に使うもの）の下端を足元とみなす。カプセルが無い場合は原点の高さを使う。
	 * @param object 足元を求めるGameObject
	 * @param transform objectのTransform
	 * @return 足元のワールド座標の高さ
	 */
	float GetFootHeight(const GameObject& object, Transform& transform)
	{
		if (const CapsuleCollider* capsule = object.GetComponent<CapsuleCollider>())
		{
			const Physics::Capsule worldCapsule = capsule->GetWorldCapsule();
			// bottomは下側の半球の中心なので、半径の分だけ下げた位置が実際の足元になる。
			return worldCapsule.bottom.y - worldCapsule.radius;
		}
		return transform.GetWorldPosition().y;
	}
}

/**
 * @brief 設定値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
EnemyAttack::EnemyAttack(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("AttackRange", "攻撃範囲", mAttackRange, 0.1f, 0.1f, 100.0f);
	RegisterFloatProperty("AttackHeightRange", "攻撃範囲の高低差", mAttackHeightRange, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("AttackPoseTimeout", "攻撃姿勢の停止を待つ秒数", mAttackPoseTimeout, 0.01f, 0.01f, 10.0f);
	RegisterFloatProperty("ChestHeight", "遮蔽判定の胸の高さ（モデル単位）", mChestHeight, 0.1f);
	RegisterGameObjectProperty("ChopTarget", "調理の対象", mChopTarget);

}

void EnemyAttack::StartRuntime()
{
	
	if (!mTransform)
	{
		std::cerr << "EnemyAttack : mTransform is Null " << std::endl;
		return;
	}
//	Transform* targetTransform =  target->GetComponent<Transform>();
}

bool EnemyAttack::IsTargetInRange(GameObject* target) const
{
	if (!target || !mTransform) return false;

	Transform* targetTransform =  target->GetComponent<Transform>();
	if (!targetTransform) return false;

	// プレイヤーの原点は敵の足元より約12高く、原点同士の3D距離では高さの差だけで攻撃範囲を超えてしまう。
	// 届くかどうかは水平距離で判定し、高さは下で足元同士を比べる。
	DirectX::SimpleMath::Vector3 toTarget = targetTransform->GetWorldPosition() - mTransform->GetWorldPosition();
	toTarget.y = 0.0f;
	if (toTarget.LengthSquared() > mAttackRange * mAttackRange) return false;

	// 水平には近くても、床を挟んだ上下の階にいる相手には届かないため攻撃しない。
	const float footHeightDifference = std::abs(GetFootHeight(*target, *targetTransform) - GetFootHeight(*mOwner, *mTransform));
	return footHeightDifference <= mAttackHeightRange;
}

/**
 * @details
 * - 敵とプレイヤーの両方に有効なカプセルがあることを確認する
 * - 移動時に確保する隙間を含めて、両者の接触を判定する
 */
bool EnemyAttack::CheackCanGrabPlayer(const GameObject& target) const
{
	const CapsuleCollider* enemyCollider = mOwner->GetComponent<CapsuleCollider>();
	const CapsuleCollider* playerCollider = target.GetComponent<CapsuleCollider>();

	if (!enemyCollider || !playerCollider)
	{
		const GameObject& missingColliderOwner = enemyCollider ? target : *mOwner;
		std::cerr << "EnemyAttack::CheackCanGrabPlayer: " << missingColliderOwner.GetName()
			<< " にCapsuleColliderがありません。\n";
		return false;
	}

	// PlayerMoverは衝突面の手前で止まるため、既定のスキン幅0.05と丸め誤差を判定用の半径に加える。
	constexpr float ContactMargin = 0.06f;
	Physics::Capsule playerCapsule = playerCollider->GetWorldCapsule();
	playerCapsule.radius += ContactMargin;

	Vector3 normal, position;
	return CollisionMath::CapsuleOverlapsCapsule(enemyCollider->GetWorldCapsule(), playerCapsule, normal, position);
}

GameObject* EnemyAttack::FindAttackRayTarget(const DirectX::SimpleMath::Vector3& position) const
{
	// 足元の高さだとレイが床や段差に当たり、目の高さだと机の天板の上を素通りため
	// 移動用カプセルの下側の半球の中心の高さから飛ばす。カプセルが無い敵は原点より少し上から飛ばす。
	Vector3 origin = mTransform->GetWorldPosition();
	const CapsuleCollider* capsule = mOwner->GetComponent<CapsuleCollider>();
	origin.y = capsule ? capsule->GetWorldCapsule().bottom.y : origin.y + 1.0f;

	//水平にレイを飛ばす。
	const Vector3 offset(position.x - origin.x, 0.0f, position.z - origin.z);
	Vector3 direction;
	// 向け先がほぼ真上や真下にあると水平の向きが決まらないので、何にも当たらなかったことにする。
	if (!MathUtility::TryGetHorizontalDirection(offset, direction))
	{
		return nullptr;
	}

	const Physics::RaycastHit hit = Physics::Raycast({ origin, direction, (std::min)(offset.Length(), mAttackRange) }, mOwner);
	return hit.isHit ? hit.hitObject : nullptr;
}

GameObject* EnemyAttack::FindBlockingBreakable(const DirectX::SimpleMath::Vector3& pursuitPosition) const
{
	// 最初に当たった物だけを見るので、手前に壁などがあれば、その奥の壊せる物は狙わない。
	GameObject* hit = FindAttackRayTarget(pursuitPosition);
	//壊せる物かを判定
	const IBreakable* breakable = IBreakable::Find(hit);

	//壊れた物をもう一度狙わないよう、まだ壊せる物だけを返す。
	return breakable && breakable->CanBreak() ? hit : nullptr;
}

/** @brief 敵の子に設定された武器の判定を取得する */
WeaponHitbox* EnemyAttack::GetWeaponHitbox() const
{
	return mOwner->GetComponentInChildren<WeaponHitbox>();
}

/**
 * @brief 描画された胸から接触点まで遮られていない候補だけを受け付ける
 * @details
 * - この振りで既に命中した場合や、対象または描画姿勢が失われた場合は除外する
 * - 接触点までの有限長の光線で、対象の手前に壁があるか調べる
 * @param target 振りを始めたときに選んだ対象
 * @param hitPosition 対象の表面上にあるワールド座標
 * @return この候補に攻撃を適用できるか
 */
bool EnemyAttack::CanApplyWeaponContact(GameObject* target, const Vector3& hitPosition) const
{
	if (mHasHitThisSwing || !target || target->IsDestroyed() || !target->IsActive()) return false;
	const auto* weapon = GetWeaponHitbox();
	Vector3 chest;
	if (!weapon || !weapon->TryGetPosedChest(mChestHeight, chest)) return false;
	const Vector3 offset = hitPosition - chest;
	const float distance = offset.Length();
	// 始点と終点が一致する場合、その間に遮蔽物は入らず、方向も定義できない。
	if (distance == 0.0f) return true;
	// 光線の長さをワールド単位で測るため方向を単位化し、対象表面の丸め誤差は視認判定と同じ幅だけ許す。
	constexpr float OcclusionTolerance = 0.05f;
	return !Physics::IsOccluded({chest, offset / distance, distance}, mOwner, target, OcclusionTolerance);
}

/**
 * @brief 振り始めに選んだ相手に鉈の命中を適用する
 * @details 遮蔽と二重命中を確認し、対象が攻撃を受け付けた時点でこの一振りを消費する。
 * @param target 刃に触れた攻撃対象
 * @param hitPosition 遮蔽判定に使うワールド空間の接触点
 * @return 対象に攻撃を適用できた場合はtrue
 */
bool EnemyAttack::TryApplyWeaponHit(GameObject* target, const Vector3& hitPosition)
{
	if (!CanApplyWeaponContact(target, hitPosition)) return false;
	auto* receiver = IAttackable::Find(target);
	if (!receiver || !receiver->TryReceiveAttack(*mOwner)) return false;

	mHasHitThisSwing = true;
	return true;
}

void EnemyAttack::OnAnimationEvent(const AnimationEventInfo& info)
{
	if (info.animationEvent.name != ChopEventName)
	{
		return;
	}
	GameObject* target = mChopTarget.Get();
	if (!target || !target->IsActive() || target->IsDestroyed()) return;
	if (auto* receiver = IAttackable::Find(target))
	{
		receiver->TryReceiveAttack(*mOwner);
	}
}
