#pragma once
#include "Component.h"
#include	<SimpleMath.h>
using namespace DirectX::SimpleMath;
class Transform;
class CameraComponent : public Component
{
	DECLARE_COMPONENT(CameraComponent)

private:
Matrix m_ViewMatrix{};
Matrix m_ProjMatrix{};		//プロジェクション行列
public:
	// SceneViewのフォーカス距離の計算でも同じ値を使うため、射影行列の縦の視野角を公開する
	static constexpr float FieldOfViewDegrees = 45.0f;	//縦の視野角（度）
	static constexpr float NearPlane = 1.0f;			//ニアクリップまでの距離

	CameraComponent(GameObject* owner, const int& updateOrder = 100);
	void Draw(Renderer* renderer)override;
	void SetCamera(Renderer* renderere);


	const Matrix& GetViewMatrix() const { return m_ViewMatrix; }
	const Matrix& GetProjectionMatrix() const { return m_ProjMatrix; }
	//void LoadComponent(const nlohmann::json& compJson) override;
};
