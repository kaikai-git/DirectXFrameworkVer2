#pragma once
#include "Component.h"
#include "ISoundObserver.h"
#include "SoundTypes.h"
class Transform;
class EnemyHearing : public Component , public ISoundObserver
{
	DECLARE_COMPONENT(EnemyHearing)

private:
	bool mHasNewSound = false; //Blackboardへまだ通知していない音があるか

    //最後に聞こえた音の位置
    DirectX::SimpleMath::Vector3 mLastHeardPosition = DirectX::SimpleMath::Vector3::Zero;
    //最後に聞こえた音の種類
    std::optional<SELabel> mLastHeardLabel;
public:
	EnemyHearing(GameObject* owner, int updateOrder = 30);
    ~EnemyHearing();
    void StartRuntime() override;
    void UpdateRuntime(float deltaTime) override;
    void OnSoundEmitted(const ResolvedSoundEvent& soundEvent)override;
   // void DrawDebug(Renderer* renderer) override;
    DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::AI; }
	bool CanHearSound()const { return mHasNewSound; }
	/**
	 * @brief まだBlackboardへ渡していない音があれば、その位置と種類を取り出す
	 * @param outPosition 最後に聞こえた音の位置
	 * @param outLabel 最後に聞こえた音の種類
	 * @return 新しい音を聞いていた場合はtrue。取り出した音は次の呼び出しでは返さない
	 */
	bool ConsumeLastHeardSound(DirectX::SimpleMath::Vector3& outPosition, std::optional<SELabel>& outLabel);

     const DirectX::SimpleMath::Vector3& GetLastHeardPosition() const
     {
         return mLastHeardPosition;
     }
};
