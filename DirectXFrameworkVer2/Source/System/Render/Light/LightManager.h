#pragma once


#include <SimpleMath.h>
#include <filesystem>
#include <string>
#include <vector>
#include "LightType.h"
#include "ShadowTypes.h"

class LightComponent;
class GameObject;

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
	std::filesystem::path mFilePath{ "assets/Data/Lighting/LightSettings.json" };
	std::string mLastFileResult;
	std::vector<LightComponent*> mLightComponents;
public:
	LightManager(const LightManager&) = delete;
	LightManager& operator = (const LightManager&) = delete;

	static LightManager& GetInstance()
	{
		static LightManager instance;
		return instance;
	}
	float CalculateIllumination(
		const DirectX::SimpleMath::Vector3& worldPosition,
		const GameObject* targetObject) const;

	float CalculatePointLightIllumination(
		const LightData& data,
		float distance) const;	//ポイントライトの明るさを計算
	float CalculateSpotLightIllumination(const LightData& data, const DirectX::SimpleMath::Vector3& lightToTarget, float distance) const;
	bool IsLightVisible(const LightComponent* light, const DirectX::SimpleMath::Vector3& worldPosition, const GameObject* targetObject) const;
	void RegisterLightComponent(LightComponent* light);	//ライトを登録　LightComponent側で呼び出す
	void UnRegisterLightComponent(LightComponent* light);	//ライトの登録を解除　LightComponent側で呼び出す


	void DebugWindow();
	/**
	 * @brief 有効なライト一覧とShadow対象Spot Lightの情報を同じフレーム状態から構築する
	 * @param shadowLight Shadow用Light情報の出力先。不要な場合はnullptr
	 * @return GPUへ送るライト定数バッファ
	 */
	LightConstantBuffer BuildLightBuffer(ShadowLightConstants* shadowLight = nullptr) const;
	void LoadLightSetting();
	void SaveLightSetting() const;

	const DirectX::SimpleMath::Vector3& GetAmbientColor() const { return mAmbientColor; }
	float GetAmbientIntensity() const { return mAmbientIntensity; }

};

