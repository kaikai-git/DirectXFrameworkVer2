#include "CapsuleCollider.h"
#include "Enemy/EnemyAttack.h"
#include "GameObject.h"
#include "Renderer.h"
#include "TestSupport.h"
#include "Transform.h"
#include "AI/EnemyAIBlackBoard.h"
#include "AI/EnemyAIContext.h"
#include "AI/EnemyStateMachine.h"
#include "Animation/Animator.h"
#include "Asset/AssetRegistry.h"
#include "Enemy/EnemyAnimator.h"
#include "Enemy/EnemyMover.h"
#include "NavMeshAgent.h"
#include "Player/PlayerHealth.h"
#include "RuntimeTestSupport.h"
#include "SkeletalMeshRenderer.h"
#include "WeaponHitboxFixture.h"
#include <filesystem>
#include <set>
#include <exception>
#include <iostream>

using DirectX::SimpleMath::Vector3;

/** @brief 配布シーンの寸法で、敵の攻撃範囲・クリップ選択・武器の命中を確認する */
namespace
{
	// AlphaSceneの敵の位置。原点は足元にある。
	const Vector3 EnemyPosition(62.44f, -10.0f, 155.0f);
	// AlphaSceneのプレイヤーは、原点が足元より12.15上にある（カプセル中心2.5、高さ29.3）。
	// 同じ床に立ったときの原点同士の高さの差は、敵の足元との0.5のずれを含めて11.65になり、攻撃範囲11.4より大きい。
	constexpr float SameFloorOriginHeight = 11.65f;
	// 床を挟んだ上下の階を想定した高さの差。
	constexpr float FloorSeparation = 40.0f;

