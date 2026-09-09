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
	//しゃがみ
	void DebugComponent()override;
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;							  //コンポーネント情報の保存

private:
	Transform* transform = nullptr;
	Transform* cameraTransform = nullptr;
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
	float standingHeight = 3.5f;			//立ち状態の身体の高さ
	float crouchingHeight = 1.5f;			//しゃがみ状態の身体の高さ
	float squatDuration = 0.3f;			//しゃがみにかかる時間
	float squatElapsedTime = 0.0f;		//しゃがみにかかっている時間計測用
	float squatStartHeight = 3.5f;		//遷移開始時の身体の高さ
	float squatTargetHeight = 1.5f;		//遷移後の身体の高さ
	float currentHeight = 3.5f;			//現在の身体の高さ
	float cameraBaseOffsetY = -3.5f;		//立ち状態の高さと既存カメラ位置との差
	bool cameraBaseInitialized = false;

	//移動時の当たり判定
	bool mUseCollision = true;			//壁や固定オブジェクトとの衝突を考慮するか
	float mCollisionRadius = 0.75f;		//プレイヤーを横方向へ膨らませる半径
	float mCollisionCenterOffsetY = -1.45f;	//Transform原点から当たり判定中心までの高さ
	float mCollisionSkinWidth = 0.05f;	//壁へ完全に密着させないための隙間
	bool mDrawCollisionDebug = false;		//カプセルの移動判定をデバッグ表示するか

	//カプセルを移動させ、衝突面に沿って残りの移動量を滑らせる
	DirectX::SimpleMath::Vector3 ResolveCollision(
		const DirectX::SimpleMath::Vector3& currentPosition,
		const DirectX::SimpleMath::Vector3& displacement) const;

	void ApplyHeight(float height);
	bool CanReachHeight(float targetHeight) const;
	float GetCollisionCenterOffsetY() const;
	void FindCameraTransform();

};


