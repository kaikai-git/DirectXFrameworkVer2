#include "Component/Enemy/EnemyAIController.h"
#include "Component/Enemy/EnemyAnimator.h"
#include "Component/Enemy/EnemyMover.h"
#include "Component/Gimmick/GrandfatherClock.h"
#include "Component/Item/ItemComponent.h"
#include "Component/NavMesh/NavMeshAgent.h"
#include "Asset/AssetRegistry.h"
#include "CameraComponent.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "ISoundObserver.h"
#include "IAnimationEventReceiver.h"
#include "NavigationSystem.h"
#include "RenderTestSupport.h"
#include "Renderer.h"
#include "ResolvedSoundEvent.h"
#include "SceneManager.h"
#include "Animation/Animator.h"
#include "Animation/AnimationEventSound.h"
#include "SkeletalMeshRenderer.h"
#include "SoundDataBase.h"
#include "SoundEventSystem.h"
#include "Transform.h"
#include "EngineTestSupport.h"
#include "PatrolTestSupport.h"
#include <ScreenGrab.h>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>
#include <wincodec.h>
#include "RuntimeTestSupport.h"
#pragma comment(lib, "windowscodecs.lib")

using namespace DirectX::SimpleMath;

namespace
{
	constexpr const char* CookAnimation = "Warden_Kitchen_Work_Loop_v26";
	constexpr const char* WalkAnimation = "Warden_DragWalk_v30";
	constexpr float FrameTime = 1.0f / 60.0f;
	// 調理アニメーションで鉈がまな板に当たる時刻（秒）。アニメーションの鉈のボーンが最も低くなるtickから求めた値。
	constexpr float ExpectedChopTimes[] = { 104.0f / 60.0f, 198.0f / 60.0f, 288.0f / 60.0f, 532.0f / 60.0f };

	/** @brief 発生した音を、発生した時刻と一緒に記録する */
	class SoundRecorder : public ISoundObserver
	{
	public:
		struct Record
		{
			ResolvedSoundEvent soundEvent;
			float time = 0.0f;	//記録を始めてからの経過時間
		};
		std::vector<Record> records;
		float currentTime = 0.0f;
		void OnSoundEmitted(const ResolvedSoundEvent& soundEvent) override { records.push_back({ soundEvent, currentTime }); }
	};

	/** @brief PlaySE の通知を受けた時点でゲームに届いていた音の数を記録する */
	class SoundOrderProbe : public Component, public IAnimationEventReceiver
	{
		DECLARE_COMPONENT(SoundOrderProbe)
	public:
		SoundOrderProbe(GameObject* owner, int order, const SoundRecorder& recorder)
			: Component(owner, order), mRecorder(recorder) {}
		void OnAnimationEvent(const AnimationEventInfo& info) override
		{
			if (info.animationEvent.name == PlaySEEventName) mCountAtEvent = mRecorder.records.size();
		}
		std::optional<size_t> mCountAtEvent; ///< 未通知と、音を鳴らす前に届いた通知を区別する
	private:
		const SoundRecorder& mRecorder; ///< 同じ更新で観測した発音の記録
	};

