#include "LightManager.h"
#include <imgui.h>
#include "GameObject.h"
#include "LightComponent.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <system_error>
#include <algorithm>

LightManager::LightManager()
{
	LoadLightSetting();	//生成時にロード
}


LightManager::~LightManager()
{
}

/**
 * @brief 登録された有効なLightComponentを集め、GPUへ送れるLightConstantBufferへ変換する
 *
 * @return 
 */
LightConstantBuffer LightManager::BuildLightBuffer() const
{
	//GPUへ送るデータ
	LightConstantBuffer lightBuffer{};

	//アンビエントのデータを格納
	lightBuffer.ambientColor = mAmbientColor;
	lightBuffer.ambientIntensity = mAmbientIntensity;


	for (LightComponent* light : mLightComponents)
	{
		if (!light ||
			!light->GetEnable() ||
			!light->GetOwner() ||
			!light->GetOwner()->GetActive())
		{
			continue;
		}

		//指定数以上のライトは無視
		if (lightBuffer.lightCount >= MAX_RENDER_LIGHTS)
		{
			break;
		}

		lightBuffer.lights[lightBuffer.lightCount++] = light->GetLightData();
	}

	return lightBuffer;
}


/**
 * @brief　ライトを登録
 *
 * @param light
 */
void LightManager::RegisterLightComponent(LightComponent* light)
{
	if (!light)
	{
		return;
	}

	//同じLightComponentがあるかチェック
	if (std::find(mLightComponents.begin(), mLightComponents.end(), light) == mLightComponents.end())
	{
		mLightComponents.emplace_back(light);
	}
}

/**
 * @brief　ライトを登録解除
 *
 * @param light
 */
void LightManager::UnRegisterLightComponent(LightComponent* light)
{
	std::erase(mLightComponents, light);
}

/**
 * @brief 環境ライト情報をロード
 *
 */
void LightManager::LoadLightSetting()
{
	if (mFilePath.empty() || !std::filesystem::exists(mFilePath))
	{
		mLastFileResult = "Light settings file was not found. Using defaults.";
		return;
	}

	try
	{
		std::ifstream file(mFilePath);
		if (!file)
		{
			mLastFileResult = "Failed to open light settings file.";
			return;
		}

		nlohmann::json root;
		file >> root;
		//アンビエント情報ロード
		if (root.contains("AmbientColor") &&
			root["AmbientColor"].is_array() &&
			root["AmbientColor"].size() >= 3)
		{
			mAmbientColor.x = root["AmbientColor"][0].get<float>();
			mAmbientColor.y = root["AmbientColor"][1].get<float>();
			mAmbientColor.z = root["AmbientColor"][2].get<float>();
		}

		mAmbientIntensity = root.value("AmbientIntensity", mAmbientIntensity);
		mAmbientIntensity = (std::max)(mAmbientIntensity, 0.0f);
		mLastFileResult = "Light settings loaded.";
	}
	catch (const std::exception& exception)
	{
		mLastFileResult = "Failed to load light settings.";
		std::cerr << "Failed to load light settings: "
			<< exception.what() << std::endl;
	}
}


/**
 * @brief 環境ライト情報を保存　現状はGUIで値をかえたときに変更
 *
 */
void LightManager::SaveLightSetting() const
{
	if (mFilePath.empty())
	{
		return;
	}

	std::error_code errorCode;
	if (!mFilePath.parent_path().empty())
	{
		std::filesystem::create_directories(mFilePath.parent_path(), errorCode);
		if (errorCode)
		{
			std::cerr << "Failed to create light settings directory: "
				<< errorCode.message() << std::endl;
			return;
		}
	}

	nlohmann::json root;
	root["Version"] = 1;
	root["AmbientColor"] = {
		mAmbientColor.x,
		mAmbientColor.y,
		mAmbientColor.z
	};
	root["AmbientIntensity"] = mAmbientIntensity;

	std::ofstream file(mFilePath);
	if (!file)
	{
		std::cerr << "Failed to open light settings file for writing: "
			<< mFilePath << std::endl;
		return;
	}

	file << root.dump(4);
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

	if (ImGui::Button("Save Light Settings"))
	{
		SaveLightSetting();
		mLastFileResult = "Light settings saved.";
	}

	ImGui::SameLine();
	if (ImGui::Button("Reload Light Settings"))
	{
		LoadLightSetting();
	}

	if (!mLastFileResult.empty())
	{
		ImGui::TextWrapped("%s", mLastFileResult.c_str());
	}

	ImGui::End();

}
