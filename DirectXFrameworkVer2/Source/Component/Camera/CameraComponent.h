#pragma once
#include "Component.h"
#include	<SimpleMath.h>
using namespace DirectX::SimpleMath;
class Transform;
class CameraComponent : public Component
{
	DECLARE_COMPONENT(CameraComponent)

private:
	//Transform* camTransform = nullptr;
Matrix m_ViewMatrix{};
Matrix m_ProjMatrix{};		//プロジェクション行列
Transform* camTransform = nullptr;
public:
	CameraComponent(GameObject* owner, const int& updateOrder = 100);
	void Start()override;
	void Draw(Renderer* renderer)override;
	void SetCamera(Renderer* renderere);

	nlohmann::json SaveComponent() override;

	const Matrix& GetViewMatrix() const { return m_ViewMatrix; }
	const Matrix& GetProjectionMatrix() const { return m_ProjMatrix; }
	//void LoadComponent(const nlohmann::json& compJson) override;
};

