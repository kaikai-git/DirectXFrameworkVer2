#pragma once
#include "Component.h"
#include <SimpleMath.h>
#include "Render/Light/LightType.h"

class Transform;
/**
 * @brief ライトの設定を行なう
 */
class LightComponent :public Component
{

private:
	Transform* transform = nullptr;
	LightData lightData;

public:
	LightComponent(GameObject* owner, const int& updateOrder = 0);
	~LightComponent() override;

	void Start()override;
	void Update(float deltaTime)override;
	void DebugComponent()override;
	void LoadComponent(const nlohmann::json& compJson)override;       
	nlohmann::json SaveComponent()override;							  
	const LightData& GetLightData() const
	{
		return lightData;
	}
};

