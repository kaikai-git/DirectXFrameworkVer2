#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "FirstPersonCamera.h"
#include "Component/Animation/FootstepSurfaceVolume.h"
#include "GameObject.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include "Transform.h"
#include "NavMesh/NavigationSystem.h"
#include "EngineTestSupport.h"
#include "DebugDraw.h"
#include "RenderTestSupport.h"
#include <cmath>
#include <iostream>
#include <set>

using namespace DirectX::SimpleMath;

namespace
{
	/** @brief 距離減衰と折れ曲がりによる減衰が重複せず、無音の床に余分な音を足さないことを調べる */
	void CheckMath()
	{
		Require(SpatialSound::Falloff(0, 50) == 1 && SpatialSound::Falloff(50, 50) == 0, "range");
		Require(SpatialSound::Falloff(25, 50) == 0.5f, "linear falloff");
		const float gain = SpatialSound::BendGain({}, { 10, 0, 10 }, { { 10, 0, 0 } }, 40);
		Require(std::abs(gain - 0.30f) < 0.001f, "right angle");
		Require(SpatialSound::BendGain({}, { 10, 0, 10 }, {}, 40) == 0, "no bend");
		std::vector<int16_t> impulse(4096);
		impulse[0] = 25000;
		std::set<std::vector<int16_t>> variations;
		for (const auto material : { FootstepSurface::Wood, FootstepSurface::Tile,
			FootstepSurface::Carpet, FootstepSurface::Metal, FootstepSurface::Concrete })
		{
			const auto pcm = MakeFootstepSamples(impulse, 2, 48000, material);
			Require(pcm.size() == impulse.size() && pcm[0] != 0, "surface buffer");
			for (size_t i = 1; i < pcm.size(); i += 2) Require(pcm[i] == 0, "channel isolation");
			variations.insert(pcm);
		}
		Require(variations.size() == 5, "distinct materials");
	}

	/** @brief 実際の配置から材質を取得し、範囲外の音は元のままになることを調べる */
	void CheckFloors()
	{
		Require(FootstepSurfaceVolume::At({ 70, -10, 174 }) == FootstepSurface::Tile, "kitchen");
		Require(FootstepSurfaceVolume::At({ -74, 1, 65 }) == FootstepSurface::Original, "bedroom");
		Require(FootstepSurfaceVolume::At({ 155, -10, 90 }) == FootstepSurface::Wood, "hall");
		Require(FootstepSurfaceVolume::At({ 230, -10, 100 }) == FootstepSurface::Metal, "cell");
		Require(FootstepSurfaceVolume::At({ 28, -10, 5 }) == FootstepSurface::Carpet, "living");
		Require(FootstepSurfaceVolume::At({ 220, -10, 20 }) == FootstepSurface::Concrete, "service");
		Require(FootstepSurfaceVolume::At({ 70, -10, 123 }) == FootstepSurface::Wood, "before kitchen");
		Require(FootstepSurfaceVolume::At({ 70, -10, 124 }) == FootstepSurface::Tile, "inside kitchen");
		Require(FootstepSurfaceVolume::At({ 0, 500, 0 }) == FootstepSurface::Original, "outside");
	}

