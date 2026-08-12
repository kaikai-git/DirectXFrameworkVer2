#include "LightManager.h"
#include <imgui.h>

LightManager::LightManager()
{
}


LightManager::~LightManager()
{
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
