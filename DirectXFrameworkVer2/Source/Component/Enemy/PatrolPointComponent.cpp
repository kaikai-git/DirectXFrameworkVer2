#include "PatrolPointComponent.h"
#include "GameObject.h"
#include "Transform.h"
#include "DebugDraw.h"
#include "Debugger.h"

using DirectX::SimpleMath::Vector3;

namespace
{
	constexpr float MarkerRadius = 1.5f;		//地点を示す円の半径
	constexpr float FacingLineLength = 4.0f;	//正面方向を示す線の長さ
	// 床と同じ高さに描くと床の面と重なってちらつくため、少し浮かせる。
	constexpr float MarkerHeightOffset = 0.3f;
}

PatrolPointComponent::PatrolPointComponent(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterFloatProperty("WaitTime", "Wait Time (sec)", mWaitTime, 0.1f, 0.0f, 600.0f);
	RegisterBoolProperty("PatrolEnabled", "Use For Patrol", mIsPatrolEnabled);
}

bool PatrolPointComponent::IsUsable() const
{
	return mIsPatrolEnabled && mIsEnabled && mOwner && mOwner->IsActive() && !mOwner->IsDestroyed();
}

Vector3 PatrolPointComponent::GetPosition() const
{
	return mTransform ? mTransform->GetWorldPosition() : Vector3::Zero;
}

Vector3 PatrolPointComponent::GetFacingDirection() const
{
	return mTransform ? mTransform->GetForward() : Vector3::UnitZ;
}

void PatrolPointComponent::DrawDebug(Renderer* renderer)
{
	if (!renderer || !mTransform || !Debugger::GetInstance().mIsDebug)
	{
		return;
	}

	// 巡回地点は配置のための目印なので、プレイヤーが見るGameViewには出さない。
	if (DebugDrawSettings::IsDrawingView(DebugView::Game))
	{
		return;
	}

	// 巡回に使わない設定の地点は灰色にし、経路から飛ばされることを配置中に見分けられるようにする。
	const Vector3 color = mIsPatrolEnabled ? Vector3(0.2f, 0.8f, 1.0f) : Vector3(0.5f, 0.5f, 0.5f);
	const Vector3 position = GetPosition();
	DebugDraw::AddCircle(position, MarkerRadius, color, 16, MarkerHeightOffset);

	// 到着した敵はこの方向を向くので、Transformの回転がどちらを指しているかを線で示す。
	Vector3 facing = GetFacingDirection();
	facing.y = 0.0f;
	const Vector3 lineStart = position + Vector3::Up * MarkerHeightOffset;
	DebugDraw::AddLine({ lineStart, lineStart + facing * FacingLineLength, color });
}
