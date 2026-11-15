#include "EnemyTouch.h"
#include "Transform.h"

using DirectX::SimpleMath::Vector3;

namespace
{
	// 長さの二乗がこれ以下の水平ベクトルは向きを決められないとみなす。正規化すると向きが定まらず、NaNや極端な値になるため。
	constexpr float DirectionLengthSquaredEpsilon = 0.000001f;
}

EnemyTouch::EnemyTouch(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
}

void EnemyTouch::OnTouched(const TouchEvent& touchEvent)
{
	// 速度の逆向きは物が飛んできた方向、つまり投げた相手のいる方向を指す。
	// 当たった位置から求めると体の中心付近に当たったときに向きが不安定になるため、こちらを優先する。
	// 敵は水平にしか振り向かないので、上下の成分は捨てる。
	Vector3 direction = -touchEvent.velocity;
	direction.y = 0.0f;

	// プレイヤーが体を押し当てた場合や、真上から落ちてきた物のように水平の速度が無い場合は、
	// 自分の位置から見て相手がどちら側に居るかを向きとする。
	if (direction.LengthSquared() <= DirectionLengthSquaredEpsilon && mTransform)
	{
		direction = touchEvent.position - mTransform->GetWorldPosition();
		direction.y = 0.0f;
	}

	// それでも向きが決まらない（真上から体の中心へ落ちた）場合はゼロのまま渡し、向きを変えずに接触だけを伝える。
	if (direction.LengthSquared() > DirectionLengthSquaredEpsilon)
	{
		direction.Normalize();
	}
	else
	{
		direction = Vector3::Zero;
	}

	mLastTouchDirection = direction;
	mLastTouchPosition = touchEvent.position;
	mHasNewTouch = true;
}

bool EnemyTouch::ConsumeLastTouch(Vector3& outDirection, Vector3& outPosition)
{
	if (!mHasNewTouch)
	{
		return false;
	}

	outDirection = mLastTouchDirection;
	outPosition = mLastTouchPosition;
	mHasNewTouch = false;

	return true;
}
