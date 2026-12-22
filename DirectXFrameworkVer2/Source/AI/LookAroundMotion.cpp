#include "LookAroundMotion.h"
#include "Physics/MathUtility.h"
#include <cmath>

void LookAroundMotion::Begin(const DirectX::SimpleMath::Vector3& forward)
{
	mElapsedTime = 0.0f;

	// 見回しの基準は水平な向きで持つ。真上・真下を向いていて水平の向きが定まらない場合は、既定の正面を基準にする。
	if (!MathUtility::TryGetHorizontalDirection(forward, mBaseDirection))
	{
		mBaseDirection = DirectX::SimpleMath::Vector3::Forward;
	}
}

DirectX::SimpleMath::Vector3 LookAroundMotion::Update(float deltaTime)
{
	mElapsedTime += deltaTime;

	// sin波により、正面 → 左 → 正面 → 右 → 正面を連続的に繰り返す
	//todo機械的すぎるのでこれは修正する。また、首だけを回転するようにする
	const float phase = DirectX::XM_2PI * (mElapsedTime / mCycleDuration);
	const float angleDegrees = -std::sinf(phase) * mAngleDegrees;
	const float angle = DirectX::XMConvertToRadians(angleDegrees);	//度数法からラジアンへ変換

	const DirectX::SimpleMath::Matrix rotation = DirectX::SimpleMath::Matrix::CreateRotationY(angle);

	return DirectX::SimpleMath::Vector3::TransformNormal(mBaseDirection, rotation);
}
