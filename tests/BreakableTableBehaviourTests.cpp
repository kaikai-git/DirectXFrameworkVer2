#include "AI/EnemyAIBlackBoard.h"
#include "AI/EnemyAIContext.h"
#include "AI/EnemyStateMachine.h"
#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "Component/Environment/BreakableTableBehaviour.h"
#include "ComponentFactory.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyAnimator.h"
#include "Enemy/EnemyAttack.h"
#include "WeaponHitboxFixture.h"
#include "SkeletalMeshRenderer.h"
#include "Animation/Animator.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyVision.h"
#include "GameObject.h"
#include "MeshRenderer.h"
#include "NavMeshObstacle.h"
#include "NavigationSystem.h"
#include "ParticleEmitter.h"
#include "Physics/Physics.h"
#include "Prefab/PrefabUtility.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "SoundEventSystem.h"
#include "SoundManager.h"
#include "StaticMesh.h"
#include "TestSupport.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <vector>
#include "RuntimeTestSupport.h"

using DirectX::SimpleMath::Vector3;

namespace
{
	/**
	 * @brief 鉈と机が実際に重なったフレームで、通路・木片・破壊音の変化を検証する
	 * @details
	 * - 障害物を配置し、追跡から机を選択する条件を確かめる
	 * - 同じ振りの間に壁で遮られた候補と、壁を外した後の候補を調べる
	 * - 命中直後と破片の寿命が尽きた後に、経路・表示・音の状態を比較する
	 * @param draw ポーズを計算する描画先
	 */
	void TestTableAttack(Renderer& draw)
	{
		SceneManager& scenes = SceneManager::GetInstance();
		scenes.RequestChangeScene(SceneName::DebugScene);
		scenes.ApplyPendingChanges();
		Scene* scene = scenes.GetCurrentScene();
		Require(scene != nullptr, "The fixture scene must load");

		// 既存シーンのコライダーから離れた位置に床を焼き、机の遮断だけを検証する。
		const Vector3 origin(1000.0f, 0.0f, 1000.0f);
		const Vector3 enemyPosition = origin + Vector3(0, 0, -3.2f);
		const Vector3 playerPosition = origin + Vector3(0, 0, 4.0f);
		GameObject* table = PrefabUtility::InstantiatePrefab("TablePrefab");
		Require(table != nullptr, "The table prefab must instantiate");
		table->GetTransform()->SetWorldPosition(origin);
		table->GetTransform()->SetLocalRotation(0.0f, 0.0f, 0.0f);
		table->GetTransform()->SetLocalScale(1.0f, 1.0f, 1.0f);
		BreakableTableBehaviour* breakable = table->GetComponent<BreakableTableBehaviour>();
		BoxCollider* collider = table->GetComponent<BoxCollider>();
		NavMeshObstacle* obstacle = table->GetComponent<NavMeshObstacle>();
		MeshRenderer* renderer = table->GetComponent<MeshRenderer>();
		Require(breakable && collider && obstacle && renderer && renderer->GetStaticMesh(), "The prefab must contain the runtime table components");

		GameObject* enemy = GameObject::Instantiate("TableAttackEnemy");
		enemy->GetTransform()->SetWorldPosition(enemyPosition);
		EnemyAttack* attack = enemy->AddComponent<EnemyAttack>();
		EnemyMover* mover = enemy->AddComponent<EnemyMover>();
		Animator* playback = enemy->AddComponent<Animator>();
		SkeletalMeshRenderer* skin = enemy->AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
		playback->SetAnimation("Warden_Player_Overhead_v26");
		// この経路と破片用の小型テストは机を等倍で使うため、鉈も机との比率に合わせて表示する。
		skin->SetLocalRenderMatrix(DirectX::SimpleMath::Matrix::CreateScale(0.026f) *
			DirectX::SimpleMath::Matrix::CreateRotationY(DirectX::XM_PI));
		playback->SetLoop(false);
		AttachTestBlade(*enemy, *GameObject::Instantiate("TestBlade"));
		GameObject* player = GameObject::Instantiate("TableAttackPlayer");
		player->GetTransform()->SetWorldPosition(playerPosition);
		// 音の減衰がある状態でも検証できるよう、元シーンの聞き手をテスト用のプレイヤーに差し替える。
		if (GameObject* originalPlayer = scene->FindGameObjectWithTag(Tag::Player))
		{
			originalPlayer->LoadGameObject({
				{ "Name", originalPlayer->GetName() }, { "Layer", static_cast<int>(originalPlayer->GetLayer()) },
				{ "Tag", static_cast<int>(Tag::Default) }
			});
		}
		player->LoadGameObject({ { "Name", player->GetName() }, { "Tag", static_cast<int>(Tag::Player) } });
		GameObject* wall = GameObject::Instantiate("TableAttackWall");
		wall->GetTransform()->SetWorldPosition(origin + Vector3(0.0f, 1.0f, -2.25f));
		BoxCollider* wallCollider = wall->AddComponent<BoxCollider>();
		wallCollider->SetSize(2.0f, 2.0f, 0.25f);
		scene->UpdateEditor(0.0f);

		Require(!attack->FindBlockingBreakable(playerPosition), "A wall before the table must shield it from attack");
		wallCollider->SetEnabled(false);
		Require(attack->FindBlockingBreakable(playerPosition) == table, "The table surface must be attackable even when its center is out of reach");

		const std::vector<float> vertices{
			988, 0, 990, 988, 0, 1010, 1012, 0, 1010, 1012, 0, 990 };
		const std::vector<int> indices{ 0, 1, 2, 0, 2, 3 };
		const NavigationBuildSetting settings;
		NavigationSystem& navigation = NavigationSystem::GetInstance();
		Require(navigation.Build(vertices, indices, settings, {}, { obstacle->GetWorldVolume(settings.agentRadius) }), "The table fixture must bake");
		obstacle->RefreshBlock();
		Require(!navigation.IsStraightWalkable(enemyPosition, playerPosition), "The intact table must block the direct path");

		EnemyAIBlackBoard blackboard;
		blackboard.mPlayer = player;
		blackboard.mCanSeePlayer = true;
		blackboard.mLastKnownPlayerPosition = playerPosition;
		EnemyStateMachine machine;
		EnemyAIContext context;
		context.stateMachine = &machine;
		context.enemyAIBlackBoard = &blackboard;
		context.enemyMover = mover;
		context.enemyAttack = attack;
		context.enemyAnimator = enemy->AddComponent<EnemyAnimator>();
		context.enemyAnimator->StartRuntime();
		machine.Init(&context, EnemyStateType::Chase);
		machine.Update(0.0f);
		Require(machine.GetCurrentState() == EnemyStateType::Attack && context.breakTarget.Get() == table, "Chase must select the table for the normal attack state");
		SoundEventSystem& soundEvents = SoundEventSystem::GetInstance();
		SoundManager& sound = SoundManager::GetInstance();

		// 振り上げている間に別の物が挟まった場合は、選択済みの机にも攻撃が届かない。
		wallCollider->SetEnabled(true);
		wallCollider->SetSize(3, 12, 0.25f);
		constexpr float TickSeconds = 1.0f / 60.0f;
		for (int frame = 0; frame < 180 && playback->GetAnimationTime() < 78 * TickSeconds; ++frame)
		{
			StepRuntime(playback, TickSeconds);
			skin->GetOwner()->LateUpdateRuntime();
			skin->Draw(&draw);
			machine.Update(TickSeconds);
		}
		StepRuntime(playback, 2.5f);
		skin->GetOwner()->LateUpdateRuntime();
		skin->Draw(&draw);
		machine.Update(TickSeconds);
		Require(breakable->CanBreak() && machine.GetCurrentState() == EnemyStateType::Chase, "A blocked swing must leave the table intact");
		soundEvents.Update(0.0f);
		Require(!sound.IsSEPlaying(SELabel::TableBreak, enemy), "A blocked swing must not play the table break sound");

		// 細い障害物が机の中央を隠していても、狙った端が見えていれば同じ方向で命中する。
		wallCollider->SetSize(0.2f, 2.0f, 0.25f);
		blackboard.mLastKnownPlayerPosition = playerPosition + Vector3::Right * 2.5f;
		Require(!attack->FindBlockingBreakable(playerPosition), "The center of the table must still be shielded");
		Require(attack->FindBlockingBreakable(blackboard.mLastKnownPlayerPosition) == table, "The side of the table must be reachable");
		machine.Update(0.0f);
		playback->SetAnimation("Warden_Player_Overhead_v26");
		playback->SetAnimationPhase(52.0f / 150.0f);
		skin->GetOwner()->LateUpdateRuntime();
		skin->Draw(&draw);
		machine.Update(TickSeconds);
		Require(breakable->CanBreak() && collider->IsEnabled(), "Windup must keep the table intact");
		soundEvents.Update(0.0f);
		Require(!sound.IsSEPlaying(SELabel::TableBreak, enemy), "Windup must not play the table break sound");

		const unsigned int generation = navigation.GetNavMeshGeneration();
		const unsigned int revision = navigation.GetPathRevision();
		// 狙いを確定した後に広い壁を差し込み、実際に接触が始まっても机が壊れないことを確かめる。
		wallCollider->SetSize(4, 12, 0.25f);
		for (int frame = 0; frame < 180 && playback->GetAnimationTime() < 69 * TickSeconds; ++frame)
		{
			StepRuntime(playback, TickSeconds);
			skin->GetOwner()->LateUpdateRuntime();
			skin->Draw(&draw);
			machine.Update(TickSeconds);
		}
		Require(breakable->CanBreak(), "Blocked contacts must not consume the swing");
		wallCollider->SetEnabled(false);
		for (int frame = 0; frame < 180 && playback->GetAnimationTime() < 73 * TickSeconds && breakable->CanBreak(); ++frame)
		{
			StepRuntime(playback, TickSeconds);
			skin->GetOwner()->LateUpdateRuntime();
			skin->Draw(&draw);
			machine.Update(TickSeconds);
		}
		Require(!breakable->CanBreak() && !collider->IsEnabled() && !renderer->IsEnabled(), "The hit must remove the intact table and its collision");
		Require(navigation.IsStraightWalkable(enemyPosition, playerPosition), "The hit must open the direct path immediately");
		Require(navigation.GetNavMeshGeneration() == generation && navigation.GetPathRevision() == revision + 1,
			"Breaking the table must invalidate routes without replacing the NavMesh");
		soundEvents.Update(0.0f);
		Require(sound.IsSEPlaying(SELabel::TableBreak, enemy), "SE_Break must start playing on the frame of the hit");
		sound.StopSE(SELabel::TableBreak, enemy);
		Require(!breakable->TryBreak(enemy) && navigation.GetPathRevision() == revision + 1, "Breaking the same table again must have no effect");
		soundEvents.Update(0.0f);
		Require(!sound.IsSEPlaying(SELabel::TableBreak, enemy), "An already broken table must not play the break sound again");
		wallCollider->SetEnabled(false);
		Require(!Physics::Raycast({ enemyPosition + Vector3::Up, Vector3::Backward, 6.0f }, enemy).isHit,
			"Broken furniture must leave no physical collider in the path");

		scene->UpdateEditor(0.0f);
		StepRuntime(breakable, 0.3f);
		std::size_t fragmentCount = 0;
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			if (object->GetName() == "TableFragment")
			{
				MeshRenderer* piece = object->GetComponent<MeshRenderer>();
				Require(piece && !piece->IsIncludedInNavMeshBake() && !object->GetComponent<BoxCollider>(), "Fragments must be visual only");
				const std::shared_ptr<StaticMesh> mesh = piece->GetStaticMesh();
				Require(mesh && mesh->GetBounds().IsValid(), "Each fragment must have a loaded mesh with valid bounds");
				// 破片の回転でモデル原点がずれるため、中心の変位で飛距離と高さを確かめる。
				Transform* transform = object->GetTransform();
				const Vector3 localCenter = mesh->GetBounds().GetCenter();
				const Vector3 offset = Vector3::Transform(localCenter, transform->GetWorldMatrix()) - (origin + localCenter);
				Require(offset.y > 1.5f, "The impact must launch all fragments sharply upward");
				Require(Vector3(offset.x, 0.0f, offset.z).Length() > 0.4f, "Fragments must scatter horizontally");
				// この机は無回転で配置しているため、クォータニオンのwから初期ポーズとの角度差を確かめる。
				Require(std::abs(transform->GetWorldRotation().w) < 0.6f, "Fragments must tumble visibly in flight");
				++fragmentCount;
			}
		}
		Require(fragmentCount == 36, "Twelve tabletop pieces and six pieces per leg must be created");

