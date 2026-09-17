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
	mPivotPosition = transform->GetLocalPosition() + Vector3::TransformNormal(mPivotOffset, scaleRotation);
}

/**
 * @brief モデルの見た目の中心を保ちながらY軸回転させる
 * @param deltaTime 前フレームからの経過時間
 */
void TitleRotateStageBehaviour::Update(float deltaTime)
{
	if (!transform)
	{
		return;
	}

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
}
