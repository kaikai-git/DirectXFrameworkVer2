#include "TitleMenuController.h"

#include "Button.h"
#include "GameObject.h"
#include "InputAction.h"
#include "PlatformWindows.h"
#include "SceneManager.h"
#include "Component/UI/FadeBehaviour.h"

#include <iostream>
namespace
{
	SceneName gameScene = SceneName::AlphaScene;	//スタートボタンの押下後に遷移するシーン
	constexpr float TitleStartFadeDurationSeconds = 1.5f;	// タイトルからゲームへ移動する際のフェード時間
}
/**
 * @brief タイトル画面の参照先をInspectorとシーン保存の共通Propertyへ登録する
 * @param owner このComponentを所有するGameObject
 * @param updateOrder 更新順序
 */
TitleMenuController::TitleMenuController(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("StartButtonObject", "Start Button Object", mStartButtonObject);
	RegisterGameObjectProperty("ExitButtonObject", "Exit Button Object", mExitButtonObject);
	RegisterGameObjectProperty("FadeOverlayObject", "Fade Overlay Object", mFadeOverlayObject);
	RegisterGameObjectProperty("SelectionArrowObject", "Selection Arrow Object", mSelectionArrowObject);

}

/**
 * @brief 登録済みUUIDを実際のUI部品へ解決し、存在するボタンだけに操作を設定する
 */
void TitleMenuController::StartRuntime()
{
	//タイトル画面ではUI操作用の入力割り当てを使用する
	InputAction::ChangeActionMap(ActionMap::UI);

	//スタートボタンの参照を取得
	if (GameObject* startButtonObject = mStartButtonObject.Get())
	{
		mStartButton = startButtonObject->GetComponent<Button>();
	}
	else
	{
		std::cout << "StartButtonObject is not resolved." << std::endl;
	}

	//終了ボタンの参照を取得
	if (GameObject* exitButtonObject = mExitButtonObject.Get())
	{
		mExitButton = exitButtonObject->GetComponent<Button>();
	}
	else
	{
		std::cout << "ExitButtonObject is not resolved." << std::endl;
	}

	//フェード用UIの参照を取得
	if (GameObject* fadeObject = mFadeOverlayObject.Get())
	{
		mTitleFade = fadeObject->GetComponent<FadeBehaviour>();
	}
	else
	{
		std::cout << "FadeOverlayObject is not resolved." << std::endl;
	}

	//選択中の項目を示す矢印の参照を取得
	GameObject* selectionArrow = mSelectionArrowObject.Get();
	if (!selectionArrow)
	{
		std::cout << "SelectionArrowObject is not resolved." << std::endl;
	}
	mButtonMenu.SetSelectionArrow(selectionArrow);


	// シーンデータの参照切れがあっても、タイトルの起動時にヌル参照で停止しないよう確認する。
	if (mStartButton)
	{
		mStartButton->AddOnClickListener([this]
			{
				BeginStartTransition();
			});
	}
	if (mExitButton)
	{
		mExitButton->AddOnClickListener([]
			{
				PostQuitMessage(0);
			});
	}

	mButtonMenu.SetButtons({ mStartButton, mExitButton });

	//タイトル表示時は「初めから」を最初の選択項目にする
	mButtonMenu.Select(0);
}

void TitleMenuController::UpdateRuntime(float)
{
	if (mIsTransitioning) return;
	mButtonMenu.Update();
}

void TitleMenuController::DrawUI(Renderer*)
{
	// 遷移開始時はボタンを無効化して選択状態が解除されるため、矢印も隠す。
	if (mIsTransitioning)
	{
		mButtonMenu.HideSelectionArrow();
		return;
	}
	mButtonMenu.UpdateSelectionArrow();
}

/**
 * @brief Startボタンを無効化してフェード開始を依頼し、完了後にゲームシーンへ遷移する
 */
void TitleMenuController::BeginStartTransition()
{
	if (mIsTransitioning)
	{
		return;
	}

	mIsTransitioning = true;
	if (mStartButton)
	{
		mStartButton->SetInteractable(false);
	}
	if (mExitButton)
	{
		mExitButton->SetInteractable(false);
	}

	if (mTitleFade && mTitleFade->RequestFade([]
		{
			SceneManager::GetInstance().RequestChangeSceneWithLoading(gameScene);
		}, FadeType::FadeOut, TitleStartFadeDurationSeconds))
	{
		return;
	}

	// フェード用UIが欠けていても、Start操作から先へ進めなくならないようにする。
	SceneManager::GetInstance().RequestChangeSceneWithLoading(gameScene);
}
