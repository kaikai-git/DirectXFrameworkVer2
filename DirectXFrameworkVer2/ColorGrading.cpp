#include "ColorGrading.h"
#include "imgui.h"
#include <nlohmann/json.hpp>

void ColorGrading::LoadSetting(const nlohmann::json& root)
{
    // 読み込み途中の型エラーで設定が一部だけ変化しないよう、成功後にまとめて反映する。
    ColorGradingSettings settings = mSettings;
	const bool hasColorGradingSettings =
		root.contains("ColorGrading") && root["ColorGrading"].is_object();
	const nlohmann::json& grading = hasColorGradingSettings
		? root["ColorGrading"]
		: root;

	// 旧形式だけはルート直下を参照し、現在の形式では固有設定のみ復元する。
	settings.enabled = grading.value("Enabled", settings.enabled);
	settings.exposure = grading.value("Exposure", settings.exposure);
	settings.contrast = grading.value("Contrast", settings.contrast);
	settings.saturation = grading.value("Saturation", settings.saturation);
	settings.gamma = grading.value("Gamma", settings.gamma);

	if (grading.contains("Tint") && grading["Tint"].is_array() && grading["Tint"].size() >= 3)
	{
		settings.tint =
		{
			grading["Tint"][0].get<float>(),
			grading["Tint"][1].get<float>(),
			grading["Tint"][2].get<float>()
		};
	}
    mSettings = settings;
}

void ColorGrading::SaveSetting(nlohmann::json& root) const
{
	ImGui::PushID("ColorGradingSettings");

	const ColorGradingSettings& settings = mSettings;
	root["ColorGrading"] =
	{
		{ "Enabled", settings.enabled },
		{ "Exposure", settings.exposure },
		{ "Contrast", settings.contrast },
		{ "Saturation", settings.saturation },
		{ "Gamma", settings.gamma },
		{ "Tint", { settings.tint.x, settings.tint.y, settings.tint.z } }
	};

	ImGui::PopID();

}

void ColorGrading::DrawImGui()
{
    ImGui::Checkbox("Enabled", &mSettings.enabled);
    ImGui::DragFloat("Exposure", &mSettings.exposure, 0.01f, -10.0f, 10.0f, "%.2f");
    ImGui::DragFloat("Contrast", &mSettings.contrast, 0.01f, 0.0f, 3.0f, "%.2f");
    ImGui::DragFloat("Saturation", &mSettings.saturation, 0.01f, 0.0f, 3.0f, "%.2f");
    ImGui::DragFloat("Gamma", &mSettings.gamma, 0.01f, 0.01f, 3.0f, "%.2f");
    ImGui::ColorEdit3("Tint", &mSettings.tint.x);

    if (ImGui::Button("Reset"))
    {
        Reset();
    }
}

void ColorGrading::Reset()
{
    mSettings = ColorGradingSettings{};
}
