#pragma once

#include "Component.h"

class GameObject;
class Transform;
class PlayerColliderMarker;
class PlayerLightExposure;
/**
 * @brief Tests whether a target is inside the enemy's view range and angle.
 */
class EnemyVision : public Component
{
	DECLARE_COMPONENT(EnemyVision)

private:
    Transform* mTransform = nullptr;
    GameObject* mTarget = nullptr;
    PlayerColliderMarker* mPlayerColliderMarker = nullptr;
	PlayerLightExposure* mPlayerLightExposure = nullptr;
    float mViewDistance = 15.0f;    //視線の距離
    float mViewAngle = 90.0f;       //視野範囲
    float mEyeHeight = 1.6f;        //視線の高さ
    bool mCanSeeTarget = false;
	float mTargetVisibility = 0.0f;   //視認できているマーカーの割合（0.0～1.0）
	int mVisibleMarkerCount = 0;      //遮蔽物に隠れず見えているマーカー数
	int mValidMarkerCount = 0;        //今回の判定に使用した有効なマーカー数
	float mTargetIllumination = 0.0f; //プレイヤー位置へ届いている照度（0.0～1.0）

    int mDebugSegmentCount = 32;
    bool mDrawVision = true;

	bool IsPointInsideVision(const DirectX::SimpleMath::Vector3& targetPosition) const;
	bool IsMarkerVisible(const DirectX::SimpleMath::Vector3& markerPosition) const;
	float CalculateTargetVisibility();

public:
    EnemyVision(GameObject* owner, const int& updateOrder = 30);

    void Start() override;
    void Update(float deltaTime) override;
    void DrawDebug(Renderer* renderer) override;
    void DebugComponent() override;
    void LoadComponent(const nlohmann::json& compJson) override;
    nlohmann::json SaveComponent() override;

    void SetTarget(GameObject* target) { mTarget = target; }
    GameObject* GetTarget() const { return mTarget; }
    bool CanSeeTarget() const { return mCanSeeTarget; }
	float GetTargetVisibility() const { return mTargetVisibility; }
	float GetTargetIllumination() const { return mTargetIllumination; }
	float GetViewDistance() const { return mViewDistance; }
};
