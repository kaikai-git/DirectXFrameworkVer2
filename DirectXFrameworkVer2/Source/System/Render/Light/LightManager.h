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
 * @brief 環境光の色と強さの組
 */
struct AmbientSetting
{
	DirectX::SimpleMath::Vector3 color{ 0.05f, 0.05f, 0.07f };
	float intensity = 1.0f;
};

/**
 * @brief シーン内のライトを収集・選択するシングルトンクラス
 */
class LightManager
{
private:
	LightManager();
	~LightManager();

	// 編集中は配置を確認しやすい明るさ、ゲーム中は本番の明るさで描画できるよう、環境光を二組持つ。
	AmbientSetting mEditorAmbient;	// Edit中に使う環境光
	AmbientSetting mGameAmbient;	// Play開始時から使う環境光。Releaseは起動直後からPlayなので常にこちら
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

	/**
	 * @brief 現在の実行状態で描画に使う環境光を返す
	 * @return Play・Pause中はゲーム用、Edit中は編集用の環境光
	 */
	const AmbientSetting& GetActiveAmbient() const;
	const DirectX::SimpleMath::Vector3& GetAmbientColor() const { return GetActiveAmbient().color; }
	float GetAmbientIntensity() const { return GetActiveAmbient().intensity; }

};

