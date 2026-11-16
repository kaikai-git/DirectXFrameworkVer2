#pragma once
#include "Component.h"
#include <SimpleMath.h>

/**
 * @brief Play中、開始時の正面（+Z）へ一定の速さで往復させる
 *
 * AIや入力を持たないGameObjectを動かし、歩きながら出す火花のように「動いていないと見えない」演出を
 * テスト用シーンで確かめるために使う。折り返すときは向きを180度変え、進む向きを向いたまま歩かせる。
 * 移動は親に対するローカル空間で行うため、親を動かしても往復の経路は親と一緒に動く。
 */
class PingPongMover : public Component
{
	DECLARE_COMPONENT(PingPongMover)

public:
	/**
	 * @brief 設定値を登録し、InspectorとJSONで定義を共有する
	 * @param owner 所有するゲームオブジェクト
	 * @param updateOrder 更新順序。後から更新するComponentが移動後の位置を使えるよう、既定では先に更新する
	 */
	PingPongMover(GameObject* owner, int updateOrder = 10);

	/** @brief Play開始時の位置と向きを往復の起点として記録する */
	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;

	/**
	 * @brief 起点からの移動量を、端で折り返しながら進める
	 * @param travel 起点からの移動量。0～distanceの範囲で更新する
	 * @param directionSign 進む向き。+1で起点から離れ、-1で起点へ戻る。折り返すと反転する
	 * @param step このフレームに進む距離
	 * @param distance 往復する片道の距離
	 */
	static void AdvanceTravel(float& travel, float& directionSign, float step, float distance);

private:
	float mDistance = 40.0f;		//往復する片道の距離（ワールド単位）
	float mSpeed = 14.0f;			//進む速さ（ワールド単位/秒）。既定値は敵の歩く速さに合わせている
	bool mFaceMoveDirection = true;	//折り返すときに向きを180度変え、進む向きを向かせるか

	DirectX::SimpleMath::Vector3 mStartPosition = DirectX::SimpleMath::Vector3::Zero;	//往復の起点のローカル座標
	DirectX::SimpleMath::Quaternion mStartRotation = DirectX::SimpleMath::Quaternion::Identity;	//起点での向き
	DirectX::SimpleMath::Vector3 mMoveDirection = DirectX::SimpleMath::Vector3::UnitZ;	//起点から離れる水平な単位ベクトル（ローカル空間）
	float mTravel = 0.0f;			//起点からの移動量
	float mDirectionSign = 1.0f;	//+1で起点から離れ、-1で起点へ戻る
};
