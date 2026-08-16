#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"
#include <SimpleMath.h>

class SearchState : public IEnemyState
{
public:

	explicit SearchState(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;

private:
	// 最終目撃地点へ到着したとき、見回し処理を開始する
	void BeginLookingAround();
	// 基準方向を中心に、敵の向きを左右へ交互に切り替える
	void UpdateLookDirection();

	EnemyAIContext* context = nullptr;

	float mSearchDuration = 5.0f;			// 最終目撃地点へ到着してから捜索を継続する時間
	float mSearchTimer = 0.0f;				// 捜索終了までの残り時間（
	float mLookInterval = 1.0f;				// 見回す方向を切り替える間隔
	float mLookTimer = 0.0f;				// 次に見回す方向を切り替えるまでの残り時間
	float mLookAngleDegrees = 60.0f;		// 基準方向から左右へ向ける角度
	bool mIsLookingAround = false;			// 最終目撃地点へ到着し、見回し処理を開始しているか
	bool mLookRight = false;				// 次に右側を見る場合はtrue、左側を見る場合はfalse


	// プレイヤーを最後に視認したワールド座標
	DirectX::SimpleMath::Vector3 mSearchPosition = DirectX::SimpleMath::Vector3::Zero;
	// 左右の見回し角度を計算する基準となる水平方向
	DirectX::SimpleMath::Vector3 mBaseLookDirection = DirectX::SimpleMath::Vector3::Forward;
};