	/**
	 * @brief 敵の攻撃順と、配布クリップの各振りが正面のプレイヤーに与えるダメージを確かめる
	 * @details
	 * - AlphaSceneのモデル・武器の箱・プレイヤーの寸法を使い、追加クリップを設定しない場合の初手を確かめる
	 * - 家具への攻撃を挟み、単一クリップでは再攻撃、追加枠がある場合はクリップの順番を確認する
	 * - 実際のクリップを最後まで評価し、各Hitbox区間で初めて接触したときだけ体力が減ることを確かめる
	 */
	void TestPlayerAttackSequence()
	{
		AssetRegistry::GetInstance().Init(std::filesystem::current_path() / "assets");
		GameObject enemy, blade, player, furniture;
		enemy.GetTransform()->SetLocalScale(0.1694f, 0.1694f, 0.1694f);
		Animator* playback = enemy.AddComponent<Animator>();
		SkeletalMeshRenderer* skin = enemy.AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
		skin->SetLocalRenderMatrix(DirectX::SimpleMath::Matrix::CreateRotationY(DirectX::XM_PI));
		skin->UpdateRuntime();
		AttachTestBlade(enemy, blade);
		EnemyAttack* attack = enemy.AddComponent<EnemyAttack>();
		attack->LoadComponent({{"AttackRange", 20.0f}});
		EnemyAnimator* attacks = enemy.AddComponent<EnemyAnimator>();
		enemy.AddComponent<NavMeshAgent>()->SetEnabled(false);
		EnemyMover* mover = enemy.AddComponent<EnemyMover>();
		mover->StartRuntime();
		CapsuleCollider* capsule = player.AddComponent<CapsuleCollider>();
		capsule->SetCenter(0, 2.5f, 0);
		capsule->SetHeight(29.3f);
		capsule->SetRadius(3.2f);
		PlayerHealth* health = player.AddComponent<PlayerHealth>();
		health->LoadComponent({{"MaxHealth", 5}});
		health->StartRuntime();
		EnemyAIBlackBoard board;
		EnemyAIContext context;
		EnemyStateMachine machine;
		context.stateMachine = &machine;
		context.enemyAIBlackBoard = &board;
		context.enemyMover = mover;
		context.enemyAttack = attack;
		context.enemyAnimator = attacks;
		board.mPlayer = &player;
		board.mCanSeePlayer = true;
		constexpr float NearDistance = 15.0f;
		constexpr float FarDistance = 18.0f;
		board.mLastKnownPlayerPosition = Vector3(0, SameFloorOriginHeight, NearDistance);
		player.GetTransform()->SetWorldPosition(board.mLastKnownPlayerPosition);
		machine.Init(&context, EnemyStateType::Chase);
		machine.Update(0.0f);
		constexpr char DefaultAttack[] = "Warden_Player_Overhead_v26";
		Require(machine.GetCurrentState() == EnemyStateType::Attack && attacks->GetCurrentAnimationKey() == DefaultAttack,
			"An enemy without player attack slots must use the original attack");
		machine.ChangeState(EnemyStateType::Chase);

		constexpr char SlashA[] = "Warden_GreatSwordSlash_A";
		constexpr char SlashB[] = "Warden_GreatSwordSlash_B";
		constexpr char Combo[] = "Warden_OneHandSwordCombo";
		attacks->LoadComponent({{"PlayerAttackAnimation1", SlashA}, {"PlayerAttackAnimation2", SlashB}, {"PlayerAttackAnimation3", Combo}});
		const auto playAgainstPlayer = [&](const char* key, float distance)
		{
			// 同じプレイヤーに各クリップの全振りを試すため、前の攻撃で減った体力をここで戻す。
			health->Heal(health->GetMaxHealth());
			board.mLastKnownPlayerPosition = Vector3(0, SameFloorOriginHeight, distance);
			player.GetTransform()->SetWorldPosition(board.mLastKnownPlayerPosition);
			machine.Update(0.0f);
			Require(machine.GetCurrentState() == EnemyStateType::Attack && attacks->GetCurrentAnimationKey() == key,
				std::string("Unexpected player attack, expected ") + key);
			Require(!attacks->GetDrawnAttackPose(), "The old pose must not hit at the start of a new attack");
			const AnimationClip* clip = playback->GetBlender().GetClip();
			Require(clip && clip->key == key, "The selected attack must be loaded into Animator");
			std::set<float> hitStarts;
			constexpr float Tick = 1.0f / 60.0f;
			const int maxFrames = static_cast<int>(clip->GetDurationSeconds() / Tick) + 3;
			for (int frame = 0; frame < maxFrames && machine.GetCurrentState() == EnemyStateType::Attack; ++frame)
			{
				StepRuntime(playback, Tick);
				enemy.LateUpdateRuntime();
				const int before = health->GetCurrentHealth();
				const PosedClipTime* pose = attacks->GetDrawnAttackPose();
				machine.Update(Tick);
				if (health->GetCurrentHealth() == before) continue;
				Require(health->GetCurrentHealth() == before - 1 && pose && pose->hitboxRange &&
					pose->hitboxRange->start <= pose->clipTime && pose->clipTime < pose->hitboxRange->end,
					"Damage must come from the blade pose inside an active interval");
				// 同じ刃が数フレーム続けてカプセルに触れても、一つの区間で体力を二度減らしてはいけない。
				Require(hitStarts.insert(pose->hitboxRange->start).second, "The same hitbox interval damaged the player twice");
			}
			Require(machine.GetCurrentState() == EnemyStateType::Chase, "The attack must finish and return to Chase");
			return hitStarts;
		};

		// 現行のEnemyAnimatorは単一のAttackAnimationを使用する。旧設定を読み込んでも連続攻撃にはならない。
		const bool hasAttackSlots = attacks->SaveComponent().contains("PlayerAttackAnimation1");
		if (hasAttackSlots)
		{
			Require(playAgainstPlayer(SlashA, NearDistance).size() == 3, "All three greatsword A strikes must reach a player in front");
		}
		else
		{
			// 振り下ろしの刃が通る距離と、攻撃を開始できても刃の内側に入る距離を分けて記録する。
			const std::set<float> closeHits = playAgainstPlayer(DefaultAttack, NearDistance);
			std::cout << "Overhead at distance " << NearDistance << " hits=" << closeHits.size() << std::endl;
			Require(playAgainstPlayer(DefaultAttack, FarDistance).size() == 1, "A single attack must damage the player once");
		}
		context.breakTarget.Set(&furniture);
		context.breakAimPosition = board.mLastKnownPlayerPosition;
		machine.ChangeState(EnemyStateType::Attack);
		Require(attacks->GetCurrentAnimationKey() == DefaultAttack, "Furniture must retain the original attack");
		machine.ChangeState(EnemyStateType::Chase);
		if (!hasAttackSlots)
		{
			// 家具への攻撃で前の命中記録が残ると、同じプレイヤーに次の一撃を与えられなくなる。
			Require(playAgainstPlayer(DefaultAttack, FarDistance).size() == 1, "Damage must reset after the furniture attack");
			std::cout << "Single AttackAnimation verified. Extra attack slots are not enabled in this build.\n";
			return;
		}
		Require(playAgainstPlayer(SlashB, NearDistance).size() == 1, "Furniture must not consume greatsword B");
		std::set<float> comboHits = playAgainstPlayer(Combo, NearDistance);
		Require(comboHits.size() >= 2, "Two different combo swings must damage the same player");
		playAgainstPlayer(SlashA, NearDistance);
		playAgainstPlayer(SlashB, NearDistance);
		// 踏み込みの深さが違うため、外側を通る振りは少し離れた正面でも確かめる。
		const std::set<float> farHits = playAgainstPlayer(Combo, FarDistance);
		comboHits.insert(farHits.begin(), farHits.end());
		Require(comboHits.size() == 3, "Each one-hand combo strike must reach a player inside normal attack range");
	}
}

