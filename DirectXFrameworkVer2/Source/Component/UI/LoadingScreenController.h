#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include "LoadingTipPicker.h"

class FadeBehaviour;
class Image;
class UIText;

/**
 * @brief ロード画面の進捗バー・チップス・バー先端の丸を更新し、表示が終わるまでシーンの切替を待たせる
 *
 * 描画は参照先のImageとUITextで行い、このComponentは表示内容だけを更新する。
 * シーンの読み込み中でなければ、エディタで見た目を確認できるよう進捗を繰り返し再生する。
 */
class LoadingScreenController : public Component
{
	DECLARE_COMPONENT(LoadingScreenController)

public:
	LoadingScreenController(GameObject* owner, const int& updateOrder = 100);

	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;

	float GetDisplayedProgress() const { return mDisplayedProgress; }

	/**
	 * @brief 実際の進捗を一定速度以下で追いかけ、表示の急な飛びと後戻りを防ぐ
	 * @param displayed 現在の表示値
	 * @param target 実際の進捗
	 * @param maxStep このフレームで進めてよい上限
	 * @return 次の表示値。実際の進捗を追い越さず、減ることもない
	 */
	static float AdvanceDisplayedProgress(float displayed, float target, float maxStep);
	/**
	 * @brief 1件のチップスを表示している間の不透明度を求める
	 *
	 * 表示の開始と終了で0になるので、見えない瞬間に本文を差し替えられる。
	 * @param elapsed このチップスを表示してからの秒数
	 * @param interval 1件の表示時間（秒）
	 * @param fadeDuration フェードにかける秒数
	 * @return 不透明度（0～1）
	 */
	static float CalculateTipOpacity(float elapsed, float interval, float fadeDuration);

private:
	GameObjectReference mProgressFillObject;	//進捗に応じて伸びるImageのオブジェクト
	GameObjectReference mPercentTextObject;		//進捗の割合を描くUITextのオブジェクト
	GameObjectReference mTipTextObject;			//チップスの本文を描くUITextのオブジェクト
	GameObjectReference mDotObject;				//バーの先端に置く丸のオブジェクト
	GameObjectReference mFadeObject;			//暗転に使うFadeBehaviourのオブジェクト

	float mBarWidth = 1060.0f;					//進捗100%のときのバーの幅（ピクセル）
	float mMinimumDisplaySeconds = 2.5f;		//読み込みがすぐ終わってもチップスを読めるように表示し続ける秒数
	float mTipIntervalSeconds = 6.0f;			//チップス1件の表示時間
	float mTipFadeSeconds = 0.4f;				//チップスの切替のフェード時間
	float mFadeSeconds = 0.4f;					//ロード画面の出入りの暗転時間
	float mProgressFollowSpeed = 0.8f;			//表示の進捗が1秒で進める上限

	Image* mProgressFill = nullptr;
	UIText* mPercentText = nullptr;
	UIText* mTipText = nullptr;
	RectTransform* mDotRect = nullptr;
	FadeBehaviour* mFade = nullptr;

	LoadingTipPicker mTipPicker;
	float mElapsedSeconds = 0.0f;				//ロード画面を表示してからの秒数
	float mTipElapsedSeconds = 0.0f;			//今のチップスを表示してからの秒数
	float mDisplayedProgress = 0.0f;			//画面に表示している進捗（0～1）
	bool mHasStartedFadeIn = false;				//暗転からの復帰を開始したか
	bool mIsFinishing = false;					//シーンの切替へ向けて暗転を始めたか

	/** @brief UUIDで保存された参照先を実際のUI部品へ解決する。欠けている部品は更新を飛ばす */
	void ResolveReferences();
	/**
	 * @brief 実際の進捗を追いかけてバーと割合の表示と丸の位置を更新する
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateProgress(float deltaTime);
	/**
	 * @brief 時間に応じてチップスのフェードと切替を行う
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateTip(float deltaTime);
	/** @brief 読み込みと最低表示時間を満たしたら暗転し、終わった時点でシーンの切替を許可する */
	void TryFinish();
};
