#pragma once
#include "Component.h"
#include <SoundTypes.h>

class Transform;
class NavMeshAgent;

enum class EnemyMoveState
{
	WALK,
	DASH,
};

/**
 * @brief 敵の移動を扱うクラス
 */
class EnemyMover : public Component
{
private:
	NavMeshAgent* navMeshAgent = nullptr;
	EnemyMoveState currentMoveState = EnemyMoveState::WALK;
	float currentMoveSpeed = 3.0f;
	float enemyWalkSpeed = 3.0f;
	float enemyDashSpeed = 6.0f;
	//足音関係
	float currentFootstepInterval = 3.0f;
	float mFootstepWalkInterval = 0.55f;	//歩きの足音を発生させる間隔
	float mFootstepDashInterval = 0.35f;	//走りの足音を発生させる間隔
	float mCurrentFootstepInterval = 0.55f;
	float mFootstepTimer = 0.0f;		//計測用
	SE_LABEL currentSeLabel = SE_LABEL::WALK;
	Transform* transform = nullptr;
	Transform* targetTransform = nullptr;

	void UpdateMoveState();
	void UpdateFootStepSE(float deltaTime);
public:

	EnemyMover(GameObject* owner, const int& updateOrder = 20);
	void Start()override;
	void Update(float deltaTime)override;

	bool SetDestination(GameObject* gameObject);
	bool SetDestination(const DirectX::SimpleMath::Vector3& destination);
	void Stop();
	void LookAtDirection(const DirectX::SimpleMath::Vector3& direction);
	bool HasPath() const;
	bool HasArrived() const;
	void DebugComponent()override;
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;							  //コンポーネント情報の保存

	void SetMoveState(EnemyMoveState _newState) { currentMoveState = _newState; }

};

