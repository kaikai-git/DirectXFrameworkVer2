#pragma once
#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include "Component/UI/ActionHintBanner.h"

class CapsuleCollider;
class Collider;
class FadeBehaviour;
class UIText;

/** @brief 指定Colliderへの到達から暗転・クリア表示・タイトル復帰までを管理する */
class GameClearManager : public Component
{
	DECLARE_COMPONENT(GameClearManager)

private:
	static constexpr float DefaultFadeOutDuration = 0.6f;
	static constexpr float DefaultContactMargin = 0.06f;
	static constexpr const char* ClearTitleText = "GameClear";

	enum class Phase
	{
		WaitingForContact,
		FadingOut,
		ClearVisible,
		TransitionRequested
	};

	GameObjectReference mPlayerObject;
	GameObjectReference mClearColliderObject;
	GameObjectReference mFadeObject;
	GameObjectReference mGameClearTitleObject;
	// クリアの文字と一緒に出す、タイトルへ戻るために押すキーの案内。操作中のデバイスに合わせてキー画像を切り替える
	ActionHint mReturnHint;
	float mFadeOutDuration = DefaultFadeOutDuration;
	float mContactMargin = DefaultContactMargin;
	Phase mPhase = Phase::WaitingForContact;
	bool mWaitingForDecisionRelease = true;
	bool mClearRequested = false;

	/** @brief EditやPauseを変更せず、未クリアのPlay中だけ手動クリアを受け付ける */
	bool CanRequestClear() const;
	/** @brief 接触または手動要求を一度消費し、通常のクリア演出へ合流させる */
	void UpdateWaitingForContact();
	/** @brief 暗転中の決定が解放されるのを待ち、新しい決定だけでタイトル復帰を予約する */
	void UpdateClearVisible();

	/**
	 * @brief Scene内の現在の参照からクリア文字を取得する
	 * @return 参照先にあるUIText。参照切れやComponentがない場合はnullptr
	 */
	UIText* GetClearTitle() const;
	/**
	 * @brief 起動時と暗転完了時で共有するクリア文字の表示切替を行う
	 * @param visible クリア文字を表示する場合はtrue
	 */
	void SetClearTitleVisible(bool visible);
	/**
	 * @brief フェードを進められるActiveな所有者と有効なComponentを取得する
	 * @return 利用可能なFadeBehaviour。参照切れや無効状態ではnullptr
	 */
	FadeBehaviour* GetAvailableFade() const;

	/**
	 * @brief 移動処理が残す接触時の隙間を含め、指定Colliderへの到達を確認する
	 * @return 有効なプレイヤーと指定Colliderが接触している場合はtrue
	 */
	bool IsTouchingClearCollider() const;
	/**
	 * @brief 移動時の接触余白を加えたプレイヤーCapsuleを、指定したCollider形状と照合する
	 * @param playerCollider 有効性を確認済みのプレイヤーCollider
	 * @param goalCollider 有効性を確認済みの指定Collider
	 * @return 対応するBox・Capsule・Meshに接触している場合はtrue
	 */
	bool IsCapsuleTouchingCollider(const CapsuleCollider& playerCollider, const Collider& goalCollider) const;
	/** @brief フェードを受理できた場合にクリア演出へ移り、プレイヤー操作を止める */
	void BeginClear();
	/**
	 * @brief 表示先を確認し、UUIDから管理Componentを再取得する完了通知付きで暗転を要求する
	 * @return フェードが受理された場合はtrue。表示先の不備やフェード中の場合はfalse
	 */
	bool TryStartClearFade();
	/** @brief クリア成立後に移動・姿勢変更・足音の更新が続かないようPlayerMoverを止める */
	void StopPlayerMovement();
	/** @brief プレイヤーの子カメラによる視点操作や死亡時のカメラ演出を止める */
	void StopFirstPersonCameras();
	/** @brief クリア後の死亡判定でGameOverの文字やボタンが重ならないよう更新を止める */
	void DisableGameOverManagers();
	/** @brief 暗転完了後にクリア文字を表示し、改めて決定入力を受け付ける */
	void ShowClearTitle();

public:
	GameClearManager(GameObject* owner, int updateOrder = 100);

	void StartRuntime() override;
	
	void UpdateRuntime(float deltaTime) override;

	/** @brief コライダー判定を省略したクリアを、次のRuntime更新へ予約する */
	void RequestGameClear();
};

