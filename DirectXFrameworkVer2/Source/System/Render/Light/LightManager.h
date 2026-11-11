#pragma once


#include <SimpleMath.h>
#include <algorithm>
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
	/** @brief ライトが登録済みかを返す @param light 調べるライト @return 登録済みならtrue */
	bool IsRegistered(const LightComponent* light) const { return std::find(mLightComponents.begin(), mLightComponents.end(), light) != mLightComponents.end(); }
	void UnregisterLightComponent(LightComponent* light);	//ライトの登録を解除　LightComponent側で呼び出す


	void DebugWindow();
	/**
	 * @brief 登録順で最大32灯を収集し、描画用コピーに種類別の影を割り当てる
	 * @param shadowFrame 影と描画数の出力先。不要な場合はnullptr
	 * @param spotLimit スポット影の上限。0から10へ制限する
	 * @param pointLimit ポイント影の上限。0から10へ制限する
	 * @return GPUへ送るライト定数バッファ
	 */
	LightConstantBuffer BuildLightBuffer(ShadowFrameData* shadowFrame = nullptr,
		int spotLimit = MaxSpotShadows, int pointLimit = MaxPointShadows) const;
	void LoadLightSetting();
	void SaveLightSetting() const;

	const DirectX::SimpleMath::Vector3& GetAmbientColor() const { return mAmbientColor; }
	float GetAmbientIntensity() const { return mAmbientIntensity; }

};

