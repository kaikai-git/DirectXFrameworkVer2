#pragma once
#include "Component.h"
#include <SimpleMath.h>
using namespace DirectX::SimpleMath;

class Transform :
    public Component
{
    Vector3 position;
    Vector3 scale;

public:

    Transform(GameObject* owner, const int& updateOrder);

    void SetLocalPosition();
    void SetWorldPosition();
};

