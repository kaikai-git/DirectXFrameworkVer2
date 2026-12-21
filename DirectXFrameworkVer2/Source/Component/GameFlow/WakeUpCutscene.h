#pragma once
#include "Component.h"
#include "GameObject/GameObjectReference.h"

class CapsuleCollider;
class FirstPersonCamera;
class Image;
class ItemPickupMarker;
class PlayerDetector;
class PlayerCapture;
class PlayerInventory;
class PlayerMover;
class Transform;
class UIText;

/**
 * @brief Play開始時に、床に倒れた状態から目覚めて起き上がる一人称の演出を再生する
 *
 * 再生中はプレイヤーの移動と視点操作を止め、カメラの高さ・角度・暗転・視界ぼかしを
 * 経過時間から毎フレーム求め直す。
 * 起き上がった後は操作を止めたまま独白を文字送りし、読み終える時間を置いて消してから、
 * 視点操作の角度を同期して操作を戻す。
 * Enableを外してPlayすると演出を飛ばして通常どおり開始できる。
 */
class WakeUpCutscene : public Component
{
	DECLARE_COMPONENT(WakeUpCutscene)

public:
	/** @brief ある時刻のカメラ姿勢と画面効果 */
	struct Pose
	{
		float cameraHeight = 0.0f;	// プレイヤー基準のカメラのローカル高さ
		float pitch = 0.0f;			// 上下角（度）。負の値で上を向く
		float roll = 0.0f;			// 首の傾き（度）
		float blurStrength = 0.0f;	// 0～1の視界ぼかしの強さ
		float blackoutAlpha = 0.0f;	// 0～1の暗転の不透明度
	};

	WakeUpCutscene(GameObject* owner, int updateOrder = 100);
	/** @brief 演出の途中でStopやシーン変更が起きても、保存されない視界ぼかしを残さない */
	~WakeUpCutscene() override;

	void StartRuntime() override;
	/**
	 * @brief 起き上がりを進め、その後は独白が消えて操作を返すまで更新する
	 */
	void UpdateRuntime() override;

	/**
	 * @brief 演出の経過時間からカメラ姿勢と画面効果を求める
	 * @param elapsedTime 演出開始からの経過時間（秒）
	 * @param floorHeight プレイヤー基準の床面のローカル高さ
	 * @param standingHeight 立ち姿勢のカメラのローカル高さ
	 * @return 指定時刻のカメラ姿勢と画面効果
	 */
	Pose EvaluatePose(float elapsedTime, float floorHeight, float standingHeight) const;

	/** @return 倒れている時間・上体を起こす時間・立ち上がる時間を合わせた演出全体の長さ（秒） */
	float GetTotalDuration() const;
	bool IsPlaying() const { return mIsPlaying; }
	/** @return 起き上がりか独白の途中で、プレイヤーの操作を止めている間はtrue。操作案内はこれがfalseになってから出す */
	bool IsControlLocked() const { return mIsControlLocked; }

private:
	GameObjectReference mPlayerObject;		//未設定ならTag::Playerで探す
	GameObjectReference mCameraObject;		//未設定ならプレイヤーの子のFirstPersonCameraを使う
	GameObjectReference mBlackoutObject;	//暗転に使う全画面のImage
	GameObjectReference mHudObject;			//演出中に隠すHUDのルート。暗転用Imageはこの外に置く
	GameObjectReference mMessageTextObject;	//独白を描くUIText。HUDの配下に置く
	GameObjectReference mMessageBackgroundObject;	//独白の裏に敷く帯のImage。明るい背景でも文字を読めるようにする。未設定なら文字だけを出す
	std::string mMessageText;				//起き上がった後に表示する独白（UTF-8）。空なら表示しない
	float mMessageDelay = 0.3f;				//起き上がってから独白を出し始めるまでの時間
	float mMessageCharacterInterval = 0.06f;	//独白を1文字ずつ出す間隔
	float mMessageHoldDuration = 3.0f;		//全文が出てから消し始めるまでの、読むための時間
	float mMessageFadeDuration = 0.5f;		//独白を透明にしていく時間。0なら即座に消す

	//時間（秒）
	float mLyingDuration = 2.6f;			//倒れたままでいる時間
	float mSitUpDuration = 1.6f;			//上体を起こす時間
	float mStandUpDuration = 1.8f;			//座った姿勢から立ち上がる時間
	float mBlackoutHoldDuration = 0.6f;		//目を閉じたまま真っ黒にしておく時間
	float mBlackoutFadeDuration = 1.6f;		//暗転が明けるまでの時間

