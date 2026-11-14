#include "PlayerColliderMarker.h"
#include "Collider.h"
#include "CapsuleCollider.h"
#include "GameObject.h"
#include "Player/PlayerMover.h"
#include <Transform.h>
#include <algorithm>
#include <cmath>

using DirectX::SimpleMath::Vector3;

namespace
{
	// 足元から立ち姿勢の視点までの高さがこれ以下だと、しゃがみの比率を求める割り算が不安定になるため姿勢を反映しない。
	constexpr float MinStandingEyeHeight = 0.0001f;
}

PlayerColliderMarker::PlayerColliderMarker(GameObject* owner, const int& updateOrder)
	:Component(owner,updateOrder)
{

}


void PlayerColliderMarker::StartRuntime()
{
	mPlayerMover = nullptr;
	mStandingLocalPositions.clear();
	Transform* parent = mTransform->GetParent();
	if (parent && parent->GetOwner())
	{
		mPlayerMover = parent->GetOwner()->GetComponent<PlayerMover>();
	}
	if (!mPlayerMover)
	{
		return;
	}

	// しゃがみでは移動用カプセルの底面を固定して高さを変えるため、PlayerAnimatorと同じく保存形状の底面を足元とする。
	const CapsuleCollider* capsule = mPlayerMover->GetOwner()->GetComponent<CapsuleCollider>();
	if (capsule)
	{
		mFloorHeight = capsule->GetCenter().y - capsule->GetHeight() * 0.5f;
	}
	else
	{
		mFloorHeight = 0.0f;
	}

	// 実行開始時はまだ立ち姿勢なので、シーンから読み込んだ配置を各マーカーの基準として記録する。
	// GameObjectのStartRuntimeは1回の実行につき1度だけ呼ばれるため、しゃがみ中に基準を取り直すことはない。
	for (Collider* collider : mTransform->GetComponentsInChildren<Collider>())
	{
		GameObject* markerObject = collider->GetOwner();
		mStandingLocalPositions[markerObject->GetUUID()] = markerObject->GetTransform()->GetLocalPosition();
	}
}

void PlayerColliderMarker::UpdateRuntime(float deltaTime)
{
	// 判定側が回収しないフレームでも、デバッグ表示されるマーカーを姿勢に追従させる。
	ApplyCrouchPose();
}

void PlayerColliderMarker::CollectCollider()
{
	// 実行中にInspectorからマーカーやColliderを削除されても解放済みのColliderを判定側へ渡さないよう、
	// 開始時の一覧を使い回さず、呼ばれるたびに現在の子から取得し直す。
	mChildCols = mTransform->GetComponentsInChildren<Collider>();
	ApplyCrouchPose();
}

void PlayerColliderMarker::ApplyCrouchPose()
{
	// 実行開始前はPlayerMoverを解決していないため、Edit中に保存対象の配置を書き換えない。
	if (!mPlayerMover)
	{
		return;
	}

	// 足元は姿勢によらず固定されるため、足元から視点までの高さの比を体全体の縮み具合として扱う。
	const float standingEyeHeight = mPlayerMover->GetStandingHeight() - mFloorHeight;
	const float crouchedEyeHeight = mPlayerMover->GetSquatHeight() - mFloorHeight;
	float heightRate = 1.0f;
	if (standingEyeHeight > MinStandingEyeHeight)
	{
		// 視点が足元より下になる設定でもマーカーが床下へ反転しないよう、比率は0で止める。
		const float crouchedRate = (std::max)(crouchedEyeHeight / standingEyeHeight, 0.0f);
		heightRate = std::lerp(1.0f, crouchedRate, mPlayerMover->GetCrouchAmount());
	}

	for (Transform* markerTransform : mTransform->GetChildren())
	{
		const auto standing = mStandingLocalPositions.find(markerTransform->GetOwner()->GetUUID());
		// 実行開始時に記録していない子は、Colliderを持たないマーカー以外の子か、
		// 実行中に追加されて立ち姿勢の配置が分からない子なので動かさない。
		if (standing == mStandingLocalPositions.end())
		{
			continue;
		}

		
		Vector3 position = standing->second;
		position.y += (heightRate - 1.0f) * (position.y - mFloorHeight);
		markerTransform->SetLocalPosition(position);
	}
}
