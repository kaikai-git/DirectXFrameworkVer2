#pragma once
#include "Component.h"
class EnemyHearing : public Component
{
private:

public:
	EnemyHearing(GameObject* owner, const int& updateOrder = 30);

    void Start() override;
    void Update(float deltaTime) override;
   // void DrawDebug(Renderer* renderer) override;
    void DebugComponent() override;
    void LoadComponent(const nlohmann::json& compJson) override;
    nlohmann::json SaveComponent() override;
};

