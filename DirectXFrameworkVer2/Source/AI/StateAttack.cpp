#include "StateAttack.h"
#include "EnemyAIContext.h"
#include "EnemyAIBlackBoard.h"
#include "EnemyStateMachine.h"
#include "Enemy/EnemyAttack.h"
#include "Enemy/WeaponHitbox.h"
#include "Enemy/EnemyMover.h"
#include "GameObject.h"
#include "Transform.h"

StateAttack::StateAttack(EnemyAIContext* context) : mContext(context) {}

/**
 * @brief 足を止めてこの振りの開始姿勢を区切り、選んだ相手の方へ一度だけ向き直る
 * @details
 * - 前の振りの標本を捨て、今回狙う相手の種類を確定する
 * - 家具は選んだときの狙い、プレイヤーは振りに入った瞬間の位置を使う
 */
void StateAttack::EnterState()
{
	mElapsedTime = 0.0f;
	mIsBreakSwing = mContext && !mContext->breakTarget.GetUUID().empty();
	if (mContext && mContext->owner)
	{
		if (auto* weapon = mContext->owner->GetComponentInChildren<WeaponHitbox>()) weapon->ResetSwing();
		if (auto* attack = mContext->owner->GetComponent<EnemyAttack>()) attack->BeginSwing();
	}
	if (!mContext || !mContext->enemyMover)
	{
		return;
	}
	mContext->enemyMover->Stop();

	const auto position = mContext->enemyMover->GetOwner()->GetTransform()->GetWorldPosition();
	auto aim = position;
	if (mIsBreakSwing)
	{
		aim = mContext->breakAimPosition;
	}
	else if (mContext->enemyAIBlackBoard && mContext->enemyAIBlackBoard->mPlayer)
	{
		aim = mContext->enemyAIBlackBoard->mPlayer->GetTransform()->GetWorldPosition();
	}
	
	//攻撃対処の方向にすぐに向ける
	const DirectX::SimpleMath::Vector3 directionToAimPos = aim - position;
	mContext->enemyMover->FaceDirectionImmediately(directionToAimPos);
}

/**
 * @brief 振り始めに選んだ対象と鉈が重なったときに攻撃を適用し、振り終わると追跡へ戻る
 *
 * @details
 * - 振りの途中で家具が消えても別の対象を選ばず、選択済みの相手との接触だけを調べる
 * - 現在の刃が対象に重なり、壁に遮られていないときに攻撃を適用する
 * - 滞在時間が過ぎたら追跡へ戻る
 * @param deltaTime シミュレーションの経過秒数
 */
void StateAttack::UpdateState(float deltaTime)
{
	//if (!context || !context->enemyAttack || !context->enemyAIBlackBoard || !context->stateMachine) return;
	if (!mContext || !mContext->owner || !mContext->enemyAIBlackBoard || !mContext->stateMachine) return;
	auto* attack = mContext->owner->GetComponent<EnemyAttack>();
	if (!attack)
	{
		// 振りの途中に攻撃用コンポーネントが外れた場合は、破棄された相手を参照せず追跡へ戻る。
		mContext->stateMachine->ChangeState(EnemyStateType::Chase);
		return;
	}
	GameObject* target = mIsBreakSwing ? mContext->breakTarget.Get() : mContext->enemyAIBlackBoard->mPlayer;
	if (auto* weapon = mContext->owner->GetComponentInChildren<WeaponHitbox>())
	{
		DirectX::SimpleMath::Vector3 contactPosition;
		if (weapon->TryGetContact(target, contactPosition))
		{
			if (mIsBreakSwing) attack->TryApplyWeaponBreak(target, contactPosition);
			else attack->TryApplyWeaponHit(target, contactPosition);
		}
	}
	mElapsedTime += deltaTime;

	//ステートに滞在する時間を過ぎたら状態遷移
	if (mElapsedTime >= attack->GetAttackDuration())
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Chase);
	}
}

void StateAttack::ExitState()
{
	// 次に攻撃へ入るまでに、前に狙った物が残って関係ない物を壊そうとしないよう、攻撃を抜けるときに消しておく。
	if (mContext)
	{
		if (mContext->owner)
		{
			if (auto* weapon = mContext->owner->GetComponentInChildren<WeaponHitbox>()) weapon->ResetSwing();
		}
		mContext->breakTarget.Clear();
	}
}
