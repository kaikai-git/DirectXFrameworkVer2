#include "Vignette.h"
#include "imgui.h"
#include <nlohmann/json.hpp>

void Vignette::LoadSetting(const nlohmann::json& root)
{
	// 読み込み途中の型エラーで設定が一部だけ変化しないよう、成功後にまとめて反映する。
	VignetteSettings settings = mSettings;
	const bool hasVignetteSettings = root.contains("Vignette") && root["Vignette"].is_object();
	const nlohmann::json& grading = hasVignetteSettings ? root["Vignette"] : root;

	// 旧形式だけはルート直下を参照し、現在の形式では固有設定のみ復元する。
	settings.enabled = grading.value("Enabled", settings.enabled);
	settings.intensity = grading.value("Intensity", settings.intensity);
	settings.smoothness = grading.value("Smoothness", settings.smoothness);
	settings.radius = grading.value("Radius", settings.radius);

	if (grading.contains("Color") && grading["Color"].is_array() && grading["Color"].size() >= 3)
	{
		settings.color =
		{
			grading["Color"][0].get<float>(),
			grading["Color"][1].get<float>(),
			grading["Color"][2].get<float>()
		};
	}

	mSettings = settings;
}

void Vignette::SaveSetting(nlohmann::json& root) const
{
	const VignetteSettings& settings = mSettings;
	root["Vignette"] =
	{
		{ "Enabled", settings.enabled },
		{ "Intensity", settings.intensity },
		{ "Smoothness", settings.smoothness },
		{ "Radius", settings.radius },
		{ "Color", { settings.color.x, settings.color.y, settings.color.z } }
	};
}

void Vignette::DrawImGui()
{
	ImGui::PushID("Vignette");

	bool enabled = mSettings.enabled != 0;
	if (ImGui::Checkbox("Enabled", &enabled))

	{
		mSettings.enabled = enabled ? 1u : 0u;
	}
	ImGui::DragFloat("Intensity", &mSettings.intensity, 0.01f, 0.0f, 3.0f, "%.2f");
	ImGui::DragFloat("Smoothness", &mSettings.smoothness, 0.01f, 0.0f, 3.0f, "%.2f");
	ImGui::DragFloat("Radius", &mSettings.radius, 0.01f, 0.0f, 3.0f, "%.2f");
	ImGui::ColorEdit3("Color", &mSettings.color.x);

	if (ImGui::Button("Reset"))
	{
		Reset();
	}
	ImGui::PopID();

}

void Vignette::Reset()
{
	mSettings = VignetteSettings{};
}
