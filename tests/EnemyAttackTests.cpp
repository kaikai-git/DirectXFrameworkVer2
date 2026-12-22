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
#include "Player/PlayerCapture.h"
#include "SkeletalMeshRenderer.h"
#include <filesystem>
#include <exception>
#include <iostream>

using DirectX::SimpleMath::Vector3;

/**
 * @brief 敵が近くのプレイヤーに鉈を振らず、接触したときだけ掴むことを確認する
 * @return 検証に成功した場合は0
 * @details
 * - 鉈を振れる敵と、掴みを受け付けるプレイヤーを用意する
 * - 鉈の射程内でも、障害物がなくカプセルが離れていれば追跡が続くことを確認する
 * - カプセルが重なったら掴みに移ることを確認する
 */
int main()
{
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		AssetRegistry::GetInstance().Init(std::filesystem::current_path() / "assets");

		GameObject enemy, player;
		enemy.AddComponent<CapsuleCollider>()->SetRadius(1.0f);
		player.AddComponent<CapsuleCollider>()->SetRadius(1.0f);
		PlayerCapture* capture = player.AddComponent<PlayerCapture>();
		// 攻撃用のスケルトンがないために追跡が続くケースを除外する。
		enemy.AddComponent<Animator>();
		enemy.AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh")->UpdateRuntime();
		EnemyAttack* attack = enemy.AddComponent<EnemyAttack>();
		attack->LoadComponent({{"AttackRange", 20.0f}});
		EnemyAnimator* animator = enemy.AddComponent<EnemyAnimator>();
		animator->StartRuntime();
		Require(animator->CanPlayAttack(), "Attack animation must be available");
		enemy.AddComponent<NavMeshAgent>()->SetEnabled(false);
		EnemyMover* mover = enemy.AddComponent<EnemyMover>();
		mover->StartRuntime();

		EnemyAIBlackBoard board;
		EnemyAIContext context;
		EnemyStateMachine machine;
		context.stateMachine = &machine;
		context.enemyAIBlackBoard = &board;
		context.enemyMover = mover;
		context.enemyAttack = attack;
		context.enemyAnimator = animator;
		board.mPlayer = &player;
		board.mCanSeePlayer = true;
		board.mLastKnownPlayerPosition = Vector3(0, 0, 5);
		player.GetTransform()->SetWorldPosition(board.mLastKnownPlayerPosition);
		machine.Init(&context, EnemyStateType::Chase);
		machine.Update(0.0f);
		Require(machine.GetCurrentState() == EnemyStateType::Chase && !capture->IsCaptured(),
			"An unobstructed player inside weapon range must still be chased");

		board.mLastKnownPlayerPosition = Vector3(0, 0, 1);
		player.GetTransform()->SetWorldPosition(board.mLastKnownPlayerPosition);
		machine.Update(0.0f);
		Require(machine.GetCurrentState() == EnemyStateType::Grab && capture->IsCaptured(),
			"Contact with the player must start a grab");

		std::cout << "EnemyAttackTests PASS\n";
		return 0;
	}
	catch (const std::exception& e)
	{
		std::cerr << "EnemyAttackTests FAIL: " << e.what() << '\n';
		return 1;
	}
}
