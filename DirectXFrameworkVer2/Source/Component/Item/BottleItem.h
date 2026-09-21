#pragma once
#include "ItemComponent.h"
#include <vector>

//投げると割れる瓶のアイテム、音でNPCを引き寄せる
class BottleItem : public ItemComponent
{
	DECLARE_COMPONENT(BottleItem)

	enum BottleState
	{
		WAIT,
		FLYING,
		CRACKED	,
		END,
	};
private:

	BottleState mState = BottleState::WAIT;
	float mThrowForce = 10.0f; //投げる力
	float mThrowRotateSpeed = 200.0f; //投げている間の回転速度
	float mThrowAngle = 45.0f;		 //カメラのピッチ角へ加える投擲角度。正の値ほど上向きに投げる

	float mGravity = 9.81f; //重力加速度
	float mMaximumFlightTime = 10.0f; //衝突しなかった場合に残り続けることを防ぐ時間
	float mFlightTime = 0.0f; //投げてから経過した時間
	DirectX::SimpleMath::Vector3 mVelocity = DirectX::SimpleMath::Vector3::Zero; //現在の移動速度
	GameObject* mThrower = nullptr; //投げたプレイヤーを衝突判定から除外するための参照
	bool mDrawTrajectory = true; //所持中に投擲予測線を表示するか
	float mTrajectoryDuration = 3.0f; //予測する最大時間
	float mTrajectoryStepTime = 0.05f; //予測線を分割する時間間隔
	DirectX::SimpleMath::Vector3 mTrajectoryColor = { 0.2f, 0.8f, 1.0f }; //予測線の色
	std::vector<DirectX::SimpleMath::Vector3> mTrajectoryPoints; //計算済みの予測線上の点

	DirectX::SimpleMath::Vector3 CalculateInitialVelocity(const DirectX::SimpleMath::Vector3& forward) const;
	void UpdateTrajectory();
public:
	BottleItem(GameObject* owner, const int& updateOrder = 20);
	void Update(float deltaTime) override;
	void Draw(Renderer* renderer) override;
	void Fly(float deltaTime);
	ItemUseResult Use(const ItemUseContext& context) override;
	void Crack();
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};

