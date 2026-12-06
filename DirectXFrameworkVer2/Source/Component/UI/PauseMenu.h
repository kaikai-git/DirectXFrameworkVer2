#pragma once

#include "Component.h"
#include "GameObjectReference.h"
#include "VerticalButtonMenu.h"

class Button;
class FadeBehaviour;

/** @brief ゲームの一時停止、メニュー操作、暗転後のタイトル遷移を管理する */
class PauseMenu final : public Component
{
	DECLARE_COMPONENT(PauseMenu)

public:
	PauseMenu(GameObject* owner, int updateOrder = 100);
	~PauseMenu() override;

	void StartRuntime() override;
	void UpdateUnscaled() override;
	void DrawUI(Renderer* renderer) override;

private:
	enum class State
	{
		Closed,
		Opening,
		Open,
		FadingToTitle
	};

	void Open();
	void Resume();
	void BeginTitleTransition();
	void FinishTitleTransition();

	GameObjectReference mPanelObject;
	GameObjectReference mResumeButtonObject;
	GameObjectReference mTitleButtonObject;
	GameObjectReference mFadeOverlayObject;
	GameObjectReference mSelectionArrowObject;

	GameObject* mPanel = nullptr;
	Button* mResumeButton = nullptr;
	Button* mTitleButton = nullptr;
	FadeBehaviour* mFade = nullptr;
	VerticalButtonMenu mButtonMenu;
	State mState = State::Closed;
};
