#include "LightManager.h"
#include <imgui.h>
#include "Scene.h"
#include "GameObject.h"
#include "LightComponent.h"

LightManager::LightManager()
{
}


LightManager::~LightManager()
{
}

/**
 * @brief シーンに配置されたLightComponentを集め、GPUへ送れるLightConstantBufferへ変換する
 *
 * @param scene
 * @return 
 */
LightConstantBuffer LightManager::BuildLightBuffer(const Scene& scene) const
{
	//GPUへ送るデータ
	LightConstantBuffer lightBuffer{};

	//アンビエントのデータを格納
	lightBuffer.ambientColor = mAmbientColor;
	lightBuffer.ambientIntensity = mAmbientIntensity;

	//todo 毎フレーム検索非効率　なんとかする
	for (GameObject* gameObject : scene.GetRawCurrentSceneGameObjects())
	{
		if (!gameObject || !gameObject->GetActive())
		{
			continue;
		}

		LightComponent* light = gameObject->GetComponent<LightComponent>();
		if (!light)
		{
			continue;
		}

		//指定数以上のライトは無視
		if (lightBuffer.lightCount >= MAX_RENDER_LIGHTS)
		{
			break;
		}

		lightBuffer.lights[lightBuffer.lightCount] = light->GetLightData();
		++lightBuffer.lightCount;
	}

	return lightBuffer;
}

void LightManager::DebugWindow()
{
	// 以前保存された極小サイズのウィンドウでも操作できる大きさに戻す。
	ImGui::SetNextWindowSize(ImVec2(350.0f, 220.0f), ImGuiCond_Once);

	if (!ImGui::Begin("LightSetting"))
	{
		ImGui::End();
		return;
	}

	ImGui::TextUnformatted("Lighting Settings");
	ImGui::Separator();
	ImGui::ColorEdit3("Ambient Color", &mAmbientColor.x);
	ImGui::DragFloat(
		"Ambient Intensity",
		&mAmbientIntensity,
		0.01f,
		0.0f,
		10.0f
	);

	/*ImGui::TextUnformatted("Asset and Loop changes are applied after restart.");

	for (size_t index = 0; index < mDefinitions.size(); ++index)
	{
		ImGui::PushID(static_cast<int>(index));

		const SE_LABEL label = static_cast<SE_LABEL>(index);
		if (ImGui::CollapsingHeader(GetLabelName(label)))
		{
			DrawDefinitionGUI(label, mDefinitions[index]);
		}

		ImGui::PopID();
	}

	if (ImGui::Button("Save Sound Database"))
	{
		Save();
	}

	ImGui::SameLine();
	if (ImGui::Button("Reload Sound Database"))
	{
		Load();
	}*/

	ImGui::End();

}
