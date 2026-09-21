#pragma once

#include "Component.h"
#include "GameObjectReference.h"

class Button;
class FadeBehaviour;

/**
 * @brief タイトルメニューの選択とボタン動作を管理するコンポーネント
 */
class TitleMenuController : public Component
{
	DECLARE_COMPONENT(TitleMenuController)

private:
	GameObjectReference mStartButtonObject;	//「初めから」ボタンを持つGameObject
	GameObjectReference mExitButtonObject;	//「ゲームを終了」ボタンを持つGameObject
	GameObjectReference mFadeOverlayObject;	//フェード表示を持つGameObject
	Button* mStartButton = nullptr;			//「初めから」ボタン
	Button* mExitButton = nullptr;			//「ゲームを終了」ボタン
	FadeBehaviour* mTitleFade = nullptr;			//シーン遷移前のフェード
	int mSelectedButtonIndex = 0;			//現在選択しているボタン番号
	float mPreviousVerticalInput = 0.0f;	//上下入力を1回ずつ処理するための前フレーム値
	bool mIsTransitioning = false;			//連続入力による二重遷移を防ぐ

	void SelectButton(int buttonIndex);
	void UpdateButtonSelection();
	/**
	 * @brief Startボタンの連続入力を止め、フェード完了後のシーン遷移を開始する
	 */
	void BeginStartTransition();

public:
	TitleMenuController(GameObject* owner, const int& updateOrder = 100);

	void Start() override;
	void Update(float deltaTime) override;
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};
