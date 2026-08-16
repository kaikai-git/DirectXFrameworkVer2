#pragma once

/**
 * @brief エネミーのステートのインターフェイス
 */
class IEnemyState
{
public:
	virtual void EnterState() = 0;
	virtual void UpdateState(float deltaTime) = 0;
	virtual void ExitState() = 0;
	virtual ~IEnemyState() = default;
};
