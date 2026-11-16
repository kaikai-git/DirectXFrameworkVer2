#include "EnemyAttack.h"
#include "CapsuleCollider.h"
#include "GameObject.h"
#include "Transform.h"
#include "Player/PlayerHealth.h"
#include "CameraComponent.h"
#include "ParticleEmitter.h"
#include "Physics/MathUtility.h"
#include <algorithm>
#include <cmath>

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
	RegisterStringProperty("HitBloodEffect", "Hit Blood Effect", mHitBloodEffectName);
	RegisterIntProperty("HitBloodCount", "Hit Blood Count", mHitBloodCount, 1.0f, 0, 128);
	RegisterStringProperty("HitMistEffect", "Hit Mist Effect", mHitMistEffectName);
	RegisterIntProperty("HitMistCount", "Hit Mist Count", mHitMistCount, 1.0f, 0, 128);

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
	SpawnHitBlood(target);
	return true;
}

void EnemyAttack::SpawnHitBlood(GameObject* target) const
{
	Transform* targetTransform = target ? target->GetTransform() : nullptr;
	if (!targetTransform || !mTransform)
	{
		return;
	}

	// 視点から敵の方向へこの距離だけ離した所から出す。近すぎると粒がカメラのすぐ前を横切って画面を覆い、遠すぎると小さくて見落とす。
	constexpr float HitBloodForwardDistance = 3.0f;
	// 目線からこの高さだけ下げた所から出す。縦の視野角の半分（22.5度）より浅い角度に収め、出た瞬間から視界の下側に映るようにする。
	constexpr float HitBloodDropHeight = 1.0f;
	// 噴き上げる向きを敵の方へ傾ける割合。プレイヤー側へ傾けると粒がカメラを突き抜け、近くを通る粒が画面いっぱいに広がるため、
	// 体から離れていく向きにする。
	constexpr float HitBloodForwardBias = 0.3f;
	// 出す位置を散らす球の半径。1点から出すと血が細い噴水のようにそろって見えるため、傷口ほどの広がりを持たせる。
	constexpr float HitBloodSpreadRadius = 0.3f;

	DirectX::SimpleMath::Vector3 eye = targetTransform->GetWorldPosition();
	if (const CameraComponent* camera = target->GetComponentInChildren<CameraComponent>())
	{
		if (Transform* cameraTransform = camera->GetOwner()->GetTransform())
		{
			eye = cameraTransform->GetWorldPosition();
		}
	}

	// 高さの差で上下に傾くと出す位置が床や天井へ寄るため、敵の方向は水平面で求める。
	DirectX::SimpleMath::Vector3 toEnemy = mTransform->GetWorldPosition() - eye;
	toEnemy.y = 0.0f;
	if (toEnemy.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		// 敵と視点が真上下に重なって向きが決まらない場合は、プレイヤーの正面へ出す。
		toEnemy = targetTransform->GetForward();
		toEnemy.y = 0.0f;
		if (toEnemy.LengthSquared() <= MathUtility::ZeroEpsilon)
		{
			toEnemy = DirectX::SimpleMath::Vector3::UnitZ;
		}
	}
	toEnemy.Normalize();

	const DirectX::SimpleMath::Vector3 origin = eye + toEnemy * HitBloodForwardDistance - DirectX::SimpleMath::Vector3::Up * HitBloodDropHeight;
	const DirectX::SimpleMath::Vector3 sprayDirection = DirectX::SimpleMath::Vector3::Up + toEnemy * HitBloodForwardBias;
	ParticleEmitter::SpawnBurst(mHitBloodEffectName, origin, sprayDirection, mHitBloodCount, HitBloodSpreadRadius);
	ParticleEmitter::SpawnBurst(mHitMistEffectName, origin, sprayDirection, mHitMistCount, HitBloodSpreadRadius);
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
