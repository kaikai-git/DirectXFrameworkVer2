#pragma once

#include "Component.h"
#include "IAnimationEventReceiver.h"

/** @brief PlaySE イベントで指定された効果音を、この GameObject の位置で鳴らす */
class AnimationEventSound : public Component, public IAnimationEventReceiver
{
	DECLARE_COMPONENT(AnimationEventSound)

public:
	explicit AnimationEventSound(GameObject* owner) : Component(owner) {}
	void StartRuntime() override;
	/** @brief 同じ GameObject に複数ある場合は先頭のコンポーネントだけが音を鳴らす */
	void OnAnimationEvent(const AnimationEventInfo& info) override;
};