	/**
	 * @brief 調理クリップの同じイベントを通過させ、コンポーネントの有無・重複・無効化で鳴る回数を確認する
	 * @details
	 * - 音声コンポーネントを持たないモデルで再生し、通知だけでは音が出ないことを調べる
	 * - 音声コンポーネントの前後で通知順を記録し、重複・無効化・削除時に鳴る回数と発生元を調べる
	 * - 同じイベントを試聴し、ゲーム側へ音やクリップのイベントが届かないことを確かめる
	 */
	void TestEventSoundReceivers()
	{
		GameObject actor;
		auto* animator = actor.AddComponent<Animator>();
		auto* skin = actor.AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh_v30");
		animator->SetAnimation(CookAnimation);
		const Vector3 position(12.0f, 3.0f, -5.0f);
		actor.GetTransform()->SetWorldPosition(position);
		SoundRecorder recorder;
		auto playFirstChop = [&]()
		{
			recorder.records.clear();
			animator->SetAnimationPhase(0.0f);
			SoundEventSystem::GetInstance().AddObserver(&recorder);
			StepRuntime(animator, ExpectedChopTimes[0] + FrameTime);
			SoundEventSystem::GetInstance().RemoveObserver(&recorder);
			return recorder.records.size();
		};

		Require(playFirstChop() == 0, "PlaySE without sound receiver");
		auto* first = actor.AddComponent<AnimationEventSound>();
		// 同じ更新順なら追加順が効き、後から付けても小さい更新順のコンポーネントには先に届く。
		auto* afterSound = actor.AddComponent<SoundOrderProbe>(first->GetUpdateOrder(), recorder);
		auto* beforeSound = actor.AddComponent<SoundOrderProbe>(first->GetUpdateOrder() - 1, recorder);
		Require(playFirstChop() == 1, "Single PlaySE receiver");
		Require(beforeSound->mCountAtEvent == 0 && afterSound->mCountAtEvent == 1, "PlaySE receiver order");
		const auto& emitted = recorder.records.front().soundEvent;
		Require(emitted.source == &actor && emitted.position == position && emitted.seLabel == SELabel::CuttingA,
			"PlaySE uses owner, world position and event label");
		actor.AddComponent<AnimationEventSound>();
		actor.StartRuntime();
		Require(playFirstChop() == 1, "Duplicate PlaySE receiver must not double sound");
		first->SetEnabled(false);
		Require(playFirstChop() == 0, "Disabled first receiver must stay silent with duplicate");
		actor.RemoveComponent(first);
		Require(playFirstChop() == 1, "Remaining receiver becomes first after removal");
		skin->SetEnabled(false);
		Require(playFirstChop() == 1, "PlaySE must fire with the renderer disabled");
		skin->SetEnabled(true);
		skin->SetModel("");
		Require(playFirstChop() == 1, "PlaySE must fire with no model bound");
		skin->SetModel("Warden_Mesh_v30");

		recorder.records.clear();
		beforeSound->mCountAtEvent.reset();
		SoundEventSystem::GetInstance().AddObserver(&recorder);
		skin->PreviewPlaybackEvents(animator->GetBlender().GetFiredEvents());
		SoundEventSystem::GetInstance().RemoveObserver(&recorder);
		Require(recorder.records.empty() && !beforeSound->mCountAtEvent, "Preview is local to the editor");
		SoundEventSystem::GetInstance().Clear();
	}

	/** @brief 検証に使う敵のComponentのフィクスチャ */
	struct EnemyParts
	{
		GameObject* object = nullptr;
		EnemyAIController* ai = nullptr;
		EnemyAnimator* animator = nullptr;
		EnemyMover* mover = nullptr;
		NavMeshAgent* agent = nullptr;
		Animator* playback = nullptr; ///< 調理音のイベントをAIの更新前に進める再生コンポーネント

		/**
		 * @brief ゲームと同じ順に1フレーム分だけ敵を更新する
		 * @details
		 * - クリップを進めて、今回の調理音を通知する
		 * - AIの判断と移動を更新し、その結果から次のモーションを選ぶ
		 * - 姿勢を全員の更新後に使う経路で確定する
		 * @param deltaTime 経過時間
		 */
		void Update(float deltaTime) const
		{
			StepRuntime(playback, deltaTime);
			StepRuntime(ai, deltaTime);
			StepRuntime(mover, deltaTime);
			StepRuntime(agent, deltaTime);
			StepRuntime(animator, deltaTime);
			object->LateUpdateRuntime();
		}
	};

