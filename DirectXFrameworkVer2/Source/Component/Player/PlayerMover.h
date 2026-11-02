#pragma once
#include "Component.h"
#include "SoundTypes.h"
#include "GameObject/GameObjectReference.h"
#include "CapsuleCollider.h"
class Transform;
/**
	* @brief  プレイヤーの移動を扱うクラス
	*/
class PlayerMover : public Component
{
	DECLARE_COMPONENT(PlayerMover)

	enum class PlayerMoveState
	{
		None,		//移動できない
		Walk,
		Dash,
		SquatWalk,
	};

	enum class SquatState
	{
		Squatting,		//しゃがみ
		UpTransition,	//立ち上がり中
		DownTransition,	//しゃがみこみ中
		Standing,		//立ち状態
	};

public :
	PlayerMover(GameObject* owner, const int& updateOrder = 1);
	void StartRuntime()override;
	void UpdateRuntime(float deltaTime)override;

	void UpdateMoveState();						//現在の移動状態を更新
	void UpdateMove(float deltaTime);			//移動を更新
	/**
	 * @brief 要求された水平移動を衝突解決し、次のワールド位置を返す
	 * @param currentPosition 移動開始時のワールド位置
	 * @param requestedMove 入力から求めた移動量
	 * @return 衝突解決後のワールド位置
	 */
	DirectX::SimpleMath::Vector3 ResolveCollision(const DirectX::SimpleMath::Vector3& currentPosition,
		const DirectX::SimpleMath::Vector3& requestedMove);
	void UpdateFootStepSE(float deltaTime);		//足音を鳴らす
	void RequestSquat();
	void UpdateSquat(float deltaTime);	
	void ApplyHeight();
	float GetStandingHeight() const { return mStandingHeight; }	//立ち姿勢のカメラの高さ
	//しゃがみ
	void DebugComponent()override;
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;							  //コンポーネント情報の保存

private:
	/**
	 * @brief しゃがみ姿勢から立ち姿勢へ頭部を広げる空間が空いているか確認する
	 * @return 立ち上がりを妨げる接触がない場合はtrue
	 */
	bool HasStandingClearance() const;

	Transform* mCameraTransform = nullptr;
	PlayerMoveState mCurrentMoveState = PlayerMoveState::Walk;
	GameObjectReference mPlayerCam;		//プレイヤーカメラのTransformを持つゲームオブジェクト
	CapsuleCollider* mCapsuleCollider = nullptr;
	float mCollisionSkinWidth = 0.05f;
	//移動
	float mCurrentMoveSpeed = 3.0f;
	float mWalkMoveSpeed = 3.0f;
	float mDashMoveSpeed = 6.0f;
	float mSquatMoveSpeed = 1.0f;		//しゃがみ中の移動速度

	//しゃがみ関連
	float mBaseCameraPosY = 0.0f;		//カメラの基準の高さ
	float mSquatElapsedTime = 0.0f;		//しゃがみの経過時間
	float mSquatDurationTime = 0.3f;		//しゃがみにかかる時間
	float mStandingHeight = 10.0f;		//立っている高さ
	float mSquatHeight = 2.0f;			//しゃがみ時の高さ
	float mCurrentHeight = 10.0f;		//現在の高さ

	float mStartSquatHeight = 10.0f;		//遷移前の高さ
	float mFinishSquatHeight = 10.0f;	//目指す遷移後の高さ
	SquatState mCurrentSquatState = SquatState::Standing;	//初期は立ち

	//コライダー関連
	float mStandingCollisionHeight = 10.0f;	//立ち状態のコライダーの高さ
	float mSquattingCollisionHeight = 2.0f;	//座り状態のコライダーの高さ
	float mStartSquatCollisionHeight = 10.0f;		//遷移前のコライダー高さ
	float mFinishSquatCollisionHeight = 10.0f;	//目指す遷移後のコライダー高さ
	float mCurrentCollisionHeight = 0.0f;	//現状のコライダーの高さ


	//足音関係
	float mCurrentFootstepInterval = 3.0f;
	float mFootstepWalkInterval = 0.55f;	//歩きの足音を発生させる間隔
	float mFootstepDashInterval = 0.35f;	//走りの足音を発生させる間隔
	float mSquatWalkInterval = 0.75f;		//しゃがみの足音を発生させる間隔

	float mFootstepTimer = 0.0f;		//計測用
	SELabel mCurrentSELabel = SELabel::Walk;

	
	
	
};


