#pragma once

#include "Component.h"
#include "IndexBuffer.h"
#include "Mesh.h"
#include "Shader.h"
#include "VertexBuffer.h"

class GameObject;
class Transform;

/**
 * @brief Tests whether a target is inside the enemy's view range and angle.
 */
class EnemyVision : public Component
{
private:
    Transform* mTransform = nullptr;
    GameObject* mTarget = nullptr;

    float mViewDistance = 15.0f;    //視線の距離
    float mViewAngle = 90.0f;       //視野範囲
    float mEyeHeight = 1.6f;        //視線の高さ
    float mTargetHeight = 1.0f;
    bool mCanSeeTarget = false;

    bool mDrawVision = true;
    bool mHasDebugMesh = false;
    int mDebugSegmentCount = 32;
    Shader mDebugShader;
    std::vector<VERTEX_3D> mDebugVertices;
    std::vector<unsigned int> mDebugIndices;
    VertexBuffer<VERTEX_3D> mDebugVertexBuffer;
    IndexBuffer mDebugIndexBuffer;

    bool CreateDebugMesh();

public:
    EnemyVision(GameObject* owner, const int& updateOrder = 20);

    void Start() override;
    void Update(float deltaTime) override;
    void Draw(Renderer* renderer) override;
    void DebugComponent() override;
    void LoadComponent(const nlohmann::json& compJson) override;
    nlohmann::json SaveComponent() override;

    bool CanSee(GameObject* target) const;

    void SetTarget(GameObject* target) { mTarget = target; }
    GameObject* GetTarget() const { return mTarget; }
    bool CanSeeTarget() const { return mCanSeeTarget; }
};
