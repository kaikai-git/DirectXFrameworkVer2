#pragma once
#include "Component.h"
#include "ISoundObserver.h"
class Transform;
class EnemyHearing : public Component , public ISoundObserver
{
	DECLARE_COMPONENT(EnemyHearing)

private:
	bool mHasNewSound = false; //Blackboardへまだ通知していない音があるか

    //最後に聞こえた音の位置
    DirectX::SimpleMath::Vector3 mLastHeardPosition = DirectX::SimpleMath::Vector3::Zero;
public:
	EnemyHearing(GameObject* owner, const int& updateOrder = 30);
    ~EnemyHearing();
    void StartRuntime() override;
    void UpdateRuntime(float deltaTime) override;
    void OnSoundEmitted(const ResolvedSoundEvent& soundEvent)override;
   // void DrawDebug(Renderer* renderer) override;
    DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::AI; }
	bool CanHearSound()const { return mHasNewSound; }
	bool ConsumeLastHeardPosition(DirectX::SimpleMath::Vector3& outPosition);

     const DirectX::SimpleMath::Vector3& GetLastHeardPosition() const
     {
         return mLastHeardPosition;
     }
};
