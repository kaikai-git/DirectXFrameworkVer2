#pragma once
#include "Component.h"
#include "SoundTypes.h"

class Transform;
class NavMeshAgent;

enum class EnemyMoveState
{
	Walk,
	Dash,
};

/**
 * @brief 敵の移動を扱うクラス
 */
class EnemyMover : public Component
{
	DECLARE_COMPONENT(EnemyMover)

private:
	NavMeshAgent* mNavMeshAgent = nullptr;
	EnemyMoveState mCurrentMoveState = EnemyMoveState::Walk;
	float mEnemyWalkSpeed = 3.0f;
	float mEnemyDashSpeed = 6.0f;
	//足音関係
	float mCurrentFootstepInterval = 0.55f;
	float mFootstepWalkInterval = 0.55f;	//歩きの足音を発生させる間隔
	float mFootstepDashInterval = 0.35f;	//走りの足音を発生させる間隔
	float mFootstepTimer = 0.0f;		//次の足音を発生させるまでの残り時間
	SELabel mCurrentSeLabel = SELabel::EnemyWalk;
	Transform* mTargetTransform = nullptr;

	void UpdateMoveState();
	void UpdateFootStepSE(float deltaTime);
public:

	EnemyMover(GameObject* owner, const int& updateOrder = 20);
	void StartRuntime()override;
	void UpdateRuntime(float deltaTime)override;

	bool SetDestination(GameObject* gameObject);
	bool SetDestination(const DirectX::SimpleMath::Vector3& destination);
	/**
	 * @brief 音源のように床の上とは限らない地点の近くへ向かう
	 *
	 * 真下の面を基準に経路を探し、そこへ届かない場合も到達できる範囲でその近くまで進む。
	 * @param position 向かいたいワールド座標
	 * @return 経路を設定できた場合はtrue
	 */
	bool SetDestinationNear(const DirectX::SimpleMath::Vector3& position);
	void Stop();
	void LookAtDirection(const DirectX::SimpleMath::Vector3& direction);
	bool HasPath() const;
	bool HasArrived() const;
	/** @brief 経路探索に失敗した、または経路を失ったまま目的地へ到着していない状態か調べる */
	bool HasLostPath() const { return !HasPath() && !HasArrived(); }

	void SetMoveState(EnemyMoveState newState) { mCurrentMoveState = newState; }

};