	/**
	 * @brief エディタでの床材の面と背景の混ざり方を描画先から読み戻す
	 * @param scene 編集中のアルファシーン
	 * @details
	 * - キッチンだけを真上から描き、輪郭線から離れた中心を調べる。
	 * - 表示時の合成色と、非表示時に背景が残ることを確認する。
	 */
	void CheckSurfaceDrawing(Scene* scene)
	{
		constexpr UINT Size = 128;
		auto* tile = scene->FindGameObject("Footsteps_KitchenTile");
		Require(tile && SceneManager::GetInstance().IsEditMode(), "editor tile");
		auto window = CreateWindowExW(0, L"STATIC", L"Surface test", WS_OVERLAPPEDWINDOW,
			0, 0, Size, Size, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "surface window");
		{
			Renderer renderer;
			Require(SUCCEEDED(renderer.InitWindow(Size, Size, window)), "surface renderer");
			const auto center = tile->GetTransform()->GetWorldPosition();
			Matrix view = DirectX::XMMatrixLookAtLH(center + Vector3::UnitY * 120, center, Vector3::UnitZ);
			Matrix projection = DirectX::XMMatrixOrthographicLH(160, 160, 1, 300);
			const auto draw = [&](bool visible)
			{
				renderer.BeginScenePass();
				renderer.SetViewMatrix(&view);
				renderer.SetProjectionMatrix(&projection);
				renderer.BeginDrawDebugPass();
				Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target;
				auto* context = Renderer::GetDeviceContext();
				context->OMGetRenderTargets(1, target.GetAddressOf(), nullptr);
				const float blue[4] = { 0, 0, 1, 1 };
				context->ClearRenderTargetView(target.Get(), blue);
				DebugDrawSettings::SetCategoryEnabled(DebugView::Scene, DebugDrawCategory::Sound, visible);
				DebugDrawSettings::BeginView(DebugView::Scene);
				DebugDraw::BeginViewPass();
				tile->DrawDebugComponents(&renderer);
				DebugDraw::DrawDebugPrimitive(&renderer);
				DebugDraw::EndViewPass();
				DebugDrawSettings::EndView();
				std::array<int, 3> rgb{};
				ForEachReadbackRow(GetBoundTarget().Get(), [&](UINT y, const std::uint8_t* row)
				{
					if (y == Size / 2)
					{
						const auto* pixel = row + 4 * (Size / 2);
						rgb = { pixel[0], pixel[1], pixel[2] };
					}
				});
				std::cout << "Surface " << visible << " RGB " << rgb[0] << " " << rgb[1] << " " << rgb[2] << std::endl;
				return rgb;
			};
			const auto fill = draw(true);
			const auto hidden = draw(false);
			DebugDrawSettings::SetCategoryEnabled(DebugView::Scene, DebugDrawCategory::Sound, true);
			// 青い背景に黄のタイルを25%重ねる。二重描画でも枠線だけでもこの色にはならない。
			Require(std::abs(fill[0] - 64) <= 1 && std::abs(fill[1] - 57) <= 1 &&
				std::abs(fill[2] - 204) <= 1, "surface alpha");
			Require(hidden == std::array<int, 3>{ 0, 0, 255 }, "hidden surface");
		}
		DestroyWindow(window);
	}

	/**
	 * @brief 角の前でテレビを動かし、回折音が消えても透過音が残ることを確かめる
	 * @param scene テレビと廊下があるアルファシーン
	 */
	void CheckMovingSource(Scene* scene)
	{
		auto listener = SpatialSound::Listener();
		auto* tv = scene->FindGameObject("Television");
		Require(listener.player && tv, "moving source setup");
		auto* pose = tv->GetTransform();
		const auto original = pose->GetWorldPosition();
		listener.player->GetTransform()->SetWorldPosition({ 156, 1, 36 });
		listener.position = { 156, 11, 36 };
		pose->SetWorldPosition({ 137, 10, 86 });
		SpatialSound moving(original, tv->GetUUID(), 150, true, 5);
		moving.Update(listener, 0);
		const auto initial = moving.Bend();
		Require(initial.gain > 0 && moving.Direct().origin.y == 15, "raised speaker and initial bend");
		pose->SetWorldPosition({ 137, 10, 85 });
		moving.Update(listener, 0.1f);
		Require(moving.Bend().gain > 0 && moving.Bend().gain < initial.gain &&
			moving.Bend().origin == initial.origin, "fade at last audible corner");
		moving.Update(listener, 0.1f);
		Require(moving.Bend().gain == 0 && moving.Direct().gain > 0.35f, "wall remains audible");
		pose->SetWorldPosition({ 137, 10, 86 });
		moving.Update(listener, 0.1f);
		Require(moving.Bend().gain > 0 && moving.Bend().gain < initial.gain, "fade back in");
		moving.Update(listener, 0.1f);
		Require(std::abs(moving.Bend().gain - initial.gain) < 0.001f, "restored bend");

		// 廊下の直線上にテレビを置き、歩行経路に角がなくても脇を通れることを確認する。
		listener.player->GetTransform()->SetWorldPosition({ 156, 1, 60 });
		listener.position = { 156, 11, 60 };
		const Vector3 source(156, 4, 96);
		std::vector<Vector3> route;
		Require(NavigationSystem::GetInstance().FindPath(source, listener.player->GetTransform()->GetWorldPosition(), route)
			&& route.size() == 2, "straight hallway on navmesh");
		SpatialSound obstacle(source, {}, 150, false);
		obstacle.Update(listener, 0);
		Require(obstacle.Direct().cutoffHz == 0, "hallway clear");
		const float clearGain = obstacle.Direct().gain;
		pose->SetWorldPosition({ 156, 0, 78 });
		obstacle.Update(listener, 0.2f);
		Require(obstacle.Direct().cutoffHz > 0 && obstacle.Bend().gain > 0, "detour around object");
		pose->SetWorldPosition(original);
		obstacle.Update(listener, 0.1f);
		Require(obstacle.Direct().cutoffHz == 0 && obstacle.Bend().gain > 0 &&
			std::abs(obstacle.Direct().gain + obstacle.Bend().gain - clearGain) < 0.001f, "fade into direct sound");
		obstacle.Update(listener, 0.1f);
		Require(obstacle.Bend().gain == 0 && obstacle.Direct().gain == clearGain, "fully clear again");
	}

