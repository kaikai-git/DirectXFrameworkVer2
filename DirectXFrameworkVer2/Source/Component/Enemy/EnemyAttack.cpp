#include "EnemyAttack.h"
#include "CapsuleCollider.h"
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
	RegisterFloatProperty("AttackRange", "Attack Range", mAttackRange, 0.1f, 0.1f, 100.0f);
	RegisterFloatProperty("AttackHeightRange", "Attack Height Range", mAttackHeightRange, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("AttackDuration", "Attack Duration", mAttackDuration, 0.01f, 0.01f, 10.0f);
	RegisterFloatProperty("HitTiming", "HitTiming", mHitTiming, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterGameObjectProperty("ChopTarget", "Chop Target", mChopTarget);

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

bool EnemyAttack::TryBreakTarget(GameObject* target, const DirectX::SimpleMath::Vector3& aimPosition) const
{
	// 振り上げている間に壊す物が消されていれば、targetはnullptrになり、何も見つからない。
	IBreakable* breakable = IBreakable::Find(target);

	//攻撃を始めてから振り下ろすまでの間に、別の物が間に入っていれば届かないので、選んだときと同じ向きで調べ直す。
	return breakable && breakable->CanBreak() && FindAttackRayTarget(aimPosition) == target && breakable->TryBreak(mOwner);
}

/**
 * @brief ターゲットに攻撃を行ってみる
 *
 * @param target
 * @return 
 */
bool EnemyAttack::TryHit(GameObject* target) const
{
	if (!IsTargetInRange(target)) return false;
	PlayerHealth* health = target->GetComponent<PlayerHealth>();
	if (!health || health->IsDead()) return false;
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

/**
 * @brief 共通設定と、現在の攻撃時間に依存するヒット時刻の編集を行う
 */
void EnemyAttack::DebugComponent()
{
	Component::DebugComponent();
	// ヒット時刻が攻撃の終了より後にならないよう、現在の攻撃時間を上限にする。
	ImGui::DragFloat("Hit Timing", &mHitTiming, 0.01f, 0.0f, mAttackDuration);
	mHitTiming = std::clamp(mHitTiming, 0.0f, mAttackDuration);
}

/**
 * @brief 攻撃時間の読込後に依存するヒット時刻の上限を補正する
 * @param compJson 読込元のComponent設定
 */
void EnemyAttack::LoadComponent(const nlohmann::json& compJson)
{
	Component::LoadComponent(compJson);
	// 攻撃時間を読み込んだ後で、ヒット時刻の依存制約を解決する。
	mHitTiming = std::clamp(mHitTiming, 0.0f, mAttackDuration);
}