		GameObject* fragment = scene->FindGameObject("TableFragment");
		const Vector3 localCenter = fragment->GetComponent<MeshRenderer>()->GetStaticMesh()->GetBounds().GetCenter();
		const auto centerHeight = [&]()
		{
			return Vector3::Transform(localCenter, fragment->GetTransform()->GetWorldMatrix()).y;
		};
		float previousHeight = centerHeight();
		bool hasFallen = false;
		bool hasRebounded = false;
		// 最初の上昇と床での跳ね返りを区別するため、下降した後にもう一度上昇するかを追う。
		constexpr float FrameTime = 1.0f / 60.0f;
		// モデル中心をワールド座標へ変換した際の丸め誤差を移動と見なさない。
		constexpr float HeightTolerance = 0.001f;
		// 高く飛んだ天板の破片も、落下から跳ね返りまで観察できる時間を取る。
		constexpr int SettleFrameCount = 180;
		for (int frame = 0; frame < SettleFrameCount; ++frame)
		{
			StepRuntime(breakable, FrameTime);
			const float height = centerHeight();
			hasFallen |= height < previousHeight - HeightTolerance;
			hasRebounded |= hasFallen && height > previousHeight + HeightTolerance;
			previousHeight = height;
		}
		Require(hasRebounded, "A falling fragment must bounce on its first landing");
		const Vector3 settledPosition = fragment->GetTransform()->GetWorldPosition();
		StepRuntime(breakable, 0.1f);
		Require(fragment->GetTransform()->GetWorldPosition() == settledPosition, "A fragment must settle after its bounce");

