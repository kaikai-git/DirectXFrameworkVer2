#include "TitleRotateStageBehaviour.h"
#include "System/GameLoop/GameTime.h"
#include "MeshRenderer.h"
#include "StaticMesh.h"
#include "Transform.h"
#include "GameObject.h"

#include <DirectXMath.h>
#include <cmath>
#include <imgui.h>

using namespace DirectX::SimpleMath;

/**
 * @brief 設定値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
TitleRotateStageBehaviour::TitleRotateStageBehaviour(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 保存済みのシーンの値を変えないよう、JSONには従来どおりラジアン/秒で保存する。
	RegisterFloatProperty("RotateSpeed", "回転速度 (rad/秒)", mRotateSpeed, 0.01f, 0.0f, 0.0f, PropertyFlags::Serialize);

	// ラジアンでは回る速さを思い浮かべにくいため、Inspectorでは度/秒で表示・編集し、内部ではラジアン/秒に戻して持つ。
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			float degreesPerSecond = DirectX::XMConvertToDegrees(mRotateSpeed);
			if (ImGui::DragFloat("回転速度 (度/秒)", &degreesPerSecond, 0.5f))
			{
				mRotateSpeed = DirectX::XMConvertToRadians(degreesPerSecond);
			}
			ImGui::SetItemTooltip("RotateSpeed");
		});

}

/**
 * @brief StaticMeshが保持する共通Boundsから回転中心を取得し、頂点走査の重複を避けて初期化する
 */
void TitleRotateStageBehaviour::StartRuntime()
{
	if (!mTransform)
	{
		return;
	}

	mBaseRotationEuler = mTransform->QuaternionToEuler(mTransform->GetLocalRotation());
	mPivotOffset = Vector3::Zero;

	MeshRenderer* meshRenderer = mOwner->GetComponent<MeshRenderer>();
	std::shared_ptr<StaticMesh> staticMesh = meshRenderer ? meshRenderer->GetStaticMesh() : nullptr;
	if (staticMesh && staticMesh->GetBounds().IsValid())
	{
		const MeshBounds& bounds = staticMesh->GetBounds();

		// モデル原点に依存しない回転軸として、保存済みBoundsの中心を使う。
		mPivotOffset = bounds.GetCenter();
	}

	// Transformと同じScale→Rotation順で中心を親空間へ移し、回転中も固定する位置を記録する。
	const Matrix scaleRotation = Matrix::CreateScale(mTransform->GetLocalScale()) * Matrix::CreateFromQuaternion(mTransform->GetLocalRotation());
	mLastAppliedLocalPosition = mTransform->GetLocalPosition();
	mPivotPosition = mLastAppliedLocalPosition + Vector3::TransformNormal(mPivotOffset, scaleRotation);
}

/**
 * @brief 外部からの移動を回転中心に反映し、モデルの見た目の中心を軸にY軸回転させる
 */
void TitleRotateStageBehaviour::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	if (!mTransform)
	{
		return;
	}

	// 前回自身が適用した位置との差分だけを外部移動として扱い、回転補正を移動量に含めない。
	// 両方とも親空間の位置なので、この差分を同じ空間の回転中心へ加えると編集後の位置を維持できる。
	mPivotPosition += mTransform->GetLocalPosition() - mLastAppliedLocalPosition;

	// 長時間動作しても角度の精度が落ちないよう、累積角を一周の範囲へ収める。
	mElapsedYawRadians = std::fmod(mElapsedYawRadians + mRotateSpeed * deltaTime, 6.28318530718f);
	Vector3 rotationEuler = mBaseRotationEuler;
	rotationEuler.y += DirectX::XMConvertToDegrees(mElapsedYawRadians);
	mTransform->SetLocalRotation(rotationEuler);

	// 回転後の中心ずれ分だけTransformの位置を戻し、頂点境界の中心を同じ場所に保つ。
	const Matrix scaleRotation =
		Matrix::CreateScale(mTransform->GetLocalScale()) *
		Matrix::CreateFromQuaternion(mTransform->GetLocalRotation());
	const Vector3 rotatedPivotOffset = Vector3::TransformNormal(mPivotOffset, scaleRotation);
	mTransform->SetLocalPosition(mPivotPosition - rotatedPivotOffset);
	// 次フレームでは今回の補正後位置を基準にし、外部移動を重複して加算しない。
	mLastAppliedLocalPosition = mTransform->GetLocalPosition();
}
