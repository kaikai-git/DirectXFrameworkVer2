#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include "VerticalButtonMenu.h"

// 遷移先の指定に名前だけ使うため、SceneManager.hを読まずに列挙型を宣言する（基になる型は定義と同じint）。
enum class SceneName;

class Button;
class FirstPersonCamera;
class GameObject;
class Image;
class ItemPickupMarker;
class PlayerDamageVignette;
class PlayerHealth;
class FadeBehaviour;
/**
 * @brief プレイヤー死亡後の演出とリトライ・タイトル遷移を管理する
 *
 * 死亡すると、床への倒れ込み → 赤みが画面中央まで広がる → メニュー表示の順に進める。
 * 死亡と同時にBGMのフェードアウトも始め、メニューが出るころには無音にする。
 * プレイヤーにFirstPersonCameraの子やPlayerDamageVignetteが無い場合は、その段階を飛ばす。
 * 死亡後は照準・取得表示などのHUDとアイテムの取得マーカーを隠し、ゲームオーバーの画面だけを見せる。
 */
class GameOverManager : public Component
{
	DECLARE_COMPONENT(GameOverManager)

private:
	enum class Phase
	{
		WaitingForDeath,
		WaitingForDeathCamera,	//床へ倒れ込むカメラの動きが終わるのを待つ
		SpreadingDeathVignette,	//赤みが画面中央まで広がりきるのを待つ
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
	GameObjectReference mSelectionArrowObject;	//選択中の項目を示す矢印。タイトル画面と同じ見せ方にする
	GameObjectReference mHUDObject;		//死亡後に隠すHUDのルート。ゲームオーバーのUIはこの外に置く

	FadeBehaviour* mFadeBehaviour = nullptr;
	PlayerHealth* mPlayerHealth = nullptr;
	PlayerDamageVignette* mDamageVignette = nullptr;
	FirstPersonCamera* mDeathCamera = nullptr;	//プレイヤーの子の一人称カメラ。倒れ込みの完了を待つために使う
	ItemPickupMarker* mItemPickupMarker = nullptr;	//プレイヤーのアイテム取得マーカー。HUDの外で描かれるため個別に隠す
	GameObject* mGameOverTitle = nullptr;
	GameObject* mRetryButtonGameObject = nullptr;
	GameObject* mTitleButtonGameObject = nullptr;
	Button* mRetryButton = nullptr;
	Button* mTitleButton = nullptr;

	float mFadeInDuration = 0.6f;
	float mTransitionFadeDuration = 0.25f;
	float mOverlayOpacity = 0.8f;
	// 倒れ込み（0.8秒）と赤みの広がり（1.5秒）の間に下げきり、メニュー表示より前に無音にする長さ
	float mDeathBGMFadeOutDuration = 2.0f;	//死亡してからBGMが無音になって止まるまでの秒数
	float mElapsedTime = 0.0f;
	float mCurrentOverlayAlpha = 0.0f;
	float mFadeStartAlpha = 0.0f;
	float mFadeTargetAlpha = 0.0f;
	Phase mPhase = Phase::WaitingForDeath;
	VerticalButtonMenu mButtonMenu;
	bool mReturnToTitle = false;

	/**
	 * @brief GameOver画面のUI参照を解決し、初期状態では非表示にする
	 */
	void ResolveUIObjects();

	/**
	 * @brief 死亡時の演出が終わった後、メニューを表示するまでの待ち時間を始める
	 */
	void BeginFadeIn();

	/**
	 * @brief HUDとアイテムの取得マーカーを隠す
	 *
	 * 起床演出の途中で死亡すると、起床演出が打ち切り時にHUDを表示し直すため、死亡後は毎フレーム呼ぶ。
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
	 * @brief UI参照とプレイヤー体力を取得して、死亡検知の準備を行う
	 */
	void StartRuntime() override;
	/**
	 * @brief 死亡検知から倒れ込み・赤みの広がり・メニュー表示・シーン遷移までの状態を進める
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateRuntime(float deltaTime) override;
	/**
	 * @brief メニュー表示中だけ、全Componentの更新後の選択状態に合わせて矢印を選択中の項目へ移す
	 *
	 * マウスによる選択はButtonの更新で変わるため、更新順に左右されないよう描画時に反映する。
	 */
	void DrawUI(Renderer* renderer) override;
};
