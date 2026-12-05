#include "PingPongMover.h"
#include "System/GameLoop/GameTime.h"
#include "Transform.h"
#include "Physics/MathUtility.h"
#include <algorithm>

using DirectX::SimpleMath::Quaternion;
using DirectX::SimpleMath::Vector3;

PingPongMover::PingPongMover(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterFloatProperty("Distance", "往復距離", mDistance, 0.5f, 0.0f, 1000.0f);
	RegisterFloatProperty("Speed", "速度", mSpeed, 0.5f, 0.0f, 500.0f);
	RegisterBoolProperty("FaceMoveDirection", "進行方向を向く", mFaceMoveDirection);
}

void PingPongMover::StartRuntime()
{
	mTravel = 0.0f;
	mDirectionSign = 1.0f;
	if (!mTransform)
	{
		return;
	}
	mStartPosition = mTransform->GetLocalPosition();
	mStartRotation = mTransform->GetLocalRotation();
	// 歩かせる用途なので、傾いて置かれていても上下へは動かさず、正面を水平面へ投影した向きへ進める。
	mMoveDirection = Vector3::Transform(Vector3::UnitZ, mStartRotation);
	mMoveDirection.y = 0.0f;
	// 真上や真下を向けて置かれていると水平な正面が無いため、ローカルの+Zへ進める。
	if (mMoveDirection.LengthSquared() <= MathUtility::ZeroEpsilon)
	{
		mMoveDirection = Vector3::UnitZ;
	}
	mMoveDirection.Normalize();
}

void PingPongMover::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	const float distance = (std::max)(MathUtility::FiniteOr(mDistance, 0.0f), 0.0f);
	if (!mTransform || distance <= MathUtility::ZeroEpsilon)
	{
		return;
	}

	const float step = (std::max)(MathUtility::FiniteOr(mSpeed, 0.0f), 0.0f) * (std::max)(MathUtility::FiniteOr(deltaTime, 0.0f), 0.0f);
	const float previousSign = mDirectionSign;
	AdvanceTravel(mTravel, mDirectionSign, step, distance);
	mTransform->SetLocalPosition(mStartPosition + mMoveDirection * mTravel);

	if (mFaceMoveDirection && mDirectionSign != previousSign)
	{
		// 戻る間は起点での向きから真上を軸に半回転させ、進む向きを向かせる。
		// 起点の向きの後に回すため、起点で傾けて置いていてもその傾きを保ったまま向きだけが反転する。
		const Quaternion turn = Quaternion::CreateFromAxisAngle(Vector3::UnitY, DirectX::XM_PI);
		mTransform->SetLocalRotation(mDirectionSign > 0.0f ? mStartRotation : mStartRotation * turn);
	}
}

void PingPongMover::AdvanceTravel(float& travel, float& directionSign, float step, float distance)
{
	travel += directionSign * step;
	// 端を越えた分は折り返した向きへ進め、端で一瞬止まらず一定の速さで往復させる。
	if (travel >= distance)
	{
		travel = distance - (travel - distance);
		directionSign = -1.0f;
	}
	else if (travel <= 0.0f)
	{
		travel = -travel;
		directionSign = 1.0f;
	}
	// 1フレームで往復の距離より長く進んだ場合も、経路の外へ出ないよう範囲内へ収める。
	travel = std::clamp(travel, 0.0f, distance);
}