	/**
	 * @brief 本番のパス順で1フレーム描いて画像に保存する
	 * @param renderer 描画先のRenderer
	 * @param scene 描画するシーン
	 * @param eye カメラの位置
	 * @param target カメラの注視点
	 * @param filePath 保存先
	 */
	void Capture(Renderer& renderer, Scene* scene, const Vector3& eye, const Vector3& target, const std::filesystem::path& filePath)
	{
		Matrix view = DirectX::XMMatrixLookAtLH(eye, target, Vector3::UnitY);
		Matrix projection = DirectX::XMMatrixPerspectiveFovLH(
			DirectX::XMConvertToRadians(CameraComponent::FieldOfViewDegrees), 1280.0f / 720.0f, 0.1f, 1000.0f);
		RenderScenePasses(renderer, scene, view, projection);
		renderer.ApplyPostProcess(true);
		const Microsoft::WRL::ComPtr<ID3D11Texture2D> target2D = GetBoundTarget();
		Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), target2D.Get(),
			GUID_ContainerFormatPng, filePath.c_str())), "Save image");
	}

	/**
	 * @brief AlphaSceneで、キッチンの敵が調理を続け、包丁の音を鳴らし、古時計の鐘にだけ気付いて向かうことを確かめる
	 * @param outputDir 確認用の画像の保存先
	 */
	void TestKitchenCookingAndClock(const std::filesystem::path& outputDir)
	{
		auto& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		scene->StartEditor();
		// AlphaSceneでは敵を巡回から始める設定にしているため、調理の振る舞いを確かめるこのテストでは、
		// Play前に調理から始める設定へ切り替える。キッチンでの位置と向きはシーンに置かれたものをそのまま使う。
		GameObject* kitchenEnemy = scene->FindGameObject("Enemy");
		Require(kitchenEnemy != nullptr && kitchenEnemy->GetComponent<EnemyAIController>(), "AlphaScene must contain the enemy AI");
		kitchenEnemy->GetComponent<EnemyAIController>()->LoadComponent({ {"StartCooking", true} });
		// AlphaSceneの敵には巡回地点が配置されていない。古時計を調べ終えた後に巡回へ移ることを確かめるため、検証用の経路を与える。
		// 経路のComponentはAIの開始時に取得されるので、Play前に追加しておく。
		if (!kitchenEnemy->GetComponent<PatrolRouteComponent>())
		{
			kitchenEnemy->AddComponent<PatrolRouteComponent>();
		}
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		StepRuntime(scene, 0.0f);
		StepRuntime(scene, 0.0f);
		Require(NavigationSystem::GetInstance().IsReady(), "AlphaScene navigation must load");

		EnemyParts enemy;
		enemy.object = scene->FindGameObject("Enemy");
		Require(enemy.object != nullptr, "AlphaScene must contain the enemy");
		// 地点はNavMeshの上から選ぶため、NavMeshが読み込まれた後に置く。敵は調理から始まるので、巡回へ移る前に間に合う。
		AddPatrolPointsAroundEnemy(enemy.object, 2);
		enemy.ai = enemy.object->GetComponent<EnemyAIController>();
		enemy.animator = enemy.object->GetComponent<EnemyAnimator>();
		enemy.mover = enemy.object->GetComponent<EnemyMover>();
		enemy.agent = enemy.object->GetComponent<NavMeshAgent>();
		enemy.playback = enemy.object->GetComponent<Animator>();
		Require(enemy.ai && enemy.animator && enemy.mover && enemy.agent && enemy.playback, "Enemy must have its AI, animation and movement");

		// プレイヤーが視界に入って追跡へ移らないよう、検証中は家の外の遠くへ離しておく。
		GameObject* player = scene->FindGameObjectWithTag(Tag::Player);
		Require(player != nullptr, "AlphaScene must contain the player");
		player->GetTransform()->SetWorldPosition(Vector3(0.0f, -1000.0f, 0.0f));

		Require(enemy.ai->GetCurrentState() == EnemyStateType::Cook, "Kitchen enemy must start cooking");
		Require(enemy.animator->GetCurrentAnimationKey() == CookAnimation, "Cooking enemy must play the kitchen work loop");
		Require(!enemy.mover->HasPath(), "Cooking enemy must stay at its spot");
		const Vector3 cookingPosition = enemy.object->GetTransform()->GetWorldPosition();

		// 1ループ（10秒）より少し長く調理させ、振り下ろしの時刻にAとBの音が交互に鳴ることを確かめる。
		SoundRecorder recorder;
		SoundEventSystem::GetInstance().AddObserver(&recorder);
		for (int frame = 0; frame < 630; ++frame)
		{
			recorder.currentTime = (frame + 1) * FrameTime;
			enemy.Update(FrameTime);
		}
		std::vector<SoundRecorder::Record> cuts;
		for (const SoundRecorder::Record& record : recorder.records)
		{
			if (record.soundEvent.seLabel == SELabel::CuttingA || record.soundEvent.seLabel == SELabel::CuttingB)
			{
				cuts.push_back(record);
			}
		}
		Require(cuts.size() == 4, "One loop must chop four times, got " + std::to_string(cuts.size()));
		for (std::size_t index = 0; index < cuts.size(); ++index)
		{
			const SELabel expectedLabel = index % 2 == 0 ? SELabel::CuttingA : SELabel::CuttingB;
			Require(cuts[index].soundEvent.seLabel == expectedLabel, "Chops must alternate between CuttingA and CuttingB");
			// 時刻を通過したフレームで鳴るので、予定の時刻から1フレーム以内に鳴る。
			const float delay = cuts[index].time - ExpectedChopTimes[index];
			Require(delay >= 0.0f && delay <= FrameTime + 0.0001f,
				"Chop " + std::to_string(index) + " must sound when the cleaver hits, at " + std::to_string(cuts[index].time));
			Require(cuts[index].soundEvent.source == enemy.object, "Chop sound must come from the enemy");
			Require(cuts[index].soundEvent.affectsGameplay && cuts[index].soundEvent.maxDistance > 0.0f,
				"Chop sound must fade with distance for the player");
		}
		Require(enemy.ai->GetCurrentState() == EnemyStateType::Cook, "Enemy must not react to its own chopping");

		// 次に鉈がまな板に当たる瞬間まで進め、その姿を肩越しと横から描いて残す。
		const std::size_t recordedBeforeChop = recorder.records.size();
		for (int frame = 0; frame < 180 && recorder.records.size() == recordedBeforeChop; ++frame)
		{
			enemy.Update(FrameTime);
		}
		Require(recorder.records.size() > recordedBeforeChop, "Next chop must come within the loop");
		constexpr UINT Width = 1280;
		constexpr UINT Height = 720;
		HWND window = CreateWindowExW(0, L"STATIC", L"Enemy cooking test", WS_OVERLAPPEDWINDOW, 0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");
		Vector3 forward = enemy.object->GetTransform()->GetForward();
		forward.y = 0.0f;
		forward.Normalize();
		const Vector3 right = Vector3::UnitY.Cross(forward);
		const Vector3 chest = cookingPosition + Vector3::UnitY * 18.0f;
		std::cout << "Cooking position (" << cookingPosition.x << ", " << cookingPosition.y << ", " << cookingPosition.z
			<< ") forward (" << forward.x << ", " << forward.z << ")\n";
		Capture(renderer, scene, chest - forward * 22.0f + right * 8.0f + Vector3::UnitY * 10.0f, chest + forward * 8.0f, outputDir / "enemy_cooking_back.png");
		Capture(renderer, scene, chest + right * 30.0f + forward * 6.0f + Vector3::UnitY * 4.0f, chest + forward * 4.0f, outputDir / "enemy_cooking_side.png");
		renderer.UninitWindow();
		DestroyWindow(window);

		// 調理に集中しているので、近くで瓶が割れても、走る足音がしても持ち場を離れない。
		for (const SELabel label : { SELabel::GlassCrack, SELabel::Dash })
		{
			SoundEmitRequest noise{};
			noise.seLabel = label;
			noise.position = cookingPosition + Vector3(10.0f, 0.0f, 0.0f);
			SoundEventSystem::GetInstance().Emit(noise);
			enemy.Update(FrameTime);
			Require(enemy.ai->GetCurrentState() == EnemyStateType::Cook && !enemy.mover->HasPath(),
				std::string("Cooking enemy must ignore ") + EnumUtility::GetName(label));
		}

		// プレイヤーが古時計に分針を取り付けると鐘が鳴り、敵はそれに気付いて時計へ向かう。
		GameObject* clockObject = scene->FindGameObject("Clock");
		GameObject* minuteHandObject = scene->FindGameObject("ClockMinuteHand");
		Require(clockObject && minuteHandObject, "AlphaScene must contain the clock and its minute hand");
		auto* clock = clockObject->GetComponent<GrandfatherClock>();
		auto* minuteHand = minuteHandObject->GetComponent<ItemComponent>();
		Require(clock && minuteHand, "Clock must accept the minute hand");
		ItemUseContext context{};
		context.user = player;
		context.target = clockObject;
		recorder.records.clear();
		Require(minuteHand->Use(context) == ItemUseResult::Consumed, "Installing the minute hand must succeed");
		Require(!recorder.records.empty() && recorder.records.front().soundEvent.seLabel == SELabel::ClockChime, "Installing the minute hand must ring the clock");

		enemy.Update(FrameTime);
		Require(enemy.ai->GetCurrentState() == EnemyStateType::Investigate, "Cooking enemy must notice the clock chime");
		Require(enemy.mover->HasPath(), "Enemy must find a path toward the clock");

		// 時計まで歩かせる。続けて鳴る鐘も時計の位置なので、行き先は変わらない。
		const Vector3 clockPosition = clockObject->GetTransform()->GetWorldPosition();
		bool hasWalked = false;
		recorder.records.clear();
		// 足音の候補を2つにし、直前と違う音を選ぶので交互に鳴ることを確かめる。
		// SEが削除・改名された場合を想定して存在しない名前も混ぜ、それが無視されることも合わせて確かめる。
		enemy.mover->LoadComponent({ { "WalkFootstepSounds", nlohmann::json::array({ "EnemyWalk", "Walk", "NotASound" }) } });
		// 保存すると鳴らせる名前だけの配列になる。それを読み戻した候補で以降の足音を鳴らし、保存と読み込みで候補が変わらないことを確かめる。
		const nlohmann::json savedMover = enemy.mover->SaveComponent();
		Require(savedMover.contains("WalkFootstepSounds") &&
			savedMover["WalkFootstepSounds"] == nlohmann::json::array({ "EnemyWalk", "Walk" }),
			"Footstep candidates must be saved as an array of SE names");
		enemy.mover->LoadComponent(savedMover);
		// 歩きのクリップだけを1.5倍速にし、足運びに合わせて足音の間隔も縮むことを確かめる。
		constexpr float WalkAnimationSpeed = 1.5f;
		enemy.animator->LoadComponent({ { "WalkAnimationSpeed", WalkAnimationSpeed } });
		for (int frame = 0; frame < 60 * 60 && !enemy.mover->HasArrived(); ++frame)
		{
			recorder.currentTime = (frame + 1) * FrameTime;
			StepRuntime(clock, FrameTime);
			enemy.Update(FrameTime);
			hasWalked = hasWalked || enemy.animator->GetCurrentAnimationKey() == WalkAnimation;
			Require(enemy.ai->GetCurrentState() == EnemyStateType::Investigate, "Enemy must keep heading to the clock");
		}
		Require(enemy.mover->HasArrived(), "Enemy must reach the clock");
		Require(hasWalked, "Enemy must walk to the clock");

		// 足音は歩きのクリップに置いたFootstepイベントで鳴る。左右の足が着く0秒と0.6秒に置いてあるので、
		// 同じ足音が二重に鳴らなければ、足音の間隔は半周期をクリップの再生速度で割った長さより短くならない。
		const float stepInterval = 0.6f / WalkAnimationSpeed;
		std::vector<SoundRecorder::Record> footsteps;
		for (const SoundRecorder::Record& record : recorder.records)
		{
			if (record.soundEvent.seLabel == SELabel::EnemyWalk || record.soundEvent.seLabel == SELabel::Walk ||
				record.soundEvent.seLabel == SELabel::EnemyDash)
			{
				footsteps.push_back(record);
			}
		}
		std::cout << "Enemy made " << footsteps.size() << " footsteps on the way to the clock\n";
		Require(footsteps.size() >= 3, "Walking enemy must make footsteps, got " + std::to_string(footsteps.size()));
		bool hasHalfCycleStep = false;
		for (std::size_t index = 0; index < footsteps.size(); ++index)
		{
			const ResolvedSoundEvent& footstep = footsteps[index].soundEvent;
			Require(footstep.seLabel != SELabel::EnemyDash, "Investigating enemy must make walking footsteps");
			Require(footstep.source == enemy.object, "Footstep must come from the enemy");
			// 足音の音量は揺らさず、データベースで決めた基準音量のまま鳴らす。
			Require(footstep.volumeMultiplier == 1.0f, "Footstep volume must stay at the database volume");
			if (index == 0)
			{
				continue;
			}
			Require(footstep.seLabel != footsteps[index - 1].soundEvent.seLabel, "Footsteps must alternate between the two candidates");
			const float interval = footsteps[index].time - footsteps[index - 1].time;
			Require(interval >= stepInterval - 2.0f * FrameTime, "Footsteps must not repeat within half a walk cycle, got " + std::to_string(interval));
			hasHalfCycleStep = hasHalfCycleStep || std::fabs(interval - stepInterval) <= FrameTime + 0.0001f;
		}
		Require(hasHalfCycleStep, "Steady walking must step every half walk cycle at the walk animation speed");
		Vector3 gap = enemy.object->GetTransform()->GetWorldPosition() - clockPosition;
		gap.y = 0.0f;
		std::cout << "Enemy stopped " << gap.Length() << " from the clock\n";
		Require(gap.Length() < 40.0f, "Enemy must stop near the clock, distance " + std::to_string(gap.Length()));

		// 調べ終えたら巡回へ移り、キッチンへは戻らない。
		for (int frame = 0; frame < 60 * 10 && enemy.ai->GetCurrentState() == EnemyStateType::Investigate; ++frame)
		{
			enemy.Update(FrameTime);
		}
		Require(enemy.ai->GetCurrentState() == EnemyStateType::Patrol, "Enemy must patrol after investigating the clock");

		SoundEventSystem::GetInstance().RemoveObserver(&recorder);
		SoundEventSystem::GetInstance().Clear();
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}
}

