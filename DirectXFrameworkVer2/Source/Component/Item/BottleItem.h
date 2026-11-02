#pragma once
#include "ItemComponent.h"
#include <vector>

//投げると割れる瓶のアイテム、音でNPCを引き寄せる
class BottleItem : public ItemComponent
{
	DECLARE_COMPONENT(BottleItem)

	enum class BottleState
	{
		Wait,
		Flying,
		Cracked	,
		End,
	};
private:

	BottleState mState = BottleState::Wait;
	float mThrowForce = 10.0f; //投げる力
	float mThrowRotateSpeed = 720.0f; //投げている間の前転速度（毎秒2回転）
	float mThrowAngle = 30.0f;		 //カメラのピッチ角へ加える投擲角度。正の値ほど上向きに投げる

	float mGravity = 9.81f; //重力加速度
	float mMaximumFlightTime = 10.0f; //衝突しなかった場合に残り続けることを防ぐ時間
	float mFlightTime = 0.0f; //投げてから経過した時間
	DirectX::SimpleMath::Vector3 mVelocity = DirectX::SimpleMath::Vector3::Zero; //現在の移動速度
	DirectX::SimpleMath::Vector3 mAngularVelocity = DirectX::SimpleMath::Vector3::Zero; //飛行中に維持するワールド空間の角速度（rad/s）
	DirectX::SimpleMath::Quaternion mFlightRotation = DirectX::SimpleMath::Quaternion::Identity; //Euler角への往復を避けて保持する飛行中の姿勢
	GameObject* mThrower = nullptr; //投げたプレイヤーを衝突判定から除外するための参照
	bool mDrawTrajectory = true; //所持中に投擲予測線を表示するか
	float mTrajectoryDuration = 3.0f; //予測する最大時間
	float mTrajectoryStepTime = 0.05f; //予測線を分割する時間間隔
	float mTrajectoryUpdateTimer = 0.0f; //軌道を再計算するまでの経過時間
	float mTrajectoryUpdateInterval = 0.1f; //軌道を再計算する間隔
	DirectX::SimpleMath::Vector3 mTrajectoryColor = { 0.2f, 0.8f, 1.0f }; //予測線の色
	std::vector<DirectX::SimpleMath::Vector3> mTrajectoryPoints; //計算済みの予測線上の点

	DirectX::SimpleMath::Vector3 CalculateInitialVelocity(const DirectX::SimpleMath::Vector3& forward) const;
	void UpdateTrajectory(float deltaTime);
public:
	/**
	 * @brief BottleItem固有の投擲・軌道予測設定を共通Property一覧へ追加する
	 * @param owner 所有するGameObject
	 * @param updateOrder 更新順序
	 */
	BottleItem(GameObject* owner, const int& updateOrder = 20);
	void UpdateRuntime(float deltaTime) override;
	/**
	 * @brief 投擲前の置かれた瓶だけを取得可能にする
	 *
	 * 投げた瓶は所持状態から外れるが、割れて破棄されるまでの間に拾われると投擲が成立しないため取得させない。
	 * @return 投擲前でインベントリに無い場合はtrue
	 */
	bool IsPickupAvailable() const override { return mState == BottleState::Wait && ItemComponent::IsPickupAvailable(); }
	void Draw(Renderer* renderer) override;
	void Fly(float deltaTime);
	ItemUseResult Use(const ItemUseContext& context) override;
	void Crack();
};

