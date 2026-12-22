#pragma once
#include <SimpleMath.h>
#include <vector>
#include "ISoundObserver.h"

struct ResolvedSoundEvent;

/**
 * @brief ゲームに影響するSEサウンドを視覚化する
 */
class SoundVisualizer : public ISoundObserver
{

private:

	struct SoundVisualization
	{
        DirectX::SimpleMath::Vector3 position =
            DirectX::SimpleMath::Vector3::Zero;

        float radius = 0.0f;
        float maxRadius = 0.0f;
        float elapsedTime = 0.0f;
        float duration = 0.5f;

        DirectX::SimpleMath::Vector3 color =
            DirectX::SimpleMath::Vector3(1.0f, 1.0f, 0.0f);
	};

    std::vector<SoundVisualization> mVisualizations;

    int mCircleSegmentCount = 32;   //サークルの綺麗さ
    bool mEnabled = true;

public:
    void Update(float deltaTime);
    void Clear() { mVisualizations.clear(); }

    void OnSoundEmitted(const ResolvedSoundEvent& soundEvent)override;
};

