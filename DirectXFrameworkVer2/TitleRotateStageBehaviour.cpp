#include "TitleRotateStageBehaviour.h"
#include "MeshRenderer.h"
#include "StaticMesh.h"
#include "Transform.h"
#include "GameObject.h"

#include <cmath>

using namespace DirectX::SimpleMath;

TitleRotateStageBehaviour::TitleRotateStageBehaviour(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "TitleRotateStageBehaviour";
}

/**
 * @brief StaticMeshが保持する共通Boundsから回転中心を取得し、頂点走査の重複を避けて初期化する
 */
void TitleRotateStageBehaviour::Start()
{
	transform = mOwner ? mOwner->GetComponent<Transform>() : nullptr;
	if (!transform)
	{
		return;
	}

	mBaseRotationEuler = transform->QuaternionToEuler(transform->GetLocalRotation());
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
	const Matrix scaleRotation = Matrix::CreateScale(transform->GetLocalScale()) * Matrix::CreateFromQuaternion(transform->GetLocalRotation());
	mLastAppliedLocalPosition = transform->GetLocalPosition();
	mPivotPosition = mLastAppliedLocalPosition + Vector3::TransformNormal(mPivotOffset, scaleRotation);
}

/**
 * @brief 外部からの移動を回転中心に反映し、モデルの見た目の中心を軸にY軸回転させる
 * @param deltaTime 前フレームからの経過時間
 */
void TitleRotateStageBehaviour::Update(float deltaTime)
{
	if (!transform)
	{
		return;
	}

	// 前回自身が適用した位置との差分だけを外部移動として扱い、回転補正を移動量に含めない。
	// 両方とも親空間の位置なので、この差分を同じ空間の回転中心へ加えると編集後の位置を維持できる。
	mPivotPosition += transform->GetLocalPosition() - mLastAppliedLocalPosition;

	// 長時間動作しても角度の精度が落ちないよう、累積角を一周の範囲へ収める。
	mElapsedYawRadians = std::fmod(mElapsedYawRadians + rotateSpeed * deltaTime, 6.28318530718f);
	Vector3 rotationEuler = mBaseRotationEuler;
	rotationEuler.y += DirectX::XMConvertToDegrees(mElapsedYawRadians);
	transform->SetLocalRotation(rotationEuler);

	// 回転後の中心ずれ分だけTransformの位置を戻し、頂点境界の中心を同じ場所に保つ。
	const Matrix scaleRotation =
		Matrix::CreateScale(transform->GetLocalScale()) *
		Matrix::CreateFromQuaternion(transform->GetLocalRotation());
	const Vector3 rotatedPivotOffset = Vector3::TransformNormal(mPivotOffset, scaleRotation);
	transform->SetLocalPosition(mPivotPosition - rotatedPivotOffset);
	// 次フレームでは今回の補正後位置を基準にし、外部移動を重複して加算しない。
	mLastAppliedLocalPosition = transform->GetLocalPosition();
}

/**
 * @brief 保存された速度を復元し、速度設定のない旧シーンでは従来の既定値を使用する
 * @param compJson コンポーネントの設定JSON
 */
void TitleRotateStageBehaviour::LoadComponent(const nlohmann::json& compJson)
{
	if (compJson.contains("RotateSpeed"))
	{
		rotateSpeed = compJson.value("RotateSpeed", rotateSpeed);
	}
}

/**
 * @brief シーン保存後も回転設定を再現できるよう、種類と速度をJSONへ書き出す
 * @return 種類・有効状態・ラジアン毎秒の回転速度を含むJSON
 */
nlohmann::json TitleRotateStageBehaviour::SaveComponent()
{
	// 回転中心や累積角は実行時の状態なので保存せず、ロード後のStartでTransformから初期化する。
	return {
		{"Type", componentName},
		{"RotateSpeed", rotateSpeed}
	};
}

/**
 * @brief 回転角をリセットせず、Inspectorから速度と回転方向を調整する
 */
void TitleRotateStageBehaviour::DebugComponent()
{

	ImGui::DragFloat("Rotate Speed (rad/s)", &rotateSpeed, 0.01f, 0.0f, 100.0f);

}
