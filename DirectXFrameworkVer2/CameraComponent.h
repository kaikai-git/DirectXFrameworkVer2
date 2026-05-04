#pragma once
#include "Component.h"
#include	<SimpleMath.h>
using namespace DirectX::SimpleMath;
class Transform;
class CameraComponent : public Component
{
private:
	//Transform* camTransform = nullptr;
Matrix		m_ViewMatrix{};
Transform* camTransform = nullptr;
public:
	CameraComponent(GameObject* owner, const int& updateOrder = 100);
	void Start()override;
	void Draw(Renderer* renderer)override;
	void SetCamera(Renderer* renderere);

	nlohmann::json SaveComponent() override;
	//void LoadComponent(const nlohmann::json& compJson) override;
};

