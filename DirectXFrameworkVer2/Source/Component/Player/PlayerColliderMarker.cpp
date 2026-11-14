#include "PlayerColliderMarker.h"
#include "Collider.h"
#include "CapsuleCollider.h"
#include "GameObject.h"
#include "Player/PlayerMover.h"
#include <Transform.h>
#include <algorithm>
#include <cmath>
#include <iterator>

using DirectX::SimpleMath::Matrix;
using DirectX::SimpleMath::Vector3;

namespace
{
	// 足元から立ち姿勢の視点までの高さがこれ以下だと、しゃがみの比率を求める割り算が不安定になるため姿勢を反映しない。
	constexpr float MinStandingEyeHeight = 0.0001f;

	/**
	 * @brief 子孫のローカル空間から祖先のローカル空間へ座標を移す行列を、親をたどって求める
	 *
	 * ワールド行列を経由すると、プレイヤーの移動や回転のたびに大きな座標同士の差を取ることになり、誤差が入りやすい。
	 * 親子間のローカル行列だけを掛け合わせ、プレイヤーとマーカーの相対配置だけを求める。
	 * @param from 変換元の空間を持つTransform
	 * @param ancestor 変換先の空間を持つ祖先のTransform
	 * @return fromのローカル座標をancestorのローカル座標へ移す行列
	 */
	Matrix CalculateToAncestorMatrix(const Transform* from, const Transform* ancestor)
	{
		Matrix result = Matrix::Identity;
		for (const Transform* current = from; current && current != ancestor; current = current->GetParent())
		{
			// Transform::GetWorldMatrixと同じScale→Rotation→Translationの順で合成し、
			// 行ベクトルの規約に合わせて子の行列へ親側の行列を右から掛けていく。
			result *= Matrix::CreateScale(current->GetLocalScale()) *
				Matrix::CreateFromQuaternion(current->GetLocalRotation()) *
				Matrix::CreateTranslation(current->GetLocalPosition());
		}
		return result;
	}
}

PlayerColliderMarker::PlayerColliderMarker(GameObject* owner, const int& updateOrder)
	:Component(owner,updateOrder)
{

}


void PlayerColliderMarker::StartRuntime()
{
	// しゃがみ状態はPlayerMoverだけが管理するため、親をたどって参照し、マーカー側では状態を重複して持たない。
	mPlayerMover = nullptr;
	for (Transform* current = mTransform; current && !mPlayerMover; current = current->GetParent())
	{
		GameObject* currentObject = current->GetOwner();
		mPlayerMover = currentObject ? currentObject->GetComponent<PlayerMover>() : nullptr;
	}
	if (!mPlayerMover)
	{
		return;
	}

	// しゃがみでは移動用カプセルの底面を固定して高さを変えるため、PlayerAnimatorと同じく保存形状の底面を足元とする。
	// PlayerMoverが高さを変えるのは最初のCapsuleColliderなので、同じものを参照する。
	const CapsuleCollider* capsule = mPlayerMover->GetOwner()->GetComponent<CapsuleCollider>();
	mFloorHeight = capsule ? capsule->GetCenter().y - capsule->GetHeight() * 0.5f : 0.0f;

	// まだ立ち姿勢のうちに回収し、シーンから読み込んだ配置を各マーカーの基準として記録させる。
	CollectCollider();
}

void PlayerColliderMarker::UpdateRuntime(float deltaTime)
{
	// 判定側が回収しないフレームでも、デバッグ表示されるマーカーを姿勢に追従させる。
	CollectCollider();
}

void PlayerColliderMarker::CollectCollider()
{
	mChildCols = mTransform->GetComponentsInChildren<Collider>();
	ApplyCrouchPose();
}

void PlayerColliderMarker::ApplyCrouchPose()
{
	// 実行開始前はPlayerMoverを解決していないため、Edit中に保存対象の配置を書き換えない。
	if (!mPlayerMover || !mTransform)
	{
		return;
	}

	// 足元は姿勢によらず固定されるため、足元から視点までの高さの比を体全体の縮み具合として扱う。
	// PlayerAnimatorもこの視点の高さに合わせて体のモデルを置くため、見た目の体とマーカーの位置がそろう。
	const float standingEyeHeight = mPlayerMover->GetStandingHeight() - mFloorHeight;
	const float crouchedEyeHeight = mPlayerMover->GetSquatHeight() - mFloorHeight;
	float heightRate = 1.0f;
	if (standingEyeHeight > MinStandingEyeHeight)
	{
		// 視点が足元より下になる設定でもマーカーが床下へ反転しないよう、比率は0で止める。
		const float crouchedRate = (std::max)(crouchedEyeHeight / standingEyeHeight, 0.0f);
		// GetCrouchAmountは視点の実際の高さから求めた進行率なので、遷移の途中や立ち上がりの中断でも視点と同じ割合で補間できる。
		// 立位では厳密に0、しゃがみ切ると1を返し、std::lerpは両端で端点そのものを返すため、立ち姿勢では比率が厳密に1になる。
		heightRate = std::lerp(1.0f, crouchedRate, mPlayerMover->GetCrouchAmount());
	}

	// マーカーのローカル座標はこのコンポーネントの空間にあり、足元と視点の高さはプレイヤーの空間にある。
	// 両者の間に回転・拡大・オフセットがあっても高さを正しく比べられるよう、相対行列で行き来する。
	Transform* playerTransform = mPlayerMover->GetOwner()->GetTransform();
	const Matrix markerToPlayer = CalculateToAncestorMatrix(mTransform, playerTransform);
	const Matrix playerToMarker = markerToPlayer.Invert();

	for (Collider* collider : mChildCols)
	{
		GameObject* markerObject = collider ? collider->GetOwner() : nullptr;
		Transform* markerTransform = markerObject ? markerObject->GetTransform() : nullptr;
		if (!markerTransform)
		{
			continue;
		}

		auto pose = std::find_if(mMarkerPoses.begin(), mMarkerPoses.end(),
			[markerTransform](const MarkerPose& candidate) { return candidate.transform == markerTransform; });
		// 初めて見つけたマーカーは、その時点の配置を立ち姿勢の基準として記録する。
		// 実行開始時は必ず立ち姿勢で回収するため、シーンに保存された配置がそのまま基準になる。
		if (pose == mMarkerPoses.end())
		{
			mMarkerPoses.push_back({ markerTransform, markerTransform->GetLocalPosition() });
			pose = std::prev(mMarkerPoses.end());
		}

		// 足元からの高さを比率で縮めた分だけ、プレイヤーの上方向へ動かす。
		// 移動量を (比率 - 1) × 足元からの高さ で求めるため、立ち姿勢では移動量が厳密に0になり、保存された配置へ誤差なく戻る。
		const Vector3 standingInPlayer = Vector3::Transform(pose->standingLocalPosition, markerToPlayer);
		const float verticalOffset = (heightRate - 1.0f) * (standingInPlayer.y - mFloorHeight);
		// 移動量は向きと長さだけを持つため、平行移動を含めずにマーカーの空間へ戻す。
		const Vector3 localOffset = Vector3::TransformNormal(Vector3(0.0f, verticalOffset, 0.0f), playerToMarker);
		markerTransform->SetLocalPosition(pose->standingLocalPosition + localOffset);
	}
}
