#pragma once
#include "GameObject/GameObjectReference.h"
#include <SimpleMath.h>

class EnemyStateMachine;
class EnemyAIBlackBoard;
class EnemyMover;
class EnemyVision;
class EnemyHearing;
class EnemyTouch;
class PatrolRouteComponent;
class EnemyAttack;
class EnemyAnimator;
class SkeletalMeshRenderer;
class EnemyAreaAwareness;
class EnemyPeekPlanner;
/**
 * @brief 各ステートが必要とするオブジェクトへの参照をまとめた構造体
 */
struct  EnemyAIContext
{
	EnemyStateMachine* stateMachine = nullptr;
	EnemyAIBlackBoard* enemyAIBlackBoard = nullptr;
	EnemyMover* enemyMover = nullptr;
	EnemyVision* enemyVision = nullptr;
	EnemyHearing* enemyHearing = nullptr;
	EnemyTouch* enemyTouch = nullptr;
	PatrolRouteComponent* patrolRoute = nullptr;	//巡回する地点の順番。未確認度で巡回しない敵は、付いていなければ巡回できず待機する
	EnemyAttack* enemyAttack = nullptr;
	EnemyAnimator* enemyAnimator = nullptr;	///< 攻撃を開始できるかと、実際に描いた振りの終端を調べる
	// 鉈を振り上げている間に障害物が消えても、安全に参照できるようにUUIDで保持する。
	GameObjectReference breakTarget;
	// 壊す物を選んだときに狙っていた位置（プレイヤーを最後に見た位置）。
	// 振りに入った瞬間に、選んだときの方向へ体を向けるために使う。
	DirectX::SimpleMath::Vector3 breakAimPosition;
	// 見た場所の記録と、見失ったプレイヤーの居場所の推測。
	// 付いていない敵は、巡回では巡回地点を順に回り、捜索では最後に見た位置だけを探す
	EnemyAreaAwareness* areaAwareness = nullptr;
	// 家具に手をついて覗き込む計画。付いていない敵は、捜索で家具の陰の行き先まで歩いて確かめる
	EnemyPeekPlanner* peekPlanner = nullptr;
	SkeletalMeshRenderer* meshRenderer = nullptr;	///< 敵のモデルに演出用の描画設定を適用する

	/**
	 * @brief 移動を伴うステートの更新に必要な参照がそろっているか調べる
	 * @return 感知情報・移動・状態遷移のすべてを利用できる場合はtrue
	 */
	bool CanUpdateMovingState() const
	{
		return enemyAIBlackBoard && enemyMover && stateMachine;
	}
};

