#pragma once
#include "Component.h"
#include <SimpleMath.h>
using namespace DirectX::SimpleMath;

class Transform :
    public Component
{
    Vector3 position = Vector3(0.0f,0.0f,0.0f);
    Quaternion rotation = Quaternion::Identity;
    Vector3 scale = Vector3(1.0f, 1.0f, 1.0f);
    Matrix worldMatrix;     //ÉèÅ[ÉãÉhÇ≈ÇÃçsóÒ
public:

    void Update(float deltaTime)override;

    Vector3 GetLocalPosition()const { return position; }
    void SetLocalPosition(Vector3 pos);
    void SetLocalPosition(float x,float y,float z);

    Vector3 GetWorldPosition()const { return position; }
    void SetWorldPosition();

    Transform(GameObject* owner, const int& updateOrder = 1);

    void SetLocalPosition();
    Matrix &GetWolrdMatrix(){ return worldMatrix; }
    void DebugComponent()override;
};

