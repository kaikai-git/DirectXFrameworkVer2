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
private:
    Transform* mTransform = nullptr;
    GameObject* mTarget = nullptr;
    PlayerColliderMarker* mPlayerColliderMarker = nullptr;
	PlayerLightExposure* mPlayerLightExposure = nullptr;
    float mViewDistance = 15.0f;    //視線の距離
    float mViewAngle = 90.0f;       //視野範囲
    float mEyeHeight = 1.6f;        //視線の高さ
    float mTargetHeight = 1.0f;
    bool mCanSeeTarget = false;
	float mTargetIllumination = 0.0f; //プレイヤー位置へ届いている照度（0.0～1.0）

    int mDebugSegmentCount = 32;
    bool mDrawVision = true;

public:
    EnemyVision(GameObject* owner, const int& updateOrder = 30);

    void Start() override;
    void Update(float deltaTime) override;
    void DrawDebug(Renderer* renderer) override;
    void DebugComponent() override;
    void LoadComponent(const nlohmann::json& compJson) override;
    nlohmann::json SaveComponent() override;

    bool CanSee(GameObject* target) const;
    bool CanHitRayPlayert()const;    //プレイヤーに飛ばしたレイが当っているか
    void SetTarget(GameObject* target) { mTarget = target; }
    GameObject* GetTarget() const { return mTarget; }
    bool CanSeeTarget() const { return mCanSeeTarget; }
	float GetTargetIllumination() const { return mTargetIllumination; }
	float GetViewDistance() const { return mViewDistance; }
};