		StepRuntime(breakable, 6.0f);
		scene->UpdateEditor(0.0f);
		Require(!scene->FindGameObject("TableFragment"), "The fragments must be removed after their lifetime");
		StepRuntime(playback, 2.5f);
		skin->GetOwner()->LateUpdateRuntime();
		skin->Draw(&draw);
		machine.Update(TickSeconds);
		Require(machine.GetCurrentState() == EnemyStateType::Chase, "The enemy must resume chasing after breaking the table");
	}

	/** @brief 実行中の机破壊で、木片と粉じんが一度だけ発生して寿命後に消えることを確かめる */
	void TestTableBreakParticles()
	{
		SceneManager& scenes = SceneManager::GetInstance();
		scenes.RequestEnterPlayMode();
		scenes.ApplyPendingChanges();
		Scene* scene = scenes.GetCurrentScene();
		Require(scene && scenes.IsRuntimeSession(), "Table break particles require a runtime scene");

		GameObject* table = PrefabUtility::InstantiatePrefab("TablePrefab");
		BreakableTableBehaviour* breakable = table ? table->GetComponent<BreakableTableBehaviour>() : nullptr;
		Require(breakable && breakable->TryBreak(nullptr), "The debug break must work without an attacker");
		Require(!breakable->TryBreak(nullptr), "The particle burst must be triggered once");
		scene->StartRuntime();

		GameObject* dustObject = scene->FindGameObject("Particle_TableBreakDust");
		GameObject* splinterObject = scene->FindGameObject("Particle_TableWoodSplinter");
		ParticleEmitter* dust = dustObject ? dustObject->GetComponent<ParticleEmitter>() : nullptr;
		ParticleEmitter* splinters = splinterObject ? splinterObject->GetComponent<ParticleEmitter>() : nullptr;
		Require(dust && dust->GetParticleSystem().GetParticles().size() == 26, "Breakage must emit a dust cloud");
		Require(splinters && splinters->GetParticleSystem().GetParticles().size() == 36, "Breakage must emit fine wooden splinters");
		const std::shared_ptr<const ParticleEffect>& effect = splinters->GetParticleSystem().GetEffect();
		Require(effect && effect->GetTextureTileCount() == 4 && !AssetRegistry::GetInstance().GetSpritePath(effect->textureKey).empty(),
			"Splinters must use the registered four-shape wood texture");

		// 長い1フレームはパーティクルのシミュレーションで切り詰められるため、通常のフレーム刻みで寿命まで進める。
		constexpr float FrameTime = 1.0f / 60.0f;
		for (int frame = 0; frame < 120; ++frame)
		{
			StepRuntime(dust, FrameTime);
			StepRuntime(splinters, FrameTime);
		}
		Require(dustObject->IsDestroyed() && splinterObject->IsDestroyed(), "The one-shot emitters must expire after the particles");
		scenes.RequestStopPlayMode();
		scenes.ApplyPendingChanges();
	}

	/**
	 * @brief AlphaSceneでクリップの振り下ろしに合わせて机を壊し、追跡へ戻ることを確かめる
	 * @details
	 * - 台所の机を追跡中の敵に選ばせ、描画した鉈で破壊してから通路を調べる
	 * - 攻撃時間の終了時に追跡へ戻り、設定と発見音が変わらないことを確かめる
	 * - 状態遷移と独立して、配布された咆哮クリップでもWardenの縮尺が保たれることを調べる
	 * @param draw 攻撃ポーズの描画先
	 */
	void TestAlphaTableAttack(Renderer& draw)
	{
		SceneManager& scenes = SceneManager::GetInstance();
		scenes.RequestChangeScene(SceneName::AlphaScene);
		scenes.ApplyPendingChanges();
		Scene* scene = scenes.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		scene->StartEditor();
		GameObject* table = scene->FindGameObject("Table");
		GameObject* enemy = scene->FindGameObject("Enemy");
		GameObject* player = scene->FindGameObjectWithTag(Tag::Player);
		BreakableTableBehaviour* breakable = table ? table->GetComponent<BreakableTableBehaviour>() : nullptr;
		EnemyAttack* attack = enemy ? enemy->GetComponent<EnemyAttack>() : nullptr;
		EnemyAIController* ai = enemy ? enemy->GetComponent<EnemyAIController>() : nullptr;
		EnemyVision* vision = enemy ? enemy->GetComponent<EnemyVision>() : nullptr;
		EnemyAnimator* animator = enemy ? enemy->GetComponent<EnemyAnimator>() : nullptr;
		SkeletalMeshRenderer* skeletalRenderer = enemy ? enemy->GetComponent<SkeletalMeshRenderer>() : nullptr;
		Animator* playback = enemy ? enemy->GetComponent<Animator>() : nullptr;
		Require(breakable && breakable->CanBreak() && attack && ai && vision && animator && skeletalRenderer && playback && player,
			"The Alpha kitchen must contain a breakable table, the enemy AI, and the player");

		const Vector3 start(71.691f, -9.948158f, 128.981f);
		const Vector3 end(71.691f, -9.948158f, 160.981f);
		enemy->GetTransform()->SetWorldPosition(start);
		enemy->GetTransform()->LookAt(end);
		player->GetTransform()->SetWorldPosition(end);
		NavigationSystem& navigation = NavigationSystem::GetInstance();
		Require(navigation.HasObstaclePolygons(table->GetUUID()), "The shipped NavMesh must contain the kitchen table polygons");
		Require(!navigation.IsStraightWalkable(start, end), "The intact kitchen table must block the direct path");

		// 机を狙うときに書き込まれる攻撃対象と、Inspectorが参照する設定値が干渉しないことを確かめる。
		// 机の両側に位置を固定し、視界に入っているマーカーを使って通常どおり追跡を始めさせる。
		vision->StartRuntime();
		ai->StartRuntime();
		animator->StartRuntime();
		StepRuntime(vision, 0.0f);
		Require(vision->CanSeeTarget(), "The Alpha enemy must see the player across the table before chasing");
		const nlohmann::json settings = ai->SaveComponent();
		constexpr float FrameTime = 1.0f / 60.0f;
		for (int frame = 0; frame < 360 && ai->GetCurrentState() != EnemyStateType::Chase; ++frame)
		{
			StepRuntime(ai, FrameTime);
		}
		Require(ai->GetCurrentState() == EnemyStateType::Chase, "The Alpha enemy must start chasing the detected player");
		Require(attack->FindBlockingBreakable(end) == table, "The Alpha enemy must be able to reach the table");
		StepRuntime(ai, 0.0f);
		Require(ai->GetCurrentState() == EnemyStateType::Attack, "The Alpha enemy must select the table for its attack");
		Require(ai->SaveComponent() == settings, "Selecting the table must preserve the AI settings shown in the Inspector");

		StepRuntime(animator, 0.0f);
		for (int frame = 0; frame < 180 && breakable->CanBreak(); ++frame)
		{
			// 通常の更新順と同じくAIは前回描画したポーズを使い、最後に更新したボーンを描画する。
			StepRuntime(playback, FrameTime);
			StepRuntime(ai, FrameTime);
			StepRuntime(animator, FrameTime);
			skeletalRenderer->GetOwner()->LateUpdateRuntime();
			skeletalRenderer->Draw(&draw);
			if (!breakable->CanBreak())
			{
				const float tick = playback->GetAnimationTime() * 60.0f;
				Require(tick >= 53 && tick < 74, "Kitchen table breaks on a drawn downswing");
			}
		}
		Require(!breakable->CanBreak(), "The Alpha enemy's attack must break the kitchen table");
		Require(ai->SaveComponent() == settings, "Breaking the table must preserve the AI settings shown in the Inspector");
		Require(navigation.IsStraightWalkable(start, end), "Breaking the kitchen table must open the direct path in the shipped NavMesh");
		Require(ai->GetCurrentState() == EnemyStateType::Attack, "The attack must finish its follow-through before chasing");

		SoundManager::GetInstance().StopSE(SELabel::Discovery, enemy);
		for (int frame = 0; frame < 180 && ai->GetCurrentState() == EnemyStateType::Attack; ++frame)
		{
			StepRuntime(playback, FrameTime);
			skeletalRenderer->GetOwner()->LateUpdateRuntime();
			skeletalRenderer->Draw(&draw);
			StepRuntime(ai, FrameTime);
		}
		Require(playback->GetPoseRecord().currentClipTime->hasReachedEnd, "Draw the final attack pose before chasing");
		StepRuntime(animator, 0.0f);
		Require(ai->GetCurrentState() == EnemyStateType::Chase, "The completed attack must resume chase");
		Require(!SoundManager::GetInstance().IsSEPlaying(SELabel::Discovery, enemy), "Returning to chase must not repeat the discovery sound");

		const std::shared_ptr<const AnimationClip> clip = ResourceManager::LoadAnimation(AssetRegistry::GetInstance().GetAnimationPath("Warden_Cross_Roar_v38"));
		Require(clip && clip->GetDurationSeconds() > 0.0, "The roar clip must contain animation frames");

		// リグの単位が他のクリップと一致しないと、再生時刻は正常に進んでも描画モデルだけが縮む。
		const SkeletalMesh* mesh = skeletalRenderer->GetMesh();
		std::vector<Vertex3D> vertices;
		const auto getModelHeight = [&](const AnimationClip* animation, float time)
		{
			mesh->BuildSkinnedVertices(animation, time, vertices);
			Require(!vertices.empty(), "The enemy must have skinned vertices");
			const auto [bottom, top] = std::minmax_element(vertices.begin(), vertices.end(),
				[](const Vertex3D& left, const Vertex3D& right) { return left.position.y < right.position.y; });
			return top->position.y - bottom->position.y;
		};
		const float bindHeight = getModelHeight(nullptr, 0.0f);
		Require(bindHeight > 0.0f, "The enemy must have a nonzero bind pose height");
		for (const float phase : { 0.0f, 0.25f, 0.5f, 0.75f, 0.99f })
		{
			const float height = getModelHeight(clip.get(), static_cast<float>(clip->GetDurationSeconds()) * phase);
			Require(height > bindHeight * 0.65f && height < bindHeight * 1.35f,
				"The roar must preserve the Warden's scale throughout the clip");
		}

	}
}

