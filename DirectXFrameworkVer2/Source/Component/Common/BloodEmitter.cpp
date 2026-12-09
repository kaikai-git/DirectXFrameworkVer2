#include "BloodEmitter.h"
#include "CameraComponent.h"
#include "DebugDraw.h"
#include "GameObject.h"
#include "ParticleEmitter.h"
#include "SceneManager.h"
#include "Transform.h"
#include "Physics/MathUtility.h"
#include <algorithm>
#include <imgui.h>

using DirectX::SimpleMath::Vector3;

namespace
{
	// 1回の攻撃で出すパーティクルの数の上限。Inspectorの誤入力で一度に大量のパーティクルを作らないようにする。
	constexpr int MaxBleedCount = 128;
	// 傷口の確認用に表示する球の半径（ワールド単位）。
	constexpr float DebugWoundRadius = 0.3f;
	// Inspectorのボタンで血を出すとき、攻撃してきた側を置く正面の距離。向きだけを使うため、傷口のずれより十分遠ければよい。
	constexpr float DebugAttackerDistance = 10.0f;

	/**
	 * @brief 向きの水平成分を単位ベクトルにする
	 * @param direction 元の向き
	 * @param horizontal 単位ベクトルの格納先。求められない場合は変更しない
	 * @return 水平成分がほぼ0で向きが決まらない場合はfalse
	 */
	bool TryNormalizeHorizontal(Vector3 direction, Vector3& horizontal)
	{
		direction.y = 0.0f;
		if (direction.LengthSquared() <= MathUtility::ZeroEpsilon)
		{
			return false;
		}
		direction.Normalize();
		horizontal = direction;
		return true;
	}
}

BloodEmitter::BloodEmitter(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterVector3Property("WoundOffset", "傷口のオフセット", mWoundOffset, 0.05f, -100.0f, 100.0f);
	RegisterEnumProperty("WoundSpace", "傷口の座標系", mWoundSpace);
	RegisterFloatProperty("UpwardBias", "上方向の偏り", mUpwardBias, 0.05f, 0.0f, 5.0f);
	RegisterFloatProperty("TowardTargetBias", "対象方向への偏り", mTowardTargetBias, 0.05f, 0.0f, 5.0f);
	RegisterFloatProperty("SpreadRadius", "飛散半径", mSpreadRadius, 0.05f, 0.0f, 10.0f);
	RegisterStringProperty("BloodEffect", "血しぶきエフェクト", mBloodEffectName);
	RegisterIntProperty("BloodCount", "血しぶき数", mBloodCount, 1.0f, 0, MaxBleedCount);
	RegisterStringProperty("MistEffect", "血霧エフェクト", mMistEffectName);
	RegisterIntProperty("MistCount", "血霧数", mMistCount, 1.0f, 0, MaxBleedCount);
	RegisterBoolProperty("DrawWound", "傷口描画", mDrawWound);
}

/** @brief 所有者が斬られたとき、攻撃元の位置を使って自身の傷口から出血させる */
void BloodEmitter::Bleed(const GameObject& attacker) const
{
	if (auto* source = attacker.GetTransform()) Bleed(source->GetWorldPosition());
}

void BloodEmitter::Bleed(const Vector3& attackerPosition) const
{
	if (!mTransform)
	{
		return;
	}

	const Vector3 woundPosition = CalculateWoundPosition(attackerPosition);
	// カメラが真下を向いていて傷口が視点の真下に来た場合など、相手への水平の向きが決まらないときは所有者の正面へ向ける。
	const Vector3 sprayDirection = CalculateSprayDirection(
		woundPosition,
		CalculateSprayTarget(attackerPosition),
		mTransform->GetForward(),
		(std::max)(MathUtility::FiniteOr(mUpwardBias, 0.0f), 0.0f),
		(std::max)(MathUtility::FiniteOr(mTowardTargetBias, 0.0f), 0.0f));
	const float spreadRadius = (std::max)(MathUtility::FiniteOr(mSpreadRadius, 0.0f), 0.0f);
	// 傷口はプレイヤーのカプセルの内側にあることが多く、床を探すレイがカプセルの内側から当たると
	// 傷口のすぐ上を床とみなして血が空中で止まるため、自分のColliderを床探しから外す。
	ParticleEmitter::SpawnBurst(mBloodEffectName, woundPosition, sprayDirection, std::clamp(mBloodCount, 0, MaxBleedCount), spreadRadius, mOwner);
	ParticleEmitter::SpawnBurst(mMistEffectName, woundPosition, sprayDirection, std::clamp(mMistCount, 0, MaxBleedCount), spreadRadius, mOwner);
}

