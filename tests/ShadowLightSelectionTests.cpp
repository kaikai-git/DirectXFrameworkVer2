#include "GameObject.h"
#include "LightComponent.h"
#include "Transform.h"
#include "Light/LightManager.h"
#include "Collider/BoxCollider.h"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

/**
 * @brief 期待に反する場合にテストを失敗させる
 * @param condition 検証条件
 * @param message 失敗内容
 */
static void Require(bool condition, const char* message)
{
	if (!condition) throw std::runtime_error(message);
}

/**
 * @brief GPUを作らず、登録順・種類別上限・状態更新・六面の投影・照度の独立性を検証する
 * @return 成功時0
 */
int main()
{
	const auto originalDirectory = std::filesystem::current_path();
	try
	{
		auto& manager = LightManager::GetInstance();
		// GPUリソースを持つ本番シーンを読まず、照度Raycast用の空シーンだけを準備する。
		const auto fixture = originalDirectory.parent_path() / "x64/ShadowLightSelectionTests/fixture";
		std::filesystem::create_directories(fixture);
		std::filesystem::current_path(fixture);
		SceneManager::GetInstance().RequestChangeScene(SceneName::Title);
		SceneManager::GetInstance().ApplyPendingChanges();
		std::filesystem::current_path(originalDirectory);
		std::vector<std::unique_ptr<GameObject>> owners;
		std::vector<LightComponent*> lights;
		for (int i = 0; i < 40; ++i)
		{
			auto owner = std::make_unique<GameObject>();
			// 登録順と距離順を逆にして、距離で並べ替えていないことを判別する。
			owner->GetTransform()->SetLocalPosition(100.0f - i, 2.0f, 3.0f);
			auto* light = owner->AddComponent<LightComponent>();
			light->LoadComponent({{"LightType", i % 2}, {"Range", 23.5f}});
			light->UpdateEditor(0.0f);
			lights.push_back(light);
			owners.push_back(std::move(owner));
		}
		ShadowFrameData frame;
		auto buffer = manager.BuildLightBuffer(&frame);
		Require(buffer.lightCount == 32 && frame.overflowLightCount == 8, "32 light cap or overflow count incorrect");
		Require(frame.spotCount == 10 && frame.pointCount == 10, "Both shadow types must reach ten");
		for (int i = 0; i < 32; ++i)
		{
			Require(buffer.lights[i].position.x == 100.0f - i, "Registration order changed");
			Require(buffer.lights[i].shadowIndex == (i < 20 ? i / 2 : -1), "Shadow index allocation incorrect");
			Require(lights[i]->GetLightData().shadowIndex == -1, "Component was mutated");
		}
		// 同じ出力先を再使用し、前フレームの影番号と行列数が設定変更後に残らないことを確認する。
		buffer = manager.BuildLightBuffer(&frame, 2, 3);
		Require(frame.spotCount == 2 && frame.pointCount == 3, "Per-type limits ignored");
		Require(buffer.lights[4].shadowIndex == 2 && buffer.lights[5].shadowIndex == -1, "Per-type limits mixed");
		buffer = manager.BuildLightBuffer(&frame, 0, 0);
		Require(frame.spotCount == 0 && frame.pointCount == 0, "Zero limit retained shadows");
		for (int i = 0; i < buffer.lightCount; ++i)
			Require(buffer.lights[i].shadowIndex == -1, "Stale shadow index");
		manager.BuildLightBuffer(&frame, -1, 100);
		Require(frame.spotCount == 0 && frame.pointCount == 10, "Limits must clamp to zero through ten");

		lights[0]->SetEnabled(false);
		owners[1]->SetActive(false);
		buffer = manager.BuildLightBuffer(&frame);
		Require(buffer.lightCount == 32 && frame.overflowLightCount == 6, "Disabled lights counted");
		Require(buffer.lights[0].position.x == 98.0f && buffer.lights[31].position.x == 67.0f, "Disabled lights not skipped");
		lights[0]->SetEnabled(true);
		owners[1]->SetActive(true);
		lights[0]->LoadComponent({{"Range", 0.05f}});
		lights[1]->LoadComponent({{"Intensity", 0.0f}});
		buffer = manager.BuildLightBuffer(&frame);
		Require(buffer.lights[0].shadowIndex == -1 && buffer.lights[1].shadowIndex == -1, "Invalid shadow candidates consumed slots");
		Require(buffer.lights[2].shadowIndex == 0 && buffer.lights[3].shadowIndex == 0, "Invalid candidate blocked later lights");

		// 32灯の外にだけスポットを配置し、描画しないライトに影を生成しないことを確かめる。
		for (int i = 0; i < 40; ++i)
			lights[i]->LoadComponent({{"LightType", i < 32 ? 0 : 1}, {"Range", 23.5f}, {"Intensity", 1.0f}});
		buffer = manager.BuildLightBuffer(&frame);
		Require(frame.spotCount == 0 && frame.pointCount == 10, "Shadow selected outside render list");

		using namespace DirectX::SimpleMath;
		const Vector3 directions[6] = {{1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1}};
		const Vector3 ups[6] = {{0,1,0}, {0,1,0}, {0,0,-1}, {0,0,1}, {0,1,0}, {0,1,0}};
		const Vector3 origin = buffer.lights[0].position;
		for (int face = 0; face < 6; ++face)
		{
			const auto& pass = frame.points[0].faces[face];
			// 各軸前方は面の中心へ、面のUp方向はNDCの正Yへ投影される必要がある。
			const Vector3 center = origin + directions[face] * 5.0f;
			const Vector3 ndc = Vector3::Transform(center, pass.lightViewProjection);
			const Vector3 upNdc = Vector3::Transform(center + ups[face], pass.lightViewProjection);
			Require(std::abs(ndc.x) < 0.0001f && std::abs(ndc.y) < 0.0001f && upNdc.y > 0.0f, "Cube face orientation incorrect");
			const auto params = frame.points[0].depthParams;
			Require(std::abs(ndc.z - (params.x + params.y / 5.0f)) < 0.0001f, "Cube comparison depth differs from projection");
			const DirectX::BoundingBox inside(center, Vector3(0.1f));
			const DirectX::BoundingBox behind(origin - directions[face] * 5.0f, Vector3(0.1f));
			Require(pass.worldFrustum.Intersects(inside) && !pass.worldFrustum.Intersects(behind), "World frustum incorrect");
		}

		// 描画上限外のライトだけを発光させ、AI照度が描画用リストを参照していないことを検証する。
		for (int i = 0; i < 40; ++i)
			lights[i]->LoadComponent({{"LightType", 0}, {"Intensity", i == 39 ? 1.0f : 0.0f}});
		GameObject* target = GameObject::Instantiate("IlluminationTarget");
		const Vector3 targetPosition = lights[39]->GetLightData().position + Vector3(0, 0, 2);
		target->GetTransform()->SetLocalPosition(targetPosition);
		target->AddComponent<BoxCollider>();
		SceneManager::GetInstance().GetCurrentScene()->StartEditor();
		manager.BuildLightBuffer(&frame, 0, 0);
		Require(manager.IsLightVisible(lights[39], targetPosition, target), "Illumination fixture target not visible");
		Require(manager.CalculateIllumination(targetPosition, target) > 0.0f, "Render cap affected AI illumination");
		lights[39]->SetEnabled(false);
		Require(manager.CalculateIllumination(targetPosition, target) == 0.0f, "Disabled light still affects AI illumination");
		owners.clear();
		buffer = manager.BuildLightBuffer(&frame);
		Require(buffer.lightCount == 0 && frame.spotCount == 0 && frame.pointCount == 0, "Removed lights retained");
		SceneManager::GetInstance().Uninit();
		std::cout << "ShadowLightSelectionTests PASS\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(originalDirectory);
		SceneManager::GetInstance().Uninit();
		std::cerr << error.what() << '\n';
		return 1;
	}
}
