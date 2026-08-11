#pragma once
#include "Component.h"
#include "ISoundObserver.h"
class Transform;
class EnemyHearing : public Component , public ISoundObserver
{
private:
    Transform* mTransform = nullptr;

public:
	EnemyHearing(GameObject* owner, const int& updateOrder = 30);
    ~EnemyHearing();
    void Start() override;
    void Update(float deltaTime) override;
    void OnSoundEmitted(const ResolvedSoundEvent& soundEvent)override;
   // void DrawDebug(Renderer* renderer) override;
    void DebugComponent() override;
    void LoadComponent(const nlohmann::json& compJson) override;
    nlohmann::json SaveComponent() override;
};