	/** @brief 実際の建物・経路データを使い、見通しのある音と壁越しの音を確認する */
	void CheckRoutes(Scene* scene)
	{
		auto listener = SpatialSound::Listener();
		Require(listener.player && NavigationSystem::GetInstance().IsReady(), "player/navmesh");
		// 編集用のシーン内だけで扉を開放し、壁の端を通って廊下へ出られるようにする。
		for (auto* object : scene->GetRawCurrentSceneGameObjects())
		{
			if (object->GetName() == "HouseDoor_Standard") object->SetActive(false);
		}
		listener.player->GetTransform()->SetWorldPosition({ 155, 1, 90 });
		listener.position = { 155, 10, 90 };
		SpatialSound clear({ 154, 1, 86 }, {}, 150, false);
		clear.Update(listener, 0);
		Require(clear.Direct().gain > 0 && clear.Direct().cutoffHz == 0 && clear.Bend().gain == 0, "clear");
		SpatialSound wall({ 110, -8, 60 }, {}, 220, false);
		wall.Update(listener, 0);
		const float distance = (wall.Direct().origin - listener.position).Length();
		Require(wall.Direct().cutoffHz == 1500 &&
			std::abs(wall.Direct().gain - 0.6f * (1.0f - distance / 150.0f)) < 0.001f, "transmission");
		SpatialSound shortRange({ 110, -8, 60 }, {}, 50, false);
		shortRange.Update(listener, 0);
		Require(shortRange.Direct().gain == 0 && shortRange.Bend().gain == 0, "short range");
		SpatialSound bend({ 145, -8, -60 }, {}, 220, false);
		bend.Update(listener, 0);
		Require(bend.Bend().gain > 0 && bend.Direct().cutoffHz > 0 && bend.Direct().gain == 0, "distant bend");
		Require(bend.Bend().gain + bend.Direct().gain <= 1.0f, "combined gain");
	}

	/** @brief 再生位置を共有した二経路が、ポーズと発生元別の停止を通せることを調べる */
	void CheckPlayback(Scene* scene)
	{
		auto& sound = SoundManager::GetInstance();
		sound.SetMasterVolume(0);
		auto* enemy = scene->FindGameObject("Enemy");
		Require(enemy != nullptr, "enemy");
		SoundEmitRequest request{};
		const auto listener = SpatialSound::Listener();
		auto* camera = listener.player->GetComponentInChildren<FirstPersonCamera>();
		Require(camera != nullptr, "player camera");
		auto* pose = camera->GetOwner()->GetTransform();
		const Vector3 right = listener.up.Cross(listener.front);
		request.position = listener.position + right * 3.0f;
		request.isFootstep = true;
		request.source = enemy;
		request.seLabel = SELabel::EnemyFootstep01;
		auto& events = SoundEventSystem::GetInstance();
		events.Emit(request);
		events.Update(0.016f);
		Require(sound.IsSEPlaying(*request.seLabel, enemy), "spatial voice");
		const auto rightMix = sound.GetDirectLevels(*request.seLabel, enemy);
		Require(rightMix[1] > rightMix[0], "right pan");
		// 音を鳴らし直さず、視点を反転させた時点で左右が入れ替わる。
		pose->SetLocalRotation(pose->GetLocalRotation() *
			Quaternion::CreateFromAxisAngle(Vector3::UnitY, DirectX::XM_PI));
		events.Update(0.016f);
		const auto leftMix = sound.GetDirectLevels(*request.seLabel, enemy);
		Require(leftMix[0] > leftMix[1], "left pan after turn");
		Require(sound.PauseGameAudio() && sound.ResumeGameAudio(), "pause and resume");
		events.Update(0.12f);
		sound.StopSE(*request.seLabel, enemy);
		Require(!sound.IsSEPlaying(*request.seLabel, enemy), "stop");
		sound.StopAll();
		events.Clear();
	}
}

/** @brief アルファシーンの建物で音響処理の一連の動作を確認する */
int main()
{
	try
	{
		CheckMath();
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(std::filesystem::current_path() / "assets");
		SoundDataBase::GetInstance().Init("assets/Sound/SoundDatabase.json");
		auto& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		auto* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene");
		scene->StartEditor();
		scene->UpdateEditor(0);
		CheckFloors();
		CheckSurfaceDrawing(scene);
		CheckMovingSource(scene);
		CheckRoutes(scene);
		CheckPlayback(scene);
		manager.Uninit();
		std::cout << "PASS: spatial audio, surfaces, paths, playback" << std::endl;
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << std::endl;
		std::_Exit(1);
	}
}
