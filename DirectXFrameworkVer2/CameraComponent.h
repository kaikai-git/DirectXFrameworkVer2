#pragma once
#include "Component.h"
#include	<SimpleMath.h>
using namespace DirectX::SimpleMath;

class CameraComponent : public Component
{
private:
	//Transform* camTransform = nullptr;
Matrix		m_ViewMatrix{};

public:
	CameraComponent(GameObject* owner, const int& updateOrder = 100);
	void Awake()override;
	void Draw(Renderer* renderer)override;
	void SetCamera(Renderer* renderere);
};