/** @brief キッチンで調理する敵の、アニメーション・包丁の音・物音への反応・古時計への移動を検証する */
int main()
{
	const auto projectDir = std::filesystem::current_path();
	auto& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");
		Require(!AssetRegistry::GetInstance().GetSoundPath("SE_CuttingA").empty() &&
			!AssetRegistry::GetInstance().GetSoundPath("SE_CuttingB").empty(), "Cutting sounds must be registered assets");
		Require(SoundDataBase::GetInstance().GetDefinition(SELabel::CuttingA).assetKey == "SE_CuttingA" &&
			SoundDataBase::GetInstance().GetDefinition(SELabel::CuttingB).assetKey == "SE_CuttingB",
			"Sound database must map the cutting labels to their sounds");

		const auto outputDir = projectDir.parent_path() / "x64/EnemyCookingTests";
		std::filesystem::create_directories(outputDir);
		TestEventSoundReceivers();
		TestKitchenCookingAndClock(outputDir);

		manager.Uninit();
		std::cout << "PASS: kitchen cooking animation, alternating chop sounds, ignoring other noises, walking to the clock with footstep events and patrolling\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		// シーンを残したまま静的オブジェクトの破棄へ進むとプロセスが終了しない場合があるため、ここで終える。
		std::_Exit(1);
	}
}
