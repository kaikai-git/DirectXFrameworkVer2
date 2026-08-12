#pragma once


#include <SimpleMath.h>
#include "LightType.h"

class Scene;

/**
 * @brief シーン内のライトを収集・選択するシングルトンクラス
 */
class LightManager
{
private:
	LightManager();
	~LightManager();

	DirectX::SimpleMath::Vector3 mAmbientColor{ 0.05f, 0.05f, 0.07f };
	float mAmbientIntensity = 1.0f;
public:
	LightManager(const LightManager&) = delete;
	LightManager& operator = (const LightManager&) = delete;

	static LightManager& GetInstance()
	{
		static LightManager instance;
		return instance;
	}

	void DebugWindow();
	LightConstantBuffer BuildLightBuffer(const Scene& scene) const;

	const DirectX::SimpleMath::Vector3& GetAmbientColor() const { return mAmbientColor; }
	float GetAmbientIntensity() const { return mAmbientIntensity; }

};

