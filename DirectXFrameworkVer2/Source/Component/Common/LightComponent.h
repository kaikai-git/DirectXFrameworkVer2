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
	DECLARE_COMPONENT(LightComponent)

private:
	LightData mLightData;
	bool mCastShadow = true;
	bool mDrawRange = true; //ライトの影響範囲をデバッグ表示するか
	int mDebugSegmentCount = 32; //影響範囲の球を構成する1円あたりの線分数

	//スポットライト用の設定
	float mInnerAngleDegrees = 30.0f;	//内側の角度 この範囲内はスポットライトが最大強度で当たる 明るさは基本的に1.0
	float mOuterAngleDegrees = 45.0f;	//外側の角度 スポットライトが届く最大角度 この角度を超えると明るさは0.0

	void UpdateSpotConeCos(); //GUI用の角度をGPUへ送るcos値へ変換する
	/** @brief EditとPlayで共通のライト位置と方向をTransformから取得する */
	void UpdateLightTransform();
public:
	LightComponent(GameObject* owner, int updateOrder = 0);
	~LightComponent() override;

	void StartRuntime()override;
	void UpdateRuntime()override;
	void StartEditor() override;
	void UpdateEditor(float deltaTime) override;
	void DebugComponent()override;
	void DrawDebug(Renderer* renderer)override;
	DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::Light; }
	void LoadComponent(const nlohmann::json& compJson)override;       
	float GetIntensity() const { return mLightData.intensity; }
	bool IsCastingShadow() const { return mCastShadow; }
	void SetIntensity(float intensity);
	const LightData& GetLightData() const
	{
		return mLightData;
	}
};
