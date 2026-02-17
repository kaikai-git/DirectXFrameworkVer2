#pragma once
#include "Scene.h"
class TestScene :
    public Scene
{
    void Init()override;
    void Update(float deltaTime = 0.0f)override;
    void Draw() override;

};