Vector3 BloodEmitter::CalculateWoundPosition(const Vector3& attackerPosition) const
{
	if (!mTransform)
	{
		return Vector3::Zero;
	}

	if (Transform* view = FindViewTransform())
	{
		// どこを見ていても画面の同じ場所に出るよう、上下の向きも含めたカメラの回転でずれを回す。
		return view->GetWorldPosition() + Vector3::Transform(mWoundOffset, view->GetWorldRotation());
	}

	const Vector3 origin = mTransform->GetWorldPosition();
	if (mWoundSpace == BloodWoundSpace::FacingAttacker)
	{
		return CalculateFacingWoundPosition(mWoundOffset, origin, attackerPosition, mTransform->GetForward());
	}
	// 鉈が下りる位置が決まっている受け手では、所有者を回してもその面に傷口が付いて回るよう、所有者の回転だけを掛ける。
	// Viewで子にカメラが無い場合も、所有者自身を視点とみなしてここで求める。
	return origin + Vector3::Transform(mWoundOffset, mTransform->GetWorldRotation());
}

Vector3 BloodEmitter::CalculateSprayTarget(const Vector3& attackerPosition) const
{
	if (Transform* view = FindViewTransform())
	{
		return view->GetWorldPosition();
	}
	return attackerPosition;
}

Transform* BloodEmitter::FindViewTransform() const
{
	if (mWoundSpace != BloodWoundSpace::View || !mOwner)
	{
		return nullptr;
	}
	const CameraComponent* camera = mOwner->GetComponentInChildren<CameraComponent>();
	if (!camera || !camera->GetOwner())
	{
		return nullptr;
	}
	return camera->GetOwner()->GetTransform();
}

Vector3 BloodEmitter::CalculateFacingWoundPosition(
	const Vector3& offset,
	const Vector3& origin,
	const Vector3& attackerPosition,
	const Vector3& fallbackForward)
{
	Vector3 forward = Vector3::UnitZ;
	if (!TryNormalizeHorizontal(attackerPosition - origin, forward))
	{
		TryNormalizeHorizontal(fallbackForward, forward);
	}
	// 左手系では上と正面の外積が右になる。正面を攻撃してきた側に取り直した右・上・正面の軸で、ずれをワールド空間へ移す。
	const Vector3 right = Vector3::Up.Cross(forward);
	return origin + right * offset.x + Vector3::Up * offset.y + forward * offset.z;
}

Vector3 BloodEmitter::CalculateSprayDirection(
	const Vector3& woundPosition,
	const Vector3& targetPosition,
	const Vector3& fallbackForward,
	float upwardBias,
	float towardTargetBias)
{
	// 相手への水平の向きだけを使う。上下の差まで含めると、背の高い敵や目線の高さに引っ張られて血が上下へ寄りすぎるため、
	// 高さの成分はUpward Biasだけで決める。
	Vector3 toTarget = Vector3::Zero;
	if (!TryNormalizeHorizontal(targetPosition - woundPosition, toTarget))
	{
		TryNormalizeHorizontal(fallbackForward, toTarget);
	}

	// 強さの比が軸の傾きになるため、合計してから正規化して速さと切り離す。
	Vector3 direction = Vector3::Up * upwardBias + toTarget * towardTargetBias;
	if (direction.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		return Vector3::Up;
	}
	direction.Normalize();
	return direction;
}

void BloodEmitter::DrawDebug(Renderer* renderer)
{
	if (!renderer || !mDrawWound || !mTransform)
	{
		return;
	}
	// Facing Attackerの傷口は攻撃してきた側で変わるため、正面から攻撃されたときの位置を表示する。
	const Vector3 frontAttacker = mTransform->GetWorldPosition() + mTransform->GetForward() * DebugAttackerDistance;
	DebugDraw::AddSphere(CalculateWoundPosition(frontAttacker), DebugWoundRadius, Vector3(0.8f, 0.0f, 0.0f), 12);
}

void BloodEmitter::DebugComponent()
{
	Component::DebugComponent();

	// 血はPlay中にしか出せないため、Edit中は押せないことを無効表示で示す。
	ImGui::BeginDisabled(!SceneManager::GetInstance().IsRuntimeSession());
	if (ImGui::Button("正面から出血") && mTransform)
	{
		// 攻撃を受けるまで待たずに、傷口の位置と血の向きを調整できるよう、正面から攻撃されたものとして出す。
		Bleed(mTransform->GetWorldPosition() + mTransform->GetForward() * DebugAttackerDistance);
	}
	ImGui::EndDisabled();
}
