#pragma once
#include "Component.h"
#include "SoundTypes.h"
#include "GameObject/GameObjectReference.h"
#include "CapsuleCollider.h"
#include "Physics/Physics.h"
class Transform;
class FirstPersonCamera;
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
	PlayerMover(GameObject* owner, int updateOrder = 1);
	void StartRuntime()override;
	void UpdateRuntime(float deltaTime)override;

	void UpdateMoveState(const DirectX::XMFLOAT2& moveInput);			//現在の移動状態を更新
	void UpdateMove(const DirectX::XMFLOAT2& moveInput, float deltaTime);	//移動を更新
	/**
	 * @brief 要求された水平移動を衝突解決し、次のワールド位置を返す
	 *
	 * 移動中に敵などの体へ触れた場合は、その相手へ接触を知らせる。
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
	/**
	 * @brief 左右のリーン入力に追従してカメラを横へずらし、傾ける
	 *
	 * 動かすのはカメラだけで、CapsuleColliderや敵の視線判定に使うマーカーはその場に残す。
	 * そのため、物陰から体を出さずに視点だけで向こう側を確認できる。
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateLean(float deltaTime);
	bool IsDashing() const { return mCurrentMoveState == PlayerMoveState::Dash; }
	const DirectX::SimpleMath::Vector3& GetResolvedMove() const { return mResolvedMove; }
	/** @brief カメラの高さ遷移を立ち姿勢からしゃがみ姿勢までの割合で取得する
	 * @return 立位で0、しゃがみで1の姿勢進行率
	 */
	float GetCrouchAmount() const;
	float GetStandingHeight() const { return mStandingHeight; }	//立ち姿勢のカメラの高さ
	float GetSquatHeight() const { return mSquatHeight; }		//しゃがみ姿勢のカメラの高さ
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
	/**
	 * @brief 指定した側へ最大までリーンした場合に、カメラが壁へめり込まずに進める割合を求める
	 * @param leanSide リーンする向き。-1で左、1で右
	 * @return 最大リーン距離に対して実際に移動できる割合（0～1）
	 */
	float ComputeLeanClearanceRate(float leanSide) const;
	void ApplyLean();		//現在のリーン量をカメラの横位置と傾きへ反映する
	/**
	 * @brief 移動の衝突解決で触れた相手に、プレイヤーの体が当たったことを知らせる
	 *
	 * 衝突判定はプレイヤーが自分の移動をSweepして行うため、触れられた敵は接触に気付けない。
	 * 敵がプレイヤーのいる方向へ振り向けるよう、移動後の位置をプレイヤーから渡す。
	 * @param result 衝突解決の結果。進もうとして当たった相手と、重なっていて押し出された相手を含む
	 */
	void NotifyTouch(const Physics::MoveResult& result) const;

	DirectX::SimpleMath::Vector3 mResolvedMove = DirectX::SimpleMath::Vector3::Zero;
	Transform* mCameraTransform = nullptr;
	FirstPersonCamera* mFirstPersonCamera = nullptr;	//リーンの傾きを渡す視点操作コンポーネント
	PlayerMoveState mCurrentMoveState = PlayerMoveState::Walk;
	GameObjectReference mPlayerCam;		//プレイヤーカメラのTransformを持つゲームオブジェクト
	CapsuleCollider* mCapsuleCollider = nullptr;
	float mCollisionSkinWidth = 0.05f;
	//移動
	float mCurrentMoveSpeed = 3.0f;
	float mWalkMoveSpeed = 3.0f;
	float mDashMoveSpeed = 6.0f;
	float mSquatMoveSpeed = 1.0f;		//しゃがみ中の移動速度
	float mRequestedMoveSpeed = 0.0f;	//このフレームに衝突で止められる前に進もうとしていた水平の速さ。接触した相手へ押す勢いとして渡す
	bool mIsDashLatched = false;		//StartDashで始めたダッシュを、移動入力が途切れるまで続けているか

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

	//リーン関連
	float mLeanDistance = 3.5f;			//最大までリーンした時にカメラを横へずらす距離
	float mLeanRollAngle = 12.0f;		//最大までリーンした時のカメラの傾き（度）
	float mLeanSpeed = 5.0f;			//1秒あたりのリーン量の変化。逆数が直立から最大までにかかる秒数
	float mLeanCollisionRadius = 1.5f;	//壁へのめり込みを調べる、カメラを包む球の半径
	float mLeanAmount = 0.0f;			//入力に追従するリーン量。-1で左最大、1で右最大
	float mAppliedLean = 0.0f;			//壁で制限した後、実際にカメラへ反映しているリーン量
	float mBaseCameraPosX = 0.0f;		//リーンしていない時のカメラの横位置


	//足音関係
	float mCurrentFootstepInterval = 3.0f;
	float mFootstepWalkInterval = 0.55f;	//歩きの足音を発生させる間隔
	float mFootstepDashInterval = 0.35f;	//走りの足音を発生させる間隔

	float mFootstepTimer = 0.0f;		//計測用
	SELabel mCurrentSELabel = SELabel::Walk;

	
	
	
};


