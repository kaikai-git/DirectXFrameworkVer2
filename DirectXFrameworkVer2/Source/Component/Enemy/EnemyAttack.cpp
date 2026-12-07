#include "EnemyAttack.h"
#include "WeaponHitbox.h"
#include "CapsuleCollider.h"
#include <iostream>
#include "GameObject.h"
#include "Transform.h"
#include "Player/PlayerHealth.h"
#include "BloodEmitter.h"
#include "Interact/IBreakable.h"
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
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
EnemyAttack::EnemyAttack(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("AttackRange", "攻撃範囲", mAttackRange, 0.1f, 0.1f, 100.0f);
	RegisterFloatProperty("AttackHeightRange", "攻撃範囲の高低差", mAttackHeightRange, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("AttackDuration", "攻撃時間 (秒)", mAttackDuration, 0.01f, 0.01f, 10.0f);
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
	const float footHeightDifference =
		std::abs(GetFootHeight(*target, *targetTransform) - GetFootHeight(*mOwner, *mTransform));
	return footHeightDifference <= mAttackHeightRange;
}

GameObject* EnemyAttack::FindAttackRayTarget(const DirectX::SimpleMath::Vector3& position) const
{
	// 足元の高さだとレイが床や段差に当たり、目の高さだと机の天板の上を素通りため
	// 移動用カプセルの下側の半球の中心の高さから飛ばす。カプセルが無い敵は原点より少し上から飛ばす。
	Vector3 origin = mTransform->GetWorldPosition();
	const auto* capsule = mOwner->GetComponent<CapsuleCollider>();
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

/**
 * @brief 選んだ家具を、刃がその表面に届いたときだけ壊す
 * @details
 * - 遮られた接触や既に壊れた対象は消費せず、次の標本を試せるようにする
 * - 家具が破壊を受け付けたときだけこの振りを命中済みにする
 * @param target 振りの開始時に選んだ家具
 * @param hitPosition 家具表面の接触点
 * @return この振りで家具を壊したか
 */
bool EnemyAttack::TryApplyWeaponBreak(GameObject* target, const Vector3& hitPosition)
{
	if (!CanApplyWeaponContact(target, hitPosition)) return false;
	auto* breakable = IBreakable::Find(target);
	if (!breakable || !breakable->CanBreak() || !breakable->TryBreak(mOwner)) return false;
	mHasHitThisSwing = true;
	return true;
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
	const auto* weapon = mOwner->GetComponentInChildren<WeaponHitbox>();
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
 * @brief 遮られていない鉈の接触で、生存中のプレイヤーに一振り一度だけ傷を負わせる
 * @details
 * - 壁に遮られた候補は消費せず、同じ振りの後続の接触を試せるようにする
 * - ダメージと傷口からの出血を一緒に発生させる
 * @param target 接触したプレイヤー
 * @param hitPosition カプセル上の接触点
 * @return ダメージを与えたか
 */
bool EnemyAttack::TryApplyWeaponHit(GameObject* target, const Vector3& hitPosition)
{
	if (!CanApplyWeaponContact(target, hitPosition)) return false;
	PlayerHealth* health = target->GetComponent<PlayerHealth>();
	if (!health || health->IsDead()) return false;
	mHasHitThisSwing = true;
	health->TakeDamage();
	MakeTargetBleed(target);
	return true;
}

void EnemyAttack::MakeTargetBleed(GameObject* target) const
{
	if (!target || !mTransform)
	{
		return;
	}
	if (const BloodEmitter* blood = target->GetComponent<BloodEmitter>())
	{
		blood->Bleed(mTransform->GetWorldPosition());
	}
}

void EnemyAttack::OnAnimationEvent(const AnimationEventInfo& info)
{
	if (info.animationEvent.name != ChopEventName)
	{
		return;
	}
	MakeTargetBleed(mChopTarget.Get());
}
