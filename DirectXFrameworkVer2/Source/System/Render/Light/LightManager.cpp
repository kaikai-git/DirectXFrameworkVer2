#include "LightManager.h"
#include <imgui.h>
#include "GameObject.h"
#include "LightComponent.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <system_error>
#include <algorithm>
#include <cmath>
#include "Physics/Physics.h"
#include "DebugDraw.h"

namespace
{
	// ShadowMap描画時のNear Plane。
	// ライト位置からこの距離より手前にあるものはShadowMapへ描画しない。
	constexpr float ShadowNearPlane = 0.1f;

	// ShadowMap描画時に使用する最小のFar Plane距離。
	// Far PlaneがNear Plane以下になってProjection Matrixが破綻するのを防ぐ。
	constexpr float MinimumShadowRange = 0.2f;

	// Spot LightのShadow用Projectionに使用する最小FOV。
	// FOVが0度付近になってPerspective Projectionが不安定になるのを防ぐ。
	constexpr float MinimumShadowFieldOfView = 0.0174532925f;

	// Spot LightのShadow用Projectionに使用する最大FOV。
	// FOVが180度付近になってPerspective Projectionが破綻するのを防ぐ。
	constexpr float MaximumShadowFieldOfView = 3.12413931f;

	// Spot LightのDirectionがほぼゼロベクトルか判定するための閾値。
	// ゼロに近い方向ベクトルをNormalizeして不正な値になるのを防ぐ。
	constexpr float ShadowDirectionEpsilonSquared = 1.0e-6f;
}

LightManager::LightManager()
{
	LoadLightSetting();	//生成時にロード
}


LightManager::~LightManager()
{
}

/**
 * @brief 登録された有効なLightComponentをGPU用ライト情報へ変換し、影用Spot Lightも選択する
 * @param shadowLight Shadow用Light情報の出力先。不要な場合はnullptr
 * @return GPUへ送るライト定数バッファ
 */
LightConstantBuffer LightManager::BuildLightBuffer(ShadowLightConstants* shadowLight) const
{
	//GPUへ送るデータ
	LightConstantBuffer lightBuffer{};
	if (shadowLight)
	{
		// 有効なSpot Lightが見つからない場合は、Shadow Passを実行しない状態で初期化する。
		*shadowLight = ShadowLightConstants{};
	}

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

		const int lightIndex = lightBuffer.lightCount;
		const LightData& lightData = light->GetLightData();
		lightBuffer.lights[lightIndex] = lightData;
		++lightBuffer.lightCount;

		// ShadowMapはSpot Lightだけを対象にし、LightBuffer上の同じ添字を記録する。
		if (shadowLight &&
			shadowLight->shadowEnabled == 0 &&
			lightData.type == LightType::SPOT_LIGHT &&
			lightData.intensity > 0.0f &&
			lightData.range > ShadowNearPlane &&
			std::isfinite(lightData.outerConeCos) &&
			lightData.direction.LengthSquared() > ShadowDirectionEpsilonSquared)
		{
			DirectX::SimpleMath::Vector3 direction = lightData.direction;
			direction.Normalize();

			// 光の向きが上方向と平行に近い場合は、LookToの基準Upベクトルを切り替えて退化を防ぐ。
			DirectX::SimpleMath::Vector3 up = DirectX::SimpleMath::Vector3::UnitY;
			if (std::abs(direction.Dot(up)) > 0.999f)
			{
				up = DirectX::SimpleMath::Vector3::UnitZ;
			}

			const float clampedOuterConeCos = std::clamp(lightData.outerConeCos,-1.0f,1.0f);

			// outerConeCosは半角の余弦なので、射影FOVは半角を二倍した値にする。
			const float fieldOfView = std::clamp(2.0f * std::acos(clampedOuterConeCos),MinimumShadowFieldOfView,MaximumShadowFieldOfView);

			//Spot Lightをカメラだと思ったときのView Matrix
			const DirectX::SimpleMath::Matrix lightView = DirectX::XMMatrixLookToLH(lightData.position,direction,up);

			const DirectX::SimpleMath::Matrix lightProjection =
				DirectX::XMMatrixPerspectiveFovLH(
					fieldOfView,
					1.0f,
					ShadowNearPlane,
					(std::max)(lightData.range, MinimumShadowRange));

			shadowLight->lightViewProjection = lightView * lightProjection;
			shadowLight->shadowLightIndex = lightIndex;
			shadowLight->shadowEnabled = 1;
		}
	}

	return lightBuffer;
}

/**
 * @brief 指定した対象位置へ届く明るさを計測
 *		ライトと対象の間に障害物がある場合、そのライトの照度は加算しない
 *
 * @param worldPosition 計測対象のワールド座標
 * @param targetObject 計測位置を所有するGameObject
 * @return 0.0～1.0の明るさ
 */
