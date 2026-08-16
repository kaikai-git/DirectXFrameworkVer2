#pragma once
#include "Component.h"

class Transform;
class NavMeshAgent;
/**
 * @brief 敵の移動を扱うクラス
 */
class EnemyMover : public Component
{
public:
	EnemyMover(GameObject* owner, const int& updateOrder = 20);
	void Start()override;
	void Update(float deltaTime)override;
	void SetDestination(GameObject* gameObject);
	void SetDestination(const DirectX::SimpleMath::Vector3& destination);
	void Stop();
	bool HasPath() const;
	bool HasArrived() const;
	void DebugComponent()override;
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;							  //コンポーネント情報の保存

private:
	NavMeshAgent* navMeshAgent = nullptr;
	float enemyWalkSpeed = 5.0f;

	//足音関係
	float mFootstepInterval = 0.55f;
	float mFootstepTimer = 0.0f;


	Transform* transform = nullptr;
	void UpdateFootstepSound(float deltaTime);

	void LookAtMoveDirection(const DirectX::SimpleMath::Vector3& moveDirection);

	Transform* targetTransform = nullptr;
};

