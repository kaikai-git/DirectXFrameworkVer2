#pragma once
#include "Scene.h"

class TestScene :
    public Scene
{
public:
    TestScene();
    ~TestScene() override;
    void Init(std::vector<WindowManager*>& windows) override;
};

