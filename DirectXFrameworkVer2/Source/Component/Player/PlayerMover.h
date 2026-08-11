#pragma once
#include "Component.h"

class Transform;
/**
	* @brief  プレイヤーの移動を扱うクラス
	*/
class PlayerMover : public Component
{
public :
	PlayerMover(GameObject* owner, const int& updateOrder = 1);
	void Start()override;
	void Update(float deltaTime)override;

	void UpdateMove(float deltaTime);
	void RequestSquat();
	void UpdateSquat(float deltaTime);
	void DebugPlaySameSE();
	//しゃがみ
	void DebugComponent()override;
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;							  //コンポーネント情報の保存

private:
	Transform* transform = nullptr;

	//移動
	float moveSpeed = 3.0f;
	float walkSpeed = 3.0f;
	float dashSpeed = 6.0f;

	//足音関係
	float mFootstepInterval = 0.55f;	//足音を発生させる間隔
	float mFootstepTimer = 0.0f;		//計測用


	//しゃがみ
	bool isSquat = false;				//しゃがみ状態フラグ
	bool isTransitionSquating = false;	//しゃがみ遷移中フラグ
	float squatDurationTime = 0.3f;		//しゃがみにかかる時間
	float squatDownHeight = 4.0f;		//しゃがみで下に下がる高さ
	float squatElapsedTime = 0.0f;		//しゃがみにかかっている時間計測用
	float squatStartHeight = 0.0f;		//しゃがみする前の高さ
	float squatTargetHeight = 0.0f;		//しゃがみ後の目標の高さ
	float squatMoveSpeed = 1.0f;		//しゃがみ中の移動速度


	void EmitFootstep(float deltaTime);
};


