#pragma once
#include "Component.h"
#include "ISoundObserver.h"
class Transform;
class EnemyHearing : public Component , public ISoundObserver
{
	DECLARE_COMPONENT(EnemyHearing)

private:
    Transform* mTransform = nullptr;
	bool mHasNewSound = false; //Blackboardへまだ通知していない音があるか

    //最後に聞こえた音の位置
    DirectX::SimpleMath::Vector3 mLastHeardPosition = DirectX::SimpleMath::Vector3::Zero;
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
	bool CanHearSound()const { return mHasNewSound; }
	bool ConsumeLastHeardPosition(DirectX::SimpleMath::Vector3& outPosition);

     const DirectX::SimpleMath::Vector3& GetLastHeardPosition() const
     {
         return mLastHeardPosition;
     }
};

