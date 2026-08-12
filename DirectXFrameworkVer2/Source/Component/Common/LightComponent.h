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
	bool mDrawRange = true; //ライトの影響範囲をデバッグ表示するか
	int mDebugSegmentCount = 32; //影響範囲の球を構成する1円あたりの線分数

public:
	LightComponent(GameObject* owner, const int& updateOrder = 0);
	~LightComponent() override;

	void Start()override;
	void Update(float deltaTime)override;
	void DebugComponent()override;
	void DrawDebug(Renderer* renderer)override;
	void LoadComponent(const nlohmann::json& compJson)override;       
	nlohmann::json SaveComponent()override;							  
	const LightData& GetLightData() const
	{
		return lightData;
	}
};

