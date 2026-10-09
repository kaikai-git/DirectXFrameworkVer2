#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"

class Button;
class GameObject;
class Image;
class PlayerHealth;
class FadeBehaviour;
/**
 * @brief プレイヤー死亡後の暗転とリトライ・タイトル遷移を管理する
 */
class GameOverManager : public Component
{
	DECLARE_COMPONENT(GameOverManager)

private:
	enum class Phase
	{
		WaitingForDeath,
		FadingIn,
		MenuVisible,
		Transitioning,
		TransitionRequested
	};

	GameObjectReference mPlayerObject;	//プレイヤーの参照
	GameObjectReference mFadeObject;
	GameObjectReference mGameOverTitleObject;
	GameObjectReference mRetryButtonObject;
	GameObjectReference mTitleButtonObject;

	FadeBehaviour* mFadeBehaviour = nullptr;
	PlayerHealth* mPlayerHealth = nullptr;
	GameObject* mGameOverTitle = nullptr;
	GameObject* mRetryButtonGameObject = nullptr;
	GameObject* mTitleButtonGameObject = nullptr;
	Button* mRetryButton = nullptr;
	Button* mTitleButton = nullptr;

	float mFadeInDuration = 0.6f;
	float mTransitionFadeDuration = 0.25f;
	float mOverlayOpacity = 0.8f;
	float mElapsedTime = 0.0f;
	float mCurrentOverlayAlpha = 0.0f;
	float mFadeStartAlpha = 0.0f;
	float mFadeTargetAlpha = 0.0f;
	float mPreviousVerticalInput = 0.0f;
	Phase mPhase = Phase::WaitingForDeath;
	int mSelectedButtonIndex = 0;
	bool mReturnToTitle = false;

	/**
	 * @brief GameOver画面のUI参照を解決し、初期状態では非表示にする
	 */
	void ResolveUIObjects();

	/**
	 * @brief 暗転完了後にメニューを表示し、リトライを初期選択にする
	 */
	void ShowMenu();

	/**
	 * @brief メニューの選択項目を更新する
	 * @param buttonIndex 選択するボタン番号
	 */
	void SelectButton(int buttonIndex);

	/**
	 * @brief 上下入力とマウス選択をGameOverメニューの選択状態へ反映する
	 */
	void UpdateButtonSelection();

	void RequestSceneTransition(SCENE_NAME sceneName);

	/**
	 * @brief 選択されたシーンへの遷移を始め、入力による二重遷移を防ぐ
	 * @param returnToTitle タイトル画面へ戻る場合はtrue
	 */
	void BeginSceneTransition(bool returnToTitle);

public:
	GameOverManager(GameObject* owner, const int& updateOrder = 100);

	/**
	 * @brief UI参照とプレイヤー体力を取得して、死亡検知の準備を行う
	 */
	void StartRuntime() override;
	/**
	 * @brief 死亡検知から暗転・メニュー表示・シーン遷移までの状態を進める
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateRuntime(float deltaTime) override;
};
