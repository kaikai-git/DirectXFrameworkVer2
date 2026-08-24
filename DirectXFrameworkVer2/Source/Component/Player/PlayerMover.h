#pragma once
#include "Component.h"
#include "SoundTypes.h"
class Transform;
/**
	* @brief  プレイヤーの移動を扱うクラス
	*/
class PlayerMover : public Component
{
	enum class PlayerMoveState
	{
		NONE,		//移動できない
		WALK,
		DASH,
		SQUAT_WALK,
	};

public :
	PlayerMover(GameObject* owner, const int& updateOrder = 1);
	void Start()override;
	void Update(float deltaTime)override;

	void UpdateMoveState();						//現在の移動状態を更新
	void UpdateMove(float deltaTime);			//移動を更新
	void UpdateFootStepSE(float deltaTime);		//足音を鳴らす
	void RequestSquat();
	void UpdateSquat(float deltaTime);
	void DebugPlaySameSE();
	//しゃがみ
	void DebugComponent()override;
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;							  //コンポーネント情報の保存

private:
	Transform* transform = nullptr;
	PlayerMoveState currentMoveState = PlayerMoveState::WALK;

	//移動
	float currentMoveSpeed = 3.0f;
	float walkMoveSpeed = 3.0f;
	float dashMoveSpeed = 6.0f;
	float squatMoveSpeed = 1.0f;		//しゃがみ中の移動速度

	//足音関係
	float currentFootstepInterval = 3.0f;
	float mFootstepWalkInterval = 0.55f;	//歩きの足音を発生させる間隔
	float mFootstepDashInterval = 0.35f;	//走りの足音を発生させる間隔
	float mSquatWalkInterval = 0.75f;		//しゃがみの足音を発生させる間隔

	float mFootstepTimer = 0.0f;		//計測用
	SE_LABEL currentSeLabel = SE_LABEL::WALK;

	//しゃがみ
	bool isSquat = false;				//しゃがみ状態フラグ
	bool isTransitionSquating = false;	//しゃがみ遷移中フラグ
	float squatDurationTime = 0.3f;		//しゃがみにかかる時間
	float squatDownHeight = 4.0f;		//しゃがみで下に下がる高さ
	float squatElapsedTime = 0.0f;		//しゃがみにかかっている時間計測用
	float squatStartHeight = 0.0f;		//しゃがみする前の高さ
	float squatTargetHeight = 0.0f;		//しゃがみ後の目標の高さ


	void EmitFootstep(float deltaTime);
};


