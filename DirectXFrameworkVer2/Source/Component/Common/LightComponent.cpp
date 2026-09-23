#include "LightComponent.h"
#include "Transform.h"
#include "Light/LightManager.h"
#include "DebugDraw.h"
#include <algorithm>
#include <cmath>

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
LightComponent::LightComponent(GameObject* owner, const int& updateOrder)
    : Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	const char* lightTypes[] = { "Point", "Spot" };
	RegisterEnumProperty("LightType", "Light Type", lightData.type, lightTypes, 2);
	RegisterFloatProperty("Range", "Range", lightData.range, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("Intensity", "Intensity", lightData.intensity, 0.1f, 0.0f, 100.0f);
	RegisterColor3Property("Color", "Color", lightData.color, 0.0f, 1.0f, PropertyFlags::Default, true);
	RegisterBoolProperty("DrawRange", "Draw Range", mDrawRange);
	RegisterFloatProperty("InnerAngleDegrees", "InnerAngleDegrees", mInnerAngleDegrees, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("OuterAngleDegrees", "OuterAngleDegrees", mOuterAngleDegrees, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);

    LightManager::GetInstance().RegisterLightComponent(this);
}

LightComponent::~LightComponent()
{
    LightManager::GetInstance().UnRegisterLightComponent(this);
}

void LightComponent::Start()
{
    transform = mOwner->GetComponent<Transform>();
	UpdateSpotConeCos();

    ////ポイントライト初期化
    //lightData.position = transform->GetPosition();
    lightData.color = Vector3(1.0f, 0.85f, 0.65f);
}

void LightComponent::Update(float deltaTime)
{
    if (!transform)
    {
        return;
    }

    lightData.position = transform->GetWorldPosition();

    lightData.direction = transform->GetForward();

    if (lightData.direction.LengthSquared() > 0.000001f)
    {
        lightData.direction.Normalize();
    }
}

void LightComponent::DebugComponent()
{
	Component::DebugComponent();
    // スポットライト方向（ローカル or ワールド）
    if (lightData.type == LightType::SPOT_LIGHT)
    {
        const bool innerChanged = ImGui::DragFloat(
            "Inner Angle",
            &mInnerAngleDegrees,
            1.0f,
            0.0f,
            mOuterAngleDegrees
        );

        const bool outerChanged = ImGui::DragFloat(
            "Outer Angle",
            &mOuterAngleDegrees,
            1.0f,
            mInnerAngleDegrees,
            179.0f
        );

		if (innerChanged || outerChanged)
		{
			UpdateSpotConeCos();
		}
    }
}

void LightComponent::DrawDebug(Renderer* renderer)
{

    if (!mDrawRange)
    {
        return;
    }
    
    switch(lightData.type)
    {
        //ポイントライトの描画
        case LightType::POINT_LIGHT:
            DebugDraw::AddSphere(
                lightData.position,
                lightData.range,
                lightData.color,
                mDebugSegmentCount);
            break;

		//スポットライトの外側角度を影響範囲として描画
		case LightType::SPOT_LIGHT:
			DebugDraw::AddCone(
				lightData.position,
				lightData.direction,
				lightData.range,
				mOuterAngleDegrees,
				lightData.color,
				0.2f,
				mDebugSegmentCount);
			break;

		default:
			break;
    }
       
    
}

void LightComponent::UpdateSpotConeCos()
{
	mOuterAngleDegrees = std::clamp(mOuterAngleDegrees, 0.1f, 179.0f);
	mInnerAngleDegrees = std::clamp(mInnerAngleDegrees, 0.0f, mOuterAngleDegrees);

	lightData.innerConeCos = std::cos(DirectX::XMConvertToRadians(mInnerAngleDegrees * 0.5f));
	lightData.outerConeCos = std::cos(DirectX::XMConvertToRadians(mOuterAngleDegrees * 0.5f));
}

/**
 * @brief 角度の読込後に相互制約とGPU用cos値を更新する
 * @param compJson 読込元のComponent設定
 */
void LightComponent::LoadComponent(const nlohmann::json& compJson)
{
	Component::LoadComponent(compJson);
	// 角度同士の制約と、GPUへ渡すcos値の更新はライト側でまとめて解決する。
	UpdateSpotConeCos();
}
