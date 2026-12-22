#pragma once

#include "Component.h"
#include "Component/UI/ActionHintBanner.h"
#include "GameObject/GameObjectReference.h"

class WakeUpCutscene;

/**
 * @brief 起床演出が終わって操作できるようになった時に、歩きと走りの操作を同時に表示する
 *
 * ActionHintBannerは1つにつき1つの操作しか表示できないため、歩き用と走り用のバナーを別々に参照し、
 * 同じタイミングで表示し、表示時間を過ぎたら同じタイミングで消す。
 * 操作したかどうかでは消さず、片方だけが先に消えて画面の操作ガイドがばらつかないようにしている。
 * 起床演出が無い・無効な場合は操作を止める区間が無いため、Play開始と同時に表示する。
 */
class MoveTutorialTrigger : public Component
{
	DECLARE_COMPONENT(MoveTutorialTrigger)

public:

	/**
	 * @brief 監視対象・表示の時間・操作ガイドの文言と画像をComponentのProperty一覧へ登録する
	 * @param owner 所有するGameObject
	 * @param updateOrder 更新順序
	 */
	MoveTutorialTrigger(GameObject* owner, int updateOrder = 100);

	/** @brief 参照先を取得し、操作できるようになるのを待つ状態から始める */
	void StartRuntime() override;
	void UpdateRuntime() override;

private:
	enum class TutorialState
	{
		WaitingForControl,	//起床演出と独白が終わり、操作が返るのを待っている
		Showing,			//両方の操作ガイドを表示し、表示時間が過ぎるのを待っている
		Finished,			//両方の操作ガイドを消した。同じプレイ中は再び出さない
	};

	GameObjectReference mCutsceneObject;		//操作が返るのを待つWakeUpCutsceneのオブジェクト。未設定ならすぐに表示する
	// キー画像はInputActionのAction::Move・Action::Dash・Action::StartDashの割り当てを表示するため、割り当てを変えた場合は画像も合わせる
	ActionHint mWalkHint;
	ActionHint mDashHint;
	float mDisplayTime = 8.0f;					//操作ガイドを出してから消し始めるまでの秒数

	WakeUpCutscene* mCutscene = nullptr;

	TutorialState mState = TutorialState::WaitingForControl;
	float mStateElapsedTime = 0.0f;				//現在の状態に入ってからの経過秒数

	/** @brief 監視する起床演出と2つの操作ガイドのバナーを、現在のシーンから取得する */
	void ResolveReferences();
	/**
	 * @brief 状態を切り替え、状態ごとの経過時間を数え直す
	 * @param state 次の状態
	 */
	void ChangeState(TutorialState state);
};
