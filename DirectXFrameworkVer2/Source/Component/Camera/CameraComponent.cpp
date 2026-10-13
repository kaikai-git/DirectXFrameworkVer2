#include "CameraComponent.h"
#include "Transform.h"
#include "GameObject.h"

CameraComponent::CameraComponent(GameObject* owner, const int& updateOrder)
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

	Vector3 target = pos + forward;

	m_ViewMatrix = DirectX::XMMatrixLookAtLH(pos, target, up); //左手系

	renderere->SetViewMatrix(&m_ViewMatrix);

	//プロジェクション行列の生成
	constexpr float fieldOfView = DirectX::XMConvertToRadians(FieldOfViewDegrees);    // 視野角

	float aspectRatio = static_cast<float>(renderere->GetWidth()) / static_cast<float>(renderere->GetHeight());	// アスペクト比	 //todo渡し方かんがえる
	float nearPlane = NearPlane;       // ニアクリップ
	float farPlane = 1000.0f;      // ファークリップ

	//プロジェクション行列の生成
	m_ProjMatrix = DirectX::XMMatrixPerspectiveFovLH(fieldOfView, aspectRatio, nearPlane, farPlane); //左手系
	renderere->SetProjectionMatrix(&m_ProjMatrix);
}



//void CameraComponent::LoadComponent(nlohmann::json compJson)
//{
//	
//}
