#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include "VerticalButtonMenu.h"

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
	GameObjectReference mSelectionArrowObject;	//選択中の項目を示すImageオブジェクト

	Button* mStartButton = nullptr;			//「初めから」ボタン
	Button* mExitButton = nullptr;			//「ゲームを終了」ボタン

	FadeBehaviour* mTitleFade = nullptr;			//シーン遷移前のフェード
	VerticalButtonMenu mButtonMenu;			//「初めから」「ゲームを終了」の選択状態
	bool mIsTransitioning = false;			//連続入力による二重遷移を防ぐ

	/**
	 * @brief Startボタンの連続入力を止め、フェード完了後のシーン遷移を開始する
	 */
	void BeginStartTransition();

public:
	TitleMenuController(GameObject* owner, int updateOrder = 100);

	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;
	/**
	 * @brief 全Componentの更新後の選択状態に合わせて、矢印を選択中の項目へ移す
	 *
	 * マウスによる選択はButtonの更新で変わるため、更新順に左右されないよう描画時に反映する。
	 */
	void DrawUI(Renderer* renderer) override;
};
