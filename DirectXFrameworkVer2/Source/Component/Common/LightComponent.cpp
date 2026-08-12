#include "LightComponent.h"
#include "Transform.h"
#include "Light/LightManager.h"
#include "DebugDraw.h"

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

	
}

void LightComponent::DebugComponent()
{
  
        ImGui::DragFloat("Range", &lightData.range, 0.1f, 0.0f, 100.0f);
        ImGui::DragFloat("Intensity", &lightData.intensity, 0.1f, 0.0f, 100.0f);
        ImGui::ColorEdit3("Color", &lightData.color.x);
        ImGui::Checkbox("Draw Range", &mDrawRange);
    
 
}

void LightComponent::DrawDebug(Renderer* renderer)
{
    if (mDrawRange)
    {
        DebugDraw::AddSphere(
            lightData.position,
            lightData.range,
            lightData.color,
            mDebugSegmentCount);
    }
}

void LightComponent::LoadComponent(const nlohmann::json& compJson)
{
    lightData.range = compJson.value("Range", lightData.range);
    lightData.intensity = compJson.value("Intensity", lightData.intensity);
	mDrawRange = compJson.value("DrawRange", mDrawRange);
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
    compJson["Color"] = {
    lightData.color.x,
    lightData.color.y,
    lightData.color.z
    };
    return compJson;
}