float LightManager::CalculateIllumination(
	const DirectX::SimpleMath::Vector3& worldPosition,
	const GameObject* targetObject) const
{
	if (!targetObject)
	{
		return 0.0f;
	}

	float outIllumination = 0.0f;	//最終的な照度

	for (LightComponent* light : mLightComponents)
	{
		if (!light ||
			!light->GetEnable() ||
			!light->GetOwner() ||
			!light->GetOwner()->GetActive())
		{
			continue;
		}

		const LightData& data = light->GetLightData();

		//ライトが不定値なら処理しない
		if (data.range <= 0.0f || data.intensity <= 0.0f)
		{
			continue;
		}

		const DirectX::SimpleMath::Vector3 toTarget = worldPosition - data.position;
		const float distance = toTarget.Length();

		//距離が短すぎる、またはライトの範囲外なら処理しない
		if (distance <= 0.0001f || distance >= data.range)
		{
			continue;
		}
		// Spotのコーン外ならRaycast前に除外できる
		float lightIllumination = 0.0f;

		switch (data.type)
		{
		case LightType::POINT_LIGHT:
			lightIllumination = CalculatePointLightIllumination(data,distance);
			break;

		case LightType::SPOT_LIGHT:
			lightIllumination = CalculateSpotLightIllumination(data, toTarget,distance);
			break;

		default:
			continue;
		}

		if (lightIllumination <= 0.0f)
		{
			continue;
		}

		// コーン外なら上で除外されるので、
		// 必要なライトだけ障害物判定する
		if (!IsLightVisible(light,worldPosition,targetObject))
		{
			continue;
		}

		outIllumination += lightIllumination;
	}

	return std::clamp(
		outIllumination,
		0.0f,
		1.0f
	);

}

/**
 * @brief ポイントライトによる照度計算
 *
 * @param data
 * @param distance 対象からライトまでの距離
 * @return ポイントライトによる照度
 */
float LightManager::CalculatePointLightIllumination(
	const LightData& data,
	float distance) const
{
	const float normalizedDistance = distance / data.range;		// ライト中心からの距離を、ライトの有効距離に対する0～1の割合へ正規化
	const float attenuation = 1.0f - normalizedDistance;		//ライトから遠ざかるほど、光の影響を小さくする減衰率を計算
	const float squaredAttenuation = attenuation * attenuation;	//減衰率を2乗し、ライトから遠い場所での影響をより小さくする

	float pointLightIllumination = data.intensity * squaredAttenuation;	//照度は、ライトの強さと減衰率で計算
	return pointLightIllumination;
}

/**
 * @brief スポットライトによる照度計算
 *
 * @param data
 * @param lightToTarget
 * @param distance
 * @return 
 */
float LightManager::CalculateSpotLightIllumination(
	const LightData& data,
	const DirectX::SimpleMath::Vector3& lightToTarget,
	float distance) const
{
	DirectX::SimpleMath::Vector3 targetDirection = lightToTarget / distance; //ライトから対象へ向かうベクトルを正規化
	DirectX::SimpleMath::Vector3 lightDirection = data.direction;

	if (lightDirection.LengthSquared() <= 0.000001f)
	{
		return 0.0f;
	}

	lightDirection.Normalize();

	const float spotDot = lightDirection.Dot(targetDirection);	//ライトの向きとライトから対象への方向の内積を計算 1.0：ライトの真正面   0.0：ライトに対して90度  - 1.0：ライトの真後ろ

	const float coneWidth = data.innerConeCos - data.outerConeCos;	//2つの境界間で光を徐々に減衰させるための幅です

	float spotFactor = 0.0f;	//角度による光の影響度 1.0：内側のコーン内  0～1：内側と外側の間 0.0：外側のコーンより外

	//内側と外側の角度がほぼ同じ場合の処理
	if (coneWidth <= 0.000001f)
	{
		spotFactor = spotDot >= data.innerConeCos ? 1.0f : 0.0f;	//境界の内側なら1、外側なら0
	}
	else
	{
		spotFactor = std::clamp((spotDot - data.outerConeCos) / coneWidth, 0.0f,1.0f);	//外側のコーンから内側のコーンまでの位置を、0～1へ変換

		// HLSLのsmoothstepと同じ補間
		spotFactor = spotFactor * spotFactor * (3.0f - 2.0f * spotFactor);
	}

	//対象がスポットライトの範囲外なら、照度は届かないため終了
	if (spotFactor <= 0.0f)
	{
		return 0.0f;
	}

	return CalculatePointLightIllumination(data,distance) * spotFactor;	//最終照度 = ライト強度 × 距離による減衰 × 角度による減衰
}

/**
 * @brief ライトが障害物に阻まれているか、コライダーオブジェクトのみ対象
 *
 * @param light
 * @param worldPosition
 * @param targetObject
 * @return 
 */
bool LightManager::IsLightVisible(
	const LightComponent* light,
	const DirectX::SimpleMath::Vector3& worldPosition,
	const GameObject* targetObject) const
{
	if (!light ||
		!light->GetOwner() ||
		!targetObject)
	{
		return false;
	}

	const LightData& data = light->GetLightData();

	const DirectX::SimpleMath::Vector3 toTarget = worldPosition - data.position;

	const float distance = toTarget.Length();

	if (distance <= 0.0001f)
	{
		return false;
	}

	Physics::Ray lightRay{};
	lightRay.origin = data.position;
	lightRay.direction = toTarget;
	lightRay.distance = distance;

	const Physics::RaycastHit hit = Physics::Raycast(lightRay,light->GetOwner());

	{
		// 呼び出し元のComponent(PlayerLightExposureなど)の分類ではなく照度判定として切り替えられるよう、
		// Lightカテゴリで登録する。
		DebugDraw::ScopedCategory debugCategory(DebugDrawCategory::Light);
		Physics::DrawRay(lightRay,DirectX::SimpleMath::Vector3(0.0f, 1.0f, 1.0f));
	}

	return hit.isHit && hit.hitObject == targetObject;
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
