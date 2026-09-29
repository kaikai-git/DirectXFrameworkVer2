#include "VHS.h"
#include "imgui.h"
#include <nlohmann/json.hpp>

/**
 * @brief JSONからVHSフィルターの設定を復元する
 * @param root ポストプロセス設定のJSON
 */
void VHS::LoadSetting(const nlohmann::json& root)
{
	if (!root.contains("VHS") || !root["VHS"].is_object())
	{
		return;
	}

	const nlohmann::json& settingsJson = root["VHS"];
	VHSSettings settings = mSettings;
	settings.enabled = settingsJson.value("Enabled", settings.enabled);
	settings.distortion = settingsJson.value("Distortion", settings.distortion);
	settings.chromaticOffset = settingsJson.value("ChromaticOffset", settings.chromaticOffset);
	settings.noiseIntensity = settingsJson.value("NoiseIntensity", settings.noiseIntensity);
	settings.scanlineIntensity = settingsJson.value("ScanlineIntensity", settings.scanlineIntensity);
	settings.scanlineFrequency = settingsJson.value("ScanlineFrequency", settings.scanlineFrequency);
	mSettings = settings;
}

/**
 * @brief VHSフィルターの設定をJSONへ保存する
 * @param root 保存先のポストプロセス設定JSON
 */
void VHS::SaveSetting(nlohmann::json& root) const
{
	root["VHS"] =
	{
		{ "Enabled", mSettings.enabled },
		{ "Distortion", mSettings.distortion },
		{ "ChromaticOffset", mSettings.chromaticOffset },
		{ "NoiseIntensity", mSettings.noiseIntensity },
		{ "ScanlineIntensity", mSettings.scanlineIntensity },
		{ "ScanlineFrequency", mSettings.scanlineFrequency }
	};
}

/**
 * @brief ImGuiからVHSフィルターの設定を編集する
 */
void VHS::DrawImGui()
{
	ImGui::PushID("VHS");

	bool enabled = mSettings.enabled != 0;
	if (ImGui::Checkbox("Enabled", &enabled))
	{
		mSettings.enabled = enabled ? 1u : 0u;
	}

	ImGui::DragFloat("Distortion", &mSettings.distortion, 0.0001f, 0.0f, 0.03f, "%.4f");
	ImGui::DragFloat("Chromatic Offset", &mSettings.chromaticOffset, 0.0001f, 0.0f, 0.02f, "%.4f");
	ImGui::DragFloat("Noise Intensity", &mSettings.noiseIntensity, 0.001f, 0.0f, 0.2f, "%.3f");
	ImGui::DragFloat("Scanline Intensity", &mSettings.scanlineIntensity, 0.005f, 0.0f, 0.5f, "%.3f");
	ImGui::DragFloat("Scanline Frequency", &mSettings.scanlineFrequency, 1.0f, 60.0f, 1440.0f, "%.0f");

	if (ImGui::Button("Reset"))
	{
		Reset();
	}

	ImGui::PopID();
}

/**
 * @brief VHSフィルターの設定を初期値へ戻す
 */
void VHS::Reset()
{
	mSettings = VHSSettings{};
}
