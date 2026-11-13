#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include <string>

class ActionHintBanner;
class PlayerMover;
class VentCoverBehaviour;

/**
 * @brief ダクト入口のカバーが外れた後、しゃがまないと通れないことと、しゃがむ操作を案内する
 *
 * 外れたカバーのGameObjectは非アクティブになり、その上のComponentは更新されなくなる。
 * そのため、このComponentはカバーとは別のGameObject（案内の帯と同じUIオブジェクトなど）に置き、
 * カバーが外れたかを外から監視する。
 * リトライ時はシーンを読み直して最初から判定し直すため、プレイのたびに案内を出す。
 */
class CrouchTutorialTrigger : public Component
{
	DECLARE_COMPONENT(CrouchTutorialTrigger)

public:

	/**
	 * @brief 監視対象・表示の時間・案内の文言と画像をComponentのProperty一覧へ登録する
	 * @param owner 所有するGameObject。ActionHintBannerを同じオブジェクトに置く想定
	 * @param updateOrder 更新順序
	 */
	CrouchTutorialTrigger(GameObject* owner, const int& updateOrder = 100);

	/** @brief 参照先を取得し、カバーが外れるのを待つ状態から始める */
	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;

private:
	enum class TutorialState
	{
		WaitingForCoverRemoval,	//カバーが外れるのを待っている
		WaitingToShow,			//外れた直後の効果音や長押し表示の消滅と重ならないよう、表示を遅らせている
		Showing,				//案内を表示し、しゃがむのを待っている
		WaitingToHide,			//しゃがめたことが伝わるよう、少しだけ表示を残している
		Finished,				//案内を終えた。同じプレイ中は再び出さない
	};

	GameObjectReference mVentCoverObject;		//監視するダクト入口のカバー
	GameObjectReference mPlayerObject;			//しゃがみを確認するプレイヤー。未設定ならTagで探す
	GameObjectReference mBannerObject;			//案内を出すActionHintBannerのオブジェクト。未設定なら自身のものを使う
	float mShowDelay = 0.5f;					//カバーが外れてから案内を出すまでの秒数
	float mHideDelayAfterCrouch = 0.5f;			//しゃがみきってから案内を消し始めるまでの秒数
	float mMaxDisplayTime = 12.0f;				//しゃがまない場合に案内を出し続ける最大秒数
	std::string mLabel;							//帯に表示する操作名（UTF-8）
	// キー画像はInputActionのAction::Squatの割り当てを案内するため、割り当てを変えた場合は画像も合わせる
	std::string mKeyboardIconKey = "prompt_key_c";
	std::string mGamepadIconKey = "prompt_pad_r3";

	VentCoverBehaviour* mVentCover = nullptr;
	PlayerMover* mPlayerMover = nullptr;
	ActionHintBanner* mBanner = nullptr;

	TutorialState mState = TutorialState::WaitingForCoverRemoval;
	float mStateElapsedTime = 0.0f;				//現在の状態に入ってからの経過秒数

	/** @brief 監視するカバー・プレイヤー・案内の帯を、現在のシーンから取得する */
	void ResolveReferences();
	/**
	 * @brief プレイヤーがダクトを通れる姿勢までしゃがみきっているかを判定する
	 * @return しゃがみの遷移を終え、しゃがみ姿勢になっている場合はtrue
	 */
	bool IsPlayerCrouched() const;
	/**
	 * @brief 状態を切り替え、状態ごとの経過時間を数え直す
	 * @param state 次の状態
	 */
	void ChangeState(TutorialState state);
};
