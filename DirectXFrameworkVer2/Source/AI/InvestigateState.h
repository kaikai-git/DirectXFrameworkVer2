#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"
#include <SimpleMath.h>

class InvestigateState : public IEnemyState
{
public:

	explicit InvestigateState(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;

private:

	EnemyAIContext* mContext = nullptr;
	float mInvestigationDuration = 5.0f;
	float mInvestigationTimer = 0.0f;

	DirectX::SimpleMath::Vector3 mInvestigationPosition = DirectX::SimpleMath::Vector3::Zero;
};

