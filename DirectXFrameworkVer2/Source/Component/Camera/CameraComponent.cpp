#include "CameraComponent.h"
#include "Transform.h"
#include "GameObject.h"
#include <algorithm>
#include <cmath>

CameraComponent::CameraComponent(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
}

void CameraComponent::Draw(Renderer* renderere)
{
	//SetCamera(renderere);

}



//=======================================
//描画処理
//=======================================
void CameraComponent::SetCamera(Renderer* renderere)
{
	// 親子関係を含むワールド座標・回転を取得
	Vector3 pos(0.0f, 0.0f, -10.0f);
	Quaternion camRot = Quaternion::Identity;
	if (mTransform)
	{
		Matrix worldMatrix = mTransform->GetWorldMatrix();
		Vector3 worldScale;
		worldMatrix.Decompose(worldScale, camRot, pos);
	}

	Matrix rotMatrix = Matrix::CreateFromQuaternion(camRot);

	Vector3 forward = Vector3::TransformNormal(Vector3(0.0f, 0.0f, 1.0f), rotMatrix);
	Vector3 up = Vector3::TransformNormal(Vector3(0.0f, 1.0f, 0.0f), rotMatrix);

	// 上書きがある間はTransformを無視し、指定された視点から映す。
	// 上方向をワールドの真上に固定し、敵の視野角を水平面で判定しているのと同じ傾きの無い画面にする。
	if (mHasViewOverride)
	{
		pos = mViewOverride.position;
		forward = mViewOverride.forward;
		up = Vector3::UnitY;
	}

	Vector3 target = pos + forward;

	mViewMatrix = DirectX::XMMatrixLookAtLH(pos, target, up); //左手系

	renderere->SetViewMatrix(&mViewMatrix);

	float aspectRatio = static_cast<float>(renderere->GetWidth()) / static_cast<float>(renderere->GetHeight());	// アスペクト比	 //todo渡し方かんがえる

	float fieldOfView = DirectX::XMConvertToRadians(FieldOfViewDegrees);    // 縦の視野角
	float nearPlane = NearPlane;       // ニアクリップ
	float farPlane = 1000.0f;      // ファークリップ
	// 上書きは水平視野角で指定されるため、このウィンドウのアスペクト比で縦の視野角へ換算する。
	if (mHasViewOverride)
	{
		fieldOfView = CalculateVerticalFov(DirectX::XMConvertToRadians(mViewOverride.horizontalFovDegrees), aspectRatio);
		nearPlane = mViewOverride.nearPlane;
	}

	//プロジェクション行列の生成
	mProjMatrix = DirectX::XMMatrixPerspectiveFovLH(fieldOfView, aspectRatio, nearPlane, farPlane); //左手系
	renderere->SetProjectionMatrix(&mProjMatrix);
}

void CameraComponent::SetViewOverride(const Vector3& position, const Vector3& forward, float horizontalFovDegrees, float nearPlane)
{
	mViewOverride.position = position;
	mViewOverride.forward = forward;
	// 極端に短い視線を渡されても、注視点（視点＋視線）が視点に重なってLookAtの軸が不安定にならないよう、長さを1にそろえる。
	mViewOverride.forward.Normalize();
	mViewOverride.horizontalFovDegrees = (std::min)(horizontalFovDegrees, MaxOverrideHorizontalFovDegrees);
	mViewOverride.nearPlane = nearPlane;
	mHasViewOverride = true;
}

float CameraComponent::CalculateVerticalFov(float horizontalFovRadians, float aspectRatio)
{
	// ニアクリップ面の半分の幅は tan(水平/2)、半分の高さは tan(縦/2) に比例し、その比がアスペクト比になる。
	// そのため tan(縦/2) = tan(水平/2) / アスペクト比 から縦の視野角を逆算する。
	return 2.0f * std::atan(std::tan(horizontalFovRadians * 0.5f) / aspectRatio);
}



//void CameraComponent::LoadComponent(nlohmann::json compJson)
//{
//	
//}
