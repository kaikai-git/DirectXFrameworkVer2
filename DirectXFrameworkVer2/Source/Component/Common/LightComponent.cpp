#include "LightComponent.h"
#include "Transform.h"
#include "Light/LightManager.h"
#include "DebugDraw.h"
#include <algorithm>
#include <cmath>

LightComponent::LightComponent(GameObject* owner, const int& updateOrder)
    : Component(owner, updateOrder)
{
    componentName = "LightComponent";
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
    int current = static_cast<int>(lightData.type);

    if (ImGui::Combo("Light Type", &current, "Point\0Spot\0"))
    {
        lightData.type = static_cast<LightType>(current);
    }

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

    ImGui::DragFloat("Range", &lightData.range, 0.1f, 0.0f, 100.0f);
    ImGui::DragFloat("Intensity", &lightData.intensity, 0.1f, 0.0f, 100.0f);
    ImGui::ColorEdit3("Color", &lightData.color.x);
    ImGui::Checkbox("Draw Range", &mDrawRange);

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

void LightComponent::LoadComponent(const nlohmann::json& compJson)
{
    lightData.range = compJson.value("Range", lightData.range);
    lightData.intensity = compJson.value("Intensity", lightData.intensity);
	mDrawRange = compJson.value("DrawRange", mDrawRange);

	const int loadedLightType = compJson.value(
		"LightType",
		static_cast<int>(lightData.type));
	if (loadedLightType >= static_cast<int>(LightType::POINT_LIGHT) &&
		loadedLightType < static_cast<int>(LightType::NUM_TYPES))
	{
		lightData.type = static_cast<LightType>(loadedLightType);
	}

	mInnerAngleDegrees = compJson.value(
		"InnerAngleDegrees",
		mInnerAngleDegrees);
	mOuterAngleDegrees = compJson.value(
		"OuterAngleDegrees",
		mOuterAngleDegrees);
	UpdateSpotConeCos();

    if (compJson.contains("Color") && compJson["Color"].is_array() &&compJson["Color"].size() >= 3)
    {
        lightData.color.x = compJson["Color"][0];
        lightData.color.y = compJson["Color"][1];
        lightData.color.z = compJson["Color"][2];
    }
}

nlohmann::json LightComponent::SaveComponent()
{
    nlohmann::json compJson;
    compJson["Type"] = componentName;
    compJson["Range"] = lightData.range;
    compJson["Intensity"] = lightData.intensity;
	compJson["DrawRange"] = mDrawRange;
	compJson["LightType"] = static_cast<int>(lightData.type);
	compJson["InnerAngleDegrees"] = mInnerAngleDegrees;
	compJson["OuterAngleDegrees"] = mOuterAngleDegrees;
    compJson["Color"] = {
    lightData.color.x,
    lightData.color.y,
    lightData.color.z
    };
    return compJson;
}
