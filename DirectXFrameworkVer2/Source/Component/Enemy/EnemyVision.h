#pragma once

#include "Component.h"
#include "IndexBuffer.h"
#include "Mesh.h"
#include "Shader.h"
#include "VertexBuffer.h"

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

    //視野デバッグ描画用
    Shader mDebugShader;

    std::vector<VERTEX_3D> mDebugFillVertices;
    std::vector<unsigned int> mDebugFillIndices;

    std::vector<VERTEX_3D> mDebugLineVertices;
    std::vector<unsigned int> mDebugLineIndices;

    VertexBuffer<VERTEX_3D> mDebugFillVertexBuffer;
    IndexBuffer mDebugFillIndexBuffer;

    VertexBuffer<VERTEX_3D> mDebugLineVertexBuffer;
    IndexBuffer mDebugLineIndexBuffer;

    int mDebugSegmentCount = 32;
    bool mHasDebugMesh = false;
    bool mDrawVision = true;

    bool CreateDebugMesh();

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
};
