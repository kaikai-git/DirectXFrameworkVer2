#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include "VerticalButtonMenu.h"

// 遷移先の指定に名前だけ使うため、SceneManager.hを読まずに列挙型を宣言する（基になる型は定義と同じint）。
enum class SceneName;

class Button;
class GameObject;
class Image;
class ItemPickupMarker;
class PlayerCapture;
class FadeBehaviour;
/**
 * @brief プレイヤーが掴まれた後のゲームオーバー画面とリトライ・タイトル遷移を管理する
 *
 * 掴みを検知した時点でHUDを隠し、BGMのフェードアウトとメニュー表示までの待ち時間を同時に開始する。
 */
class GameOverManager : public Component
{
	DECLARE_COMPONENT(GameOverManager)

private:
	/** @brief ゲームオーバー画面の入力と遷移を制御するため、掴みの待機からシーン切り替えまでの段階を区別する */
	enum class Phase
	{
		WaitingForCapture,	///< プレイヤーが敵に掴まれるのを待つ
		FadingIn,			///< ゲームオーバーメニューの表示まで待つ
		MenuVisible,		///< リトライかタイトルへ戻る操作を受け付ける
		Transitioning,		///< 選択を確定し、シーンを切り替えるまで入力を止める
		TransitionRequested	///< シーンの切り替えを要求し、反映を待つ
	};

	GameObjectReference mPlayerObject;	//プレイヤーの参照
	GameObjectReference mFadeObject;
	GameObjectReference mGameOverTitleObject;
	GameObjectReference mRetryButtonObject;
	GameObjectReference mTitleButtonObject;
	GameObjectReference mSelectionArrowObject;	//選択中の項目を示す矢印。タイトル画面と同じ見せ方にする
	GameObjectReference mHUDObject;		//掴まれた後に隠すHUDのルート。ゲームオーバーのUIはこの外に置く

	FadeBehaviour* mFadeBehaviour = nullptr;
	const PlayerCapture* mPlayerCapture = nullptr;
	ItemPickupMarker* mItemPickupMarker = nullptr;	//プレイヤーのアイテム取得マーカー。HUDの外で描かれるため個別に隠す
	GameObject* mGameOverTitle = nullptr;
	GameObject* mRetryButtonGameObject = nullptr;
	GameObject* mTitleButtonGameObject = nullptr;
	Button* mRetryButton = nullptr;
	Button* mTitleButton = nullptr;

	float mFadeInDuration = 0.6f;
	float mTransitionFadeDuration = 0.25f;
	float mOverlayOpacity = 0.8f;
	float mDeathBGMFadeOutDuration = 2.0f;	//掴まれてからBGMを停止するまでの秒数
	float mElapsedTime = 0.0f;
	float mCurrentOverlayAlpha = 0.0f;
	float mFadeStartAlpha = 0.0f;
	float mFadeTargetAlpha = 0.0f;
	Phase mPhase = Phase::WaitingForCapture;
	VerticalButtonMenu mButtonMenu;
	bool mReturnToTitle = false;

	/**
	 * @brief GameOver画面のUI参照を解決し、初期状態では非表示にする
	 */
	void ResolveUIObjects();

	/**
	 * @brief プレイヤーが掴まれてからメニューを表示するまでの待ち時間を開始する
	 */
	void BeginFadeIn();

	/**
	 * @brief HUDとアイテムの取得マーカーを隠す
	 *
	 * 起床演出が中断時にHUDを表示し直すため、掴まれた後は毎フレーム呼ぶ。
	 */
	void HideHUD();

	/**
	 * @brief 暗転完了後にメニューを表示し、リトライを初期選択にする
	 */
	void ShowMenu();

	void RequestSceneTransition(SceneName sceneName);

	/**
	 * @brief 選択されたシーンへの遷移を始め、入力による二重遷移を防ぐ
	 * @param returnToTitle タイトル画面へ戻る場合はtrue
	 */
	void BeginSceneTransition(bool returnToTitle);

public:
	GameOverManager(GameObject* owner, int updateOrder = 100);

	/**
	 * @brief ゲームオーバー画面を非表示にし、プレイヤーが掴まれるのを待つ
	 */
	void StartRuntime() override;
	/**
	 * @brief 掴みを検知してメニューを表示し、選択に応じてシーンを切り替える
	 */
	void UpdateRuntime() override;
	/**
	 * @brief メニュー表示中だけ、全Componentの更新後の選択状態に合わせて矢印を選択中の項目へ移す
	 *
	 * マウスによる選択はButtonの更新で変わるため、更新順に左右されないよう描画時に反映する。
	 */
	void DrawUI(Renderer* renderer) override;
};
