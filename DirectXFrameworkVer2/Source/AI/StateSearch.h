#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"
#include <SimpleMath.h>

class StateSearch : public IEnemyState
{
public:

	explicit StateSearch(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;
	bool AcceptsInterrupt(EnemyInterrupt interrupt) const override;

private:
	// 最終目撃地点へ到着したとき、見回し処理を開始する
	void BeginLookingAround();
	// 基準方向を中心に、経過時間から滑らかな見回し方向を計算する
	void UpdateLookDirection(float deltaTime);

	EnemyAIContext* mContext = nullptr;

	float mSearchDuration = 5.0f;			// 最終目撃地点へ到着してから捜索を継続する時間
	float mSearchTimer = 0.0f;				// 捜索終了までの残り時間
	float mLookCycleDuration = 4.0f;		// 正面から左右を見て正面へ戻る1周期の時間
	float mLookElapsedTime = 0.0f;		// 見回しを開始してからの経過時間
	float mLookAngleDegrees = 60.0f;		// 基準方向から左右へ向ける角度
	bool mIsLookingAround = false;			// 最終目撃地点へ到着し、見回し処理を開始しているか


	// プレイヤーを最後に視認したワールド座標
	DirectX::SimpleMath::Vector3 mSearchPosition = DirectX::SimpleMath::Vector3::Zero;
	// 左右の見回し角度を計算する基準となる水平方向
	DirectX::SimpleMath::Vector3 mBaseLookDirection = DirectX::SimpleMath::Vector3::Forward;
};