	//姿勢。高さは床から立ち姿勢のカメラまでを1とした割合
	float mLyingHeightRatio = 0.08f;
	float mSittingHeightRatio = 0.45f;
	float mLyingPitch = -70.0f;				//倒れて天井を見上げる角度
	float mLyingRoll = 25.0f;				//倒れて首が横に傾いている角度
	float mSittingPitch = 12.0f;			//上体を起こして足元を見下ろす角度
	float mSittingRoll = 6.0f;
	float mBreathingAngle = 1.5f;			//倒れている間の呼吸による上下の揺れ
	float mStandWobbleAngle = 3.0f;			//立ち上がるときのふらつき

	//視界ぼかし
	float mMaxBlurRadiusPixels = 14.0f;		//ぼかしが最大のときに画面端で参照する半径（1080p換算）
	float mFocusPulseDepth = 0.35f;			//ピントが合いかけるときにぼかしが弱まる割合
	float mFocusPulseFrequency = 0.6f;		//ピントが合いかけては戻る1秒あたりの回数

	//実行時の状態
	Transform* mCameraTransform = nullptr;
	FirstPersonCamera* mFirstPersonCamera = nullptr;
	PlayerMover* mPlayerMover = nullptr;
	PlayerDetector* mPlayerDetector = nullptr;
	PlayerCapture* mPlayerCapture = nullptr;
	PlayerInventory* mPlayerInventory = nullptr;
	CapsuleCollider* mPlayerCapsule = nullptr;
	ItemPickupMarker* mItemPickupMarker = nullptr;
	Image* mBlackoutImage = nullptr;
	float mFloorHeight = 0.0f;
	float mStandingHeight = 0.0f;
	float mElapsedTime = 0.0f;
	bool mIsPlaying = false;				//起き上がりのカメラ演出を再生中か
	bool mIsControlLocked = false;			//プレイヤー操作を止めているか。起き上がりの後も独白が消えるまで続く
	bool mReplayRequested = false;
	bool mHudWasActive = true;
	bool mMarkerWasEnabled = true;

	//独白の表示段階。起き上がりの正常終了でWaitingに入り、上から順に進んでHiddenへ戻る
	enum class MessageState
	{
		Hidden,		//掴みや演出の再生し直しで独白を中断した場合も非表示にする
		Waiting,	//起き上がった直後。mMessageDelayが過ぎるのを待つ
		Typing,		//UITextが文字送りをしている
		Holding,	//全文を表示したまま読む時間を取っている
		FadingOut,	//不透明度を下げて消している
	};
	MessageState mMessageState = MessageState::Hidden;
	float mMessageElapsedTime = 0.0f;		//現在の段階に入ってからの経過時間（秒）。段階が変わるたびに0へ戻す

	UIText* GetMessageText() const;
	/**
	 * @brief 独白の文字と裏の帯を同じ不透明度にそろえ、帯だけが残ったり先に消えたりしないようにする
	 * @param opacity 0で非表示、1で完全に表示。0の時は描画自体も止める
	 */
	void SetMessageOpacity(float opacity);
	/** @brief 演出を再生し直したときや敵に掴まれたときに独白の再生と表示を止める */
	void HideMessage();
	/** @brief 独白を消し、止めていたプレイヤーの操作を返す。独白を最後まで見せた時と表示できない時に使う */
	void FinishMessage();
	/**
	 * @brief 起き上がり後の待機・全文表示の保持・フェードを進め、消え終わったら操作を返す
	 * @param deltaTime シミュレーションの経過時間（秒）
	 */
	void UpdateMessage(float deltaTime);

	/**
	 * @brief 照準・取得表示・取得マーカーを、演出の開始前の表示状態へ戻す
	 */
	void RestoreHud();

	/**
	 * @brief プレイヤー・カメラ・暗転用Imageを解決する
	 * @return 演出に必須のカメラが見つかった場合はtrue
	 */
	bool ResolveTargets();

	/** @brief 操作を止めて最初の姿勢を適用し、演出を開始する */
	void Begin();

	/** @brief 最後の姿勢を確定させてHUDを戻し、操作は止めたまま独白の表示待機を始める */
	void Finish();

	/** @brief 視点角度を同期し、移動・視点・インタラクト・所持品の各操作を有効にする */
	void ReturnControl();

	/** @brief 敵に掴まれたときに、操作を止めたまま起き上がり演出と独白を中断する */
	void AbortForCapture();

	/**
	 * @brief 求めた姿勢と画面効果を、カメラ・暗転・ポストプロセスへ反映する
	 * @param pose 反映する姿勢と画面効果
	 */
	void ApplyPose(const Pose& pose);

	/**
	 * @brief 暗転用Imageの色を保ったまま不透明度だけを変更する
	 * @param alpha 0～1の不透明度
	 */
	void SetBlackoutAlpha(float alpha);
};