/**
 * @brief 破壊可能な机のプレハブと敵の攻撃を、実際のコンポーネントで検証する
 * @return テストが成功した場合は0
 */
int main()
{
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(std::filesystem::current_path() / "assets");
		SoundDataBase::GetInstance().Init("assets/Sound/SoundDatabase.json");
		const SoundData& definition = SoundDataBase::GetInstance().GetDefinition(SELabel::TableBreak);
		Require(definition.assetKey == "SE_Break" && !definition.loop && definition.affectsGameplay,
			"The table must play SE_Break once with distance attenuation");
		HWND window = CreateWindowExW(0, L"STATIC", L"Table attack", WS_OVERLAPPEDWINDOW, 0, 0, 320, 180,
			nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden render window");
		Renderer draw;
		Require(SUCCEEDED(draw.InitWindow(320, 180, window)), "Render window for weapon poses");
		TestTableAttack(draw);
		TestTableBreakParticles();
		TestAlphaTableAttack(draw);
		draw.UninitWindow();
		DestroyWindow(window);
		SceneManager::GetInstance().Uninit();
		std::cout << "BreakableTableBehaviourTests PASS" << std::endl;
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::cerr << "BreakableTableBehaviourTests FAIL: " << error.what() << std::endl;
		std::_Exit(1);
	}
}