/**
 * @brief AlphaSceneと同じ寸法で敵の攻撃範囲を調べ、攻撃クリップの選択からプレイヤーの被弾までを検証する
 * @return すべての検査に成功した場合は0
 */
int main()
{
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");

		GameObject enemy;
		enemy.GetTransform()->SetLocalScale(0.154f, 0.154f, 0.154f);
		enemy.GetTransform()->SetWorldPosition(EnemyPosition);
		enemy.AddComponent<CapsuleCollider>()->LoadComponent({
			{"Center", {{"x", 0.0f}, {"y", 105.0f}, {"z", 0.0f}}}, {"Height", 210.0f}, {"Radius", 25.0f}});
		EnemyAttack* attack = enemy.AddComponent<EnemyAttack>();
		attack->LoadComponent({{"AttackRange", 11.4f}});

		GameObject player;
		player.AddComponent<CapsuleCollider>()->LoadComponent({
			{"Center", {{"x", 0.0f}, {"y", 2.5f}, {"z", 0.0f}}}, {"Height", 29.3f}, {"Radius", 3.2f}});
		const auto placePlayer = [&](const Vector3& offset)
		{
			player.GetTransform()->SetWorldPosition(EnemyPosition + offset);
		};

		// 原点同士の3D距離（約12.7）では範囲外になる位置でも、同じ床で水平に近ければ攻撃できる。
		placePlayer(Vector3(0.0f, SameFloorOriginHeight, 5.0f));
		Require(attack->IsTargetInRange(&player), "Player on the same floor within horizontal reach must be attackable");

		placePlayer(Vector3(0.0f, SameFloorOriginHeight, 12.0f));
		Require(!attack->IsTargetInRange(&player), "Player beyond the horizontal reach must not be attackable");

		// 水平に重なっていても、床を挟んだ上下の階にいる相手には届かない。
		placePlayer(Vector3(0.0f, SameFloorOriginHeight + FloorSeparation, 0.0f));
		Require(!attack->IsTargetInRange(&player), "Player on the floor above must not be attackable");
		placePlayer(Vector3(0.0f, SameFloorOriginHeight - FloorSeparation, 0.0f));
		Require(!attack->IsTargetInRange(&player), "Player on the floor below must not be attackable");

		Require(!attack->IsTargetInRange(nullptr), "Missing target must not be attackable");

		TestPlayerAttackSequence();

		std::cout << "EnemyAttackTests PASS\n";
		return 0;
	}
	catch (const std::exception& e)
	{
		std::cerr << "EnemyAttackTests FAIL: " << e.what() << '\n';
		return 1;
	}
}
