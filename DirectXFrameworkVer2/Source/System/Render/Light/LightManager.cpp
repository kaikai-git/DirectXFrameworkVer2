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

namespace
{
	/**
	 * @brief 有限の座標だけを影の行列計算へ渡す
	 * @param value 検証するベクトル
	 * @return 全成分が有限の場合true
	 */
	bool IsFiniteVector(const DirectX::SimpleMath::Vector3& value)
	{
		return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
	}

	/**
	 * @brief 描画行列とワールド空間のカリング用視錐台を同じ投影から作る
	 * @param view ライト視点への変換
	 * @param projection ライトの透視投影
	 * @return 一つの影Passに必要なCPU情報
	 */
	ShadowPassData MakeShadowPass(const DirectX::SimpleMath::Matrix& view,
		const DirectX::SimpleMath::Matrix& projection)
	{
		ShadowPassData pass{};
		// 行ベクトル規約でワールドから視点、クリップ空間の順に変換する。
		pass.lightViewProjection = view * projection;
		DirectX::BoundingFrustum localFrustum;
		DirectX::BoundingFrustum::CreateFromMatrix(localFrustum, projection);
		// 射影由来の視錐台は視点空間なので、逆ViewでワールドAABBと比較できる座標へ戻す。
		localFrustum.Transform(pass.worldFrustum, view.Invert());
		return pass;
	}

	/**
	 * @brief 描画対象だけに登録順で影を割り当て、ライト収集と影生成の方針を分離する
	 * @param buffer 登録順に収集済みの描画用ライトコピー
	 * @param frame 影Passの出力先
	 * @param spotLimit スポット影の上限
	 * @param pointLimit ポイント影の上限
	 */
	void AssignShadows(LightConstantBuffer& buffer, ShadowFrameData& frame, int spotLimit, int pointLimit)
	{
		using namespace DirectX::SimpleMath;
		spotLimit = std::clamp(spotLimit, 0, MAX_SPOT_SHADOWS);
		pointLimit = std::clamp(pointLimit, 0, MAX_POINT_SHADOWS);
		// D3Dのキューブ面順に合わせ、上下の面では上方向を切り替えて視点の退化を防ぐ。
		const Vector3 directions[POINT_SHADOW_FACES] = {
			{1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1}};
		const Vector3 ups[POINT_SHADOW_FACES] = {
			{0,1,0}, {0,1,0}, {0,0,-1}, {0,0,1}, {0,1,0}, {0,1,0}};
		for (int i = 0; i < buffer.lightCount; ++i)
		{
			LightData& data = buffer.lights[i];
			data.shadowIndex = -1;
			// 発光しないライトや退化する透視投影には影の枠を消費させない。
			if (!IsFiniteVector(data.position) || !std::isfinite(data.intensity) || data.intensity <= 0.0f ||
				!std::isfinite(data.range) || data.range <= ShadowNearPlane)
			{
				continue;
			}
			if (data.type == LightType::SPOT_LIGHT && frame.spotCount < spotLimit)
			{
				// ゼロ方向や不定値を正規化するとView全体が壊れるため、影なしのまま次候補へ進む。
				if (!IsFiniteVector(data.direction) || !std::isfinite(data.outerConeCos) ||
					!std::isfinite(data.direction.LengthSquared()) ||
					data.direction.LengthSquared() <= ShadowDirectionEpsilonSquared)
				{
					continue;
				}
				Vector3 direction = data.direction;
				// Dotを方向間の余弦として評価し、LookToの基準Upとの平行を判定する。
				direction.Normalize();
				Vector3 up = Vector3::UnitY;
				// 平行なUpでは視点の横軸を作れないため、別の軸を基準にする。
				if (std::abs(direction.Dot(up)) > 0.999f)
				{
					up = Vector3::UnitZ;
				}
				// outerConeCosは半角の余弦なので二倍してFOVにし、0度・180度付近の退化を避ける。
				const float fov = std::clamp(2.0f * std::acos(std::clamp(data.outerConeCos, -1.0f, 1.0f)),
					MinimumShadowFieldOfView, MaximumShadowFieldOfView);
				const Matrix view = DirectX::XMMatrixLookToLH(data.position, direction, up);
				const Matrix projection = DirectX::XMMatrixPerspectiveFovLH(fov, 1.0f, ShadowNearPlane, data.range);
				data.shadowIndex = frame.spotCount;
				frame.spots[frame.spotCount++] = MakeShadowPass(view, projection);
			}
			else if (data.type == LightType::POINT_LIGHT && frame.pointCount < pointLimit)
			{
				data.shadowIndex = frame.pointCount;
				PointShadowData& point = frame.points[frame.pointCount++];
				const float n = ShadowNearPlane;
				const float f = data.range;
				// キューブの面方向の距離zから、深度バッファと同じ非線形深度A+B/zを復元する。
				point.depthParams = Vector4(f / (f - n), -f * n / (f - n), n, f);
				const Matrix projection = DirectX::XMMatrixPerspectiveFovLH(DirectX::XM_PIDIV2, 1.0f, n, f);
				// 全周の遮蔽物を記録するため、90度の視錐台を六方向へ向けて生成する。
				for (int face = 0; face < POINT_SHADOW_FACES; ++face)
				{
					const Matrix view = DirectX::XMMatrixLookToLH(data.position, directions[face], ups[face]);
					point.faces[face] = MakeShadowPass(view, projection);
				}
			}
		}
	}
}

/**
 * @brief 有効なライトを登録順に収集し、描画用コピーにだけ影番号を設定する
 * @param shadowFrame 影Passと描画上限超過数の出力先。不要ならnullptr
 * @param spotLimit スポット影の上限
 * @param pointLimit ポイント影の上限
 * @return 最大32灯のGPU用定数バッファ
 */
LightConstantBuffer LightManager::BuildLightBuffer(ShadowFrameData* shadowFrame, int spotLimit, int pointLimit) const
{
	LightConstantBuffer buffer{};
	buffer.ambientColor = mAmbientColor;
	buffer.ambientIntensity = mAmbientIntensity;
	int overflowCount = 0;
	for (LightComponent* light : mLightComponents)
	{
		if (!light || !light->GetEnable() || !light->GetOwner() || !light->GetOwner()->GetActive())
		{
			continue;
		}
		// 超過をUIへ報告するため、32灯に達しても収集元の走査だけは継続する。
		if (buffer.lightCount >= MAX_RENDER_LIGHTS)
		{
			++overflowCount;
			continue;
		}
		LightData& copy = buffer.lights[buffer.lightCount++];
		copy = light->GetLightData();
		// 前フレームやComponentに残る番号を引き継がず、このフレームの影だけを参照する。
		copy.shadowIndex = -1;
	}
	if (shadowFrame)
	{
		*shadowFrame = ShadowFrameData{};
		shadowFrame->renderLightCount = buffer.lightCount;
		shadowFrame->overflowLightCount = overflowCount;
		AssignShadows(buffer, *shadowFrame, spotLimit, pointLimit);
	}
	return buffer;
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
