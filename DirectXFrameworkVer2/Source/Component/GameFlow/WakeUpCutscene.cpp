#include "WakeUpCutscene.h"

#include "CapsuleCollider.h"
#include "CursorLock.h"
#include "FirstPersonCamera.h"
#include "GameObject.h"
#include "InputAction.h"
#include "Player/PlayerHealth.h"
#include "Player/PlayerMover.h"
#include "SceneManager.h"
#include "ScreenEffectState.h"
#include "Transform.h"
#include "UI/Image.h"
#include "UI/ItemPickupMarker.h"
#include "UI/UIText.h"
#include <algorithm>
#include <cmath>
#include <imgui.h>
#include <iostream>
#include <string_view>

namespace
{
	constexpr float Pi = 3.14159265359f;
	constexpr float TwoPi = Pi * 2.0f;
	constexpr float MinimumPhaseDuration = 0.01f;
	constexpr float MaxFrameStep = 0.1f;			//読み込み直後などの長いフレームで演出を飛ばさないための上限
	constexpr float BreathingFrequency = 0.3f;		//1呼吸がおよそ3秒になる周期
	constexpr float StandWobbleFrequency = 1.1f;	//立ち上がりの間に1～2回ふらつく周期

	/**
	 * @brief 区間の始点と終点で変化の速さが0になる補間係数を求める
	 * @param progress 0～1の区間の進行率
	 * @return 0～1の補間係数
	 */
	float SmoothStep(float progress)
	{
		const float t = std::clamp(progress, 0.0f, 1.0f);
		return t * t * (3.0f - 2.0f * t);
	}

	/**
	 * @brief 指定した区間の中での進行率を求める
	 * @param time 演出開始からの経過時間
	 * @param start 区間の開始時刻
	 * @param duration 区間の長さ
	 * @return 区間の前は0、後は1に制限した進行率
	 */
	float PhaseProgress(float time, float start, float duration)
	{
		return std::clamp((time - start) / (std::max)(duration, MinimumPhaseDuration), 0.0f, 1.0f);
	}
}

/**
 * @brief 演出の時間・姿勢・ぼかしの調整値をPropertyへ登録する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
WakeUpCutscene::WakeUpCutscene(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// UITextが要求するUTF-8を保証し、コンパイラの実行文字コードによって既定の独白が文字化けしないようにする。
	constexpr std::u8string_view DefaultMessage = u8"ここはどこだ、はやくここから脱出しなければ";
	mMessageText.assign(DefaultMessage.begin(), DefaultMessage.end());
	RegisterGameObjectProperty("PlayerObject", "Player Object", mPlayerObject);
	RegisterGameObjectProperty("CameraObject", "Camera Object", mCameraObject);
	RegisterGameObjectProperty("BlackoutObject", "Blackout Object", mBlackoutObject);
	RegisterGameObjectProperty("HudObject", "Hud Object", mHudObject);
	RegisterGameObjectProperty("MessageTextObject", "Message Text Object", mMessageTextObject);
	RegisterGameObjectProperty("MessageBackgroundObject", "Message Background Object", mMessageBackgroundObject);
	RegisterStringProperty("MessageText", "Message Text", mMessageText);
	RegisterFloatProperty("MessageDelay", "Message Delay", mMessageDelay, 0.05f, 0.0f, 10.0f);
	RegisterFloatProperty("MessageCharacterInterval", "Message Character Interval", mMessageCharacterInterval, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("MessageHoldDuration", "Message Hold Duration", mMessageHoldDuration, 0.1f, 0.0f, 30.0f);
	RegisterFloatProperty("MessageFadeDuration", "Message Fade Duration", mMessageFadeDuration, 0.05f, 0.0f, 10.0f);

	RegisterFloatProperty("LyingDuration", "Lying Duration", mLyingDuration, 0.05f, MinimumPhaseDuration, 30.0f);
	RegisterFloatProperty("SitUpDuration", "Sit Up Duration", mSitUpDuration, 0.05f, MinimumPhaseDuration, 30.0f);
	RegisterFloatProperty("StandUpDuration", "Stand Up Duration", mStandUpDuration, 0.05f, MinimumPhaseDuration, 30.0f);
	RegisterFloatProperty("BlackoutHoldDuration", "Blackout Hold Duration", mBlackoutHoldDuration, 0.05f, 0.0f, 30.0f);
	RegisterFloatProperty("BlackoutFadeDuration", "Blackout Fade Duration", mBlackoutFadeDuration, 0.05f, MinimumPhaseDuration, 30.0f);

	RegisterFloatProperty("LyingHeightRatio", "Lying Height Ratio", mLyingHeightRatio, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("SittingHeightRatio", "Sitting Height Ratio", mSittingHeightRatio, 0.01f, 0.0f, 1.0f);
	// FirstPersonCameraと同じ上下限にし、真上・真下を向いて左右の向きが定まらなくなるのを防ぐ。
	RegisterFloatProperty("LyingPitch", "Lying Pitch", mLyingPitch, 0.5f, -89.0f, 89.0f);
	RegisterFloatProperty("LyingRoll", "Lying Roll", mLyingRoll, 0.5f, -90.0f, 90.0f);
	RegisterFloatProperty("SittingPitch", "Sitting Pitch", mSittingPitch, 0.5f, -89.0f, 89.0f);
	RegisterFloatProperty("SittingRoll", "Sitting Roll", mSittingRoll, 0.5f, -90.0f, 90.0f);
	RegisterFloatProperty("BreathingAngle", "Breathing Angle", mBreathingAngle, 0.1f, 0.0f, 10.0f);
	RegisterFloatProperty("StandWobbleAngle", "Stand Wobble Angle", mStandWobbleAngle, 0.1f, 0.0f, 15.0f);

	RegisterFloatProperty("MaxBlurRadiusPixels", "Max Blur Radius (px @1080p)", mMaxBlurRadiusPixels, 0.5f, 0.0f, 64.0f);
	RegisterFloatProperty("FocusPulseDepth", "Focus Pulse Depth", mFocusPulseDepth, 0.01f, 0.0f, 1.0f);
	RegisterFloatProperty("FocusPulseFrequency", "Focus Pulse Frequency", mFocusPulseFrequency, 0.05f, 0.0f, 5.0f);

	RegisterFloatProperty("ElapsedTime", "Elapsed Time", mElapsedTime, 0.01f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);
	// 再生要求はデバッグ操作だけに留め、SceneやSnapshotへ保存しない。
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			const bool canReplay = SceneManager::GetInstance().IsSimulationRunning() && IsEnabled()
				&& !mIsPlaying && !mReplayRequested;
			ImGui::BeginDisabled(!canReplay);
			if (ImGui::Button("Replay")) mReplayRequested = true;
			ImGui::EndDisabled();
		});
}

WakeUpCutscene::~WakeUpCutscene()
{
	// 他のComponentは先に破棄されている可能性があるため触れず、共有のぼかし状態だけを戻す。
	if (mIsPlaying)
	{
		ScreenEffectState::ClearVisionBlur();
	}
}

void WakeUpCutscene::StartRuntime()
{
	mIsPlaying = false;
	mReplayRequested = false;
	mElapsedTime = 0.0f;

	// GameObjectは無効なComponentのStartRuntimeも呼ぶため、Enableを外した場合はここで演出を飛ばす。
	// 暗転用の画像が不透明のまま保存されていても、操作開始時に画面を覆わないよう透明にしておく。
	if (!IsEnabled())
	{
		HideMessage();
		ResolveTargets();
		// 操作を止めている途中で無効にしてやり直した場合も、演出を飛ばす以上は操作を返す。
		ReturnControl();
		SetBlackoutAlpha(0.0f);
		return;
	}

	Begin();
}

void WakeUpCutscene::UpdateRuntime(float deltaTime)
{
	// Inspectorの再生ボタンは描画中に押されるため、ゲーム状態の変更はRuntime更新まで遅らせる。
	if (mReplayRequested)
	{
		mReplayRequested = false;
		Begin();
	}
	// 起き上がった後も独白が消えるまでは操作を止めたままにするため、カメラ演出とは別に更新する。
	if (!mIsPlaying)
	{
		if (mIsControlLocked)
		{
			// 独白の途中で死亡した場合も、起き上がり中と同じく死亡時のカメラ演出を優先する。
			if (mPlayerHealth && mPlayerHealth->IsDead())
			{
				AbortForDeath();
				return;
			}
			// 視点操作はまだ止めているため、起き上がり中と同じくカーソルの固定を代わりに要求する。
			CursorLock::RequestLock();
		}
		UpdateMessage(deltaTime);
		return;
	}

	// 演出中に敵の攻撃などで死亡した場合は、死亡時のカメラ演出を優先して打ち切る。
	if (mPlayerHealth && mPlayerHealth->IsDead())
	{
		AbortForDeath();
		return;
	}

	// 視点操作を止めている間はFirstPersonCameraがカーソル固定を要求しないため、代わりに要求して表示させない。
	CursorLock::RequestLock();

	mElapsedTime += std::clamp(deltaTime, 0.0f, MaxFrameStep);
	if (mElapsedTime >= GetTotalDuration())
	{
		Finish();
		return;
	}

	// PlayerMoverのStartRuntimeが立ち姿勢の高さを書き込む場合があるため、毎フレーム姿勢を適用し直す。
	ApplyPose(EvaluatePose(mElapsedTime, mFloorHeight, mStandingHeight));
}

float WakeUpCutscene::GetTotalDuration() const
{
	return (std::max)(mLyingDuration, MinimumPhaseDuration)
		+ (std::max)(mSitUpDuration, MinimumPhaseDuration)
		+ (std::max)(mStandUpDuration, MinimumPhaseDuration);
}

/**
 * @brief 倒れている・上体を起こす・立ち上がるの3区間で姿勢を補間し、暗転とぼかしを全体の時間から求める
 * @param elapsedTime 演出開始からの経過時間（秒）
 * @param floorHeight プレイヤー基準の床面のローカル高さ
 * @param standingHeight 立ち姿勢のカメラのローカル高さ
 * @return 指定時刻のカメラ姿勢と画面効果
 */
WakeUpCutscene::Pose WakeUpCutscene::EvaluatePose(float elapsedTime, float floorHeight, float standingHeight) const
{
	const float totalDuration = GetTotalDuration();

	// 終了後は揺れの計算誤差を含めず、通常操作と同じ立ち姿勢・正面向き・効果なしに確定させる。
	if (elapsedTime >= totalDuration)
	{
		Pose finalPose;
		finalPose.cameraHeight = standingHeight;
		return finalPose;
	}

	const float sitUpDuration = (std::max)(mSitUpDuration, MinimumPhaseDuration);
	const float standUpDuration = (std::max)(mStandUpDuration, MinimumPhaseDuration);
	const float sitUpStart = (std::max)(mLyingDuration, MinimumPhaseDuration);
	const float standUpStart = sitUpStart + sitUpDuration;
	const float time = (std::max)(elapsedTime, 0.0f);

	// 床から立ち姿勢のカメラまでを1とした割合で高さを決め、シーンごとの縮尺の違いに合わせる。
	const float lyingHeight = std::lerp(floorHeight, standingHeight, mLyingHeightRatio);
	const float sittingHeight = std::lerp(floorHeight, standingHeight, mSittingHeightRatio);

	Pose pose;
	float breathingWeight = 0.0f;
	if (time < sitUpStart)
	{
		pose.cameraHeight = lyingHeight;
		pose.pitch = mLyingPitch;
		pose.roll = mLyingRoll;
		breathingWeight = 1.0f;
	}
	else if (time < standUpStart)
	{
		// 区間の始点と終点で動きを止め、倒れた姿勢から座った姿勢へ力を入れて起き上がる緩急を付ける。
		const float blend = SmoothStep(PhaseProgress(time, sitUpStart, sitUpDuration));
		pose.cameraHeight = std::lerp(lyingHeight, sittingHeight, blend);
		pose.pitch = std::lerp(mLyingPitch, mSittingPitch, blend);
		pose.roll = std::lerp(mLyingRoll, mSittingRoll, blend);
		// 上体を起こすにつれて呼吸の揺れを消し、揺れたまま立ち姿勢へ移らないようにする。
		breathingWeight = 1.0f - blend;
	}
	else
	{
		const float progress = PhaseProgress(time, standUpStart, standUpDuration);
		const float blend = SmoothStep(progress);
		pose.cameraHeight = std::lerp(sittingHeight, standingHeight, blend);
		pose.pitch = std::lerp(mSittingPitch, 0.0f, blend);
		pose.roll = std::lerp(mSittingRoll, 0.0f, blend);

		// sin(π×進行率)を掛けて区間の始点と終点で揺れを0にし、
		// 座った姿勢から入る瞬間と操作へ戻る瞬間に首の傾きが飛ばないようにする。
		const float wobbleEnvelope = std::sin(progress * Pi);
		pose.roll += mStandWobbleAngle * std::sin(TwoPi * StandWobbleFrequency * (time - standUpStart)) * wobbleEnvelope;
	}

	// 呼吸の位相は区間ではなく演出全体の経過時間から求め、区間の境目でも揺れを連続させる。
	// 開始時刻ではsinが0になるため、最初のフレームは設定した倒れた角度そのものになる。
	pose.pitch += mBreathingAngle * std::sin(TwoPi * BreathingFrequency * time) * breathingWeight;

	// 目を閉じている間は真っ黒に保ち、その後に暗転を明けて目を開けた様子にする。
	const float blackoutHold = (std::max)(mBlackoutHoldDuration, 0.0f);
	pose.blackoutAlpha = 1.0f - SmoothStep(PhaseProgress(time, blackoutHold, mBlackoutFadeDuration));

	// 暗転が明け始めてから演出の終了までをかけて、最大のぼかしから徐々に視界をクリアにする。
	// 暗転中に弱め始めると、目を開けた瞬間にすでにピントが合いかけて見えるため、開始時刻をそろえる。
	const float blurStart = (std::min)(blackoutHold, totalDuration);
	const float blurProgress = PhaseProgress(time, blurStart, totalDuration - blurStart);
	const float baseBlur = 1.0f - SmoothStep(blurProgress);

	// 余弦で0から始まる脈動を作り、ピントが合いかけてはまたぼやける寝起きの見え方にする。
	// 全体の強さに掛けるため終了に近づくほど揺れも小さくなり、最後は必ず0になる。
	const float focusTime = (std::max)(time - blurStart, 0.0f);
	const float focusPulse = 0.5f - 0.5f * std::cos(TwoPi * mFocusPulseFrequency * focusTime);
	pose.blurStrength = baseBlur * (1.0f - std::clamp(mFocusPulseDepth, 0.0f, 1.0f) * focusPulse);
	return pose;
}

bool WakeUpCutscene::ResolveTargets()
{
	// 参照が未設定でも既存シーンへ置くだけで動くよう、FirstPersonCameraと同じくTagからプレイヤーを探す。
	GameObject* player = mPlayerObject.Get();
	if (!player)
	{
		Scene* scene = SceneManager::GetInstance().GetCurrentScene();
		player = scene ? scene->FindGameObjectWithTag(Tag::Player) : nullptr;
	}

	GameObject* cameraObject = mCameraObject.Get();
	if (!cameraObject && player)
	{
		for (GameObject* child : player->GetChildren())
		{
			if (child && child->GetComponent<FirstPersonCamera>())
			{
				cameraObject = child;
				break;
			}
		}
	}

	mPlayerMover = player ? player->GetComponent<PlayerMover>() : nullptr;
	mPlayerHealth = player ? player->GetComponent<PlayerHealth>() : nullptr;
	mPlayerCapsule = player ? player->GetComponent<CapsuleCollider>() : nullptr;
	mItemPickupMarker = player ? player->GetComponent<ItemPickupMarker>() : nullptr;
	mCameraTransform = cameraObject ? cameraObject->GetTransform() : nullptr;
	mFirstPersonCamera = cameraObject ? cameraObject->GetComponent<FirstPersonCamera>() : nullptr;

	GameObject* blackoutObject = mBlackoutObject.Get();
	mBlackoutImage = blackoutObject ? blackoutObject->GetComponent<Image>() : nullptr;
	return mCameraTransform != nullptr;
}

void WakeUpCutscene::Begin()
{
	HideMessage();
	if (!ResolveTargets())
	{
		// カメラが無いまま操作だけを止めると、プレイヤーが動けなくなるため演出自体を行わない。
		std::cerr << "WakeUpCutscene: Camera was not found. The cutscene was skipped." << std::endl;
		// 独白の途中からの再生し直しでここへ来た場合も、止めたままにせず操作を返す。
		ReturnControl();
		SetBlackoutAlpha(0.0f);
		return;
	}

	// 立ち姿勢の高さはPlayerMoverと共有し、演出の終了後にしゃがみ処理の基準とずれないようにする。
	mStandingHeight = mPlayerMover ? mPlayerMover->GetStandingHeight() : mCameraTransform->GetLocalPosition().y;

	// プレイヤーは水平にしか移動せず足元を床に置いて配置されるため、カプセルの下端を床面とみなす。
	// 下端はしゃがみでカプセルの高さが変わっても固定されるので、保存されている形状から求められる。
	mFloorHeight = mPlayerCapsule
		? mPlayerCapsule->GetCenter().y - mPlayerCapsule->GetHeight() * 0.5f
		: 0.0f;

	// 演出中の入力で移動・視点操作・アイテム操作が行われないよう、操作を止めてUI用の入力へ切り替える。
	// 元から無効にされていたComponentを終了時に勝手に有効化しないよう、開始前の状態を覚えておく。
	// 独白の途中でInspectorから再生し直した場合は、すでにこの演出が操作を止めている。
	// その無効状態を「元から無効だった」と覚えてしまうと操作が戻らなくなるため、最初に止めた時の記録を残す。
	if (mPlayerMover)
	{
		if (!mIsControlLocked) mMoverWasEnabled = mPlayerMover->IsEnabled();
		mPlayerMover->SetEnabled(false);
	}
	if (mFirstPersonCamera)
	{
		if (!mIsControlLocked) mCameraWasEnabled = mFirstPersonCamera->IsEnabled();
		mFirstPersonCamera->SetEnabled(false);
	}
	InputAction::ChangeActionMap(ActionMap::UI);

	// 照準・取得表示・アイテムの取得マーカーはポストプロセスの後に描かれてぼけないため、
	// ぼやけた視界の上にくっきり残らないよう演出中は隠す。
	if (GameObject* hud = mHudObject.Get())
	{
		mHudWasActive = hud->IsActive();
		hud->SetActive(false);
	}
	if (mItemPickupMarker)
	{
		mMarkerWasEnabled = mItemPickupMarker->IsEnabled();
		mItemPickupMarker->SetEnabled(false);
	}

	mElapsedTime = 0.0f;
	mIsPlaying = true;
	mIsControlLocked = true;
	ApplyPose(EvaluatePose(0.0f, mFloorHeight, mStandingHeight));
}

void WakeUpCutscene::Finish()
{
	mIsPlaying = false;
	mElapsedTime = GetTotalDuration();
	ApplyPose(EvaluatePose(mElapsedTime, mFloorHeight, mStandingHeight));

	// 独白のUITextはHUDの配下にあるため、操作を返すより先にHUDだけを戻す。
	RestoreHud();
	// 正常終了だけを独白の起点にし、死亡による中断や無効化では表示しない。
	mMessageState = MessageState::Waiting;
	mMessageElapsedTime = 0.0f;
	// 表示先や文章が無い場合は待つものが無いため、同じフレームのうちに判定して操作を返す。
	UpdateMessage(0.0f);
}

void WakeUpCutscene::ReturnControl()
{
	// 演出を再生していない時や返した後に呼ばれても、他の処理が切り替えた入力や有効状態を上書きしない。
	if (!mIsControlLocked) return;
	mIsControlLocked = false;

	if (mFirstPersonCamera)
	{
		// 演出で動かしたカメラの角度を視点操作の基準へ取り込み、操作が戻った瞬間に視点が飛ばないようにする。
		mFirstPersonCamera->SyncLookAnglesFromTransform();
		mFirstPersonCamera->SetEnabled(mCameraWasEnabled);
	}
	if (mPlayerMover)
	{
		mPlayerMover->SetEnabled(mMoverWasEnabled);
	}
	InputAction::ChangeActionMap(ActionMap::Player);
}

void WakeUpCutscene::AbortForDeath()
{
	mIsPlaying = false;
	// 以降の操作はPlayerHealthと死亡後の画面が管理するため、独白の終了で操作を返さないようにする。
	mIsControlLocked = false;
	HideMessage();
	ScreenEffectState::ClearVisionBlur();
	SetBlackoutAlpha(0.0f);

	// 死亡時のカメラ演出はFirstPersonCameraの更新で進むため、視点側だけを戻す。
	// 移動はPlayerHealthが止めており、入力の切り替えも死亡後の画面側に任せる。
	if (mFirstPersonCamera)
	{
		mFirstPersonCamera->SetEnabled(mCameraWasEnabled);
	}
	RestoreHud();
}

UIText* WakeUpCutscene::GetMessageText() const
{
	GameObject* messageObject = mMessageTextObject.Get();
	return messageObject ? messageObject->GetComponent<UIText>() : nullptr;
}

void WakeUpCutscene::HideMessage()
{
	mMessageState = MessageState::Hidden;
	mMessageElapsedTime = 0.0f;
	if (UIText* text = GetMessageText())
	{
		text->CompleteTypewriter();
	}
	SetMessageOpacity(0.0f);
}

void WakeUpCutscene::SetMessageOpacity(float opacity)
{
	const float clampedOpacity = std::clamp(opacity, 0.0f, 1.0f);
	// GameObjectまで無効にすると開始処理が遅れるため、描画・文字送りのComponentだけを止める。
	const bool isVisible = clampedOpacity > 0.0f;
	if (UIText* text = GetMessageText())
	{
		text->SetOpacity(clampedOpacity);
		text->SetEnabled(isVisible);
	}

	GameObject* backgroundObject = mMessageBackgroundObject.Get();
	if (Image* background = backgroundObject ? backgroundObject->GetComponent<Image>() : nullptr)
	{
		// 帯の濃さは画像側で決めているため、色はシーンの設定を残して不透明度だけを文字に合わせる。
		DirectX::SimpleMath::Color color = background->GetColor();
		color.w = clampedOpacity;
		background->SetColor(color);
		background->SetEnabled(isVisible);
	}
}

void WakeUpCutscene::FinishMessage()
{
	HideMessage();
	ReturnControl();
}

void WakeUpCutscene::UpdateMessage(float deltaTime)
{
	if (mMessageState == MessageState::Hidden) return;
	UIText* text = GetMessageText();
	// 表示先が失われたり死亡でHUDが隠れたりした後に、独白だけが再び現れないよう打ち切る。
	// 表示できない独白を待ち続けて操作不能のままにならないよう、打ち切る時も操作は返す。
	if (!text || !text->GetOwner()->IsActive() || mMessageText.empty() || (mPlayerHealth && mPlayerHealth->IsDead()))
	{
		FinishMessage();
		return;
	}
	const float frameTime = std::isfinite(deltaTime) ? (std::max)(deltaTime, 0.0f) : 0.0f;
	mMessageElapsedTime += frameTime;

	switch (mMessageState)
	{
	case MessageState::Waiting:
		if (mMessageElapsedTime >= mMessageDelay)
		{
			text->SetText(mMessageText);
			// 文字が出始める前に帯を敷いておき、1文字目から背景に埋もれずに読めるようにする。
			SetMessageOpacity(1.0f);
			text->StartTypewriter(mMessageCharacterInterval);
			mMessageState = MessageState::Typing;
			mMessageElapsedTime = 0.0f;
		}
		break;
	case MessageState::Typing:
		// 文字送りの速度や文章の長さが変わっても、全文が見えてから読む時間を確保する。
		if (!text->IsTyping())
		{
			mMessageState = MessageState::Holding;
			mMessageElapsedTime = 0.0f;
		}
		break;
	case MessageState::Holding:
		if (mMessageElapsedTime >= mMessageHoldDuration)
		{
			mMessageState = MessageState::FadingOut;
			mMessageElapsedTime = 0.0f;
			if (mMessageFadeDuration <= 0.0f) FinishMessage();
		}
		break;
	case MessageState::FadingOut:
		if (mMessageElapsedTime >= mMessageFadeDuration)
		{
			FinishMessage();
			break;
		}
		// 全文の可読時間を終えてから不透明度を下げ、読みかけの文字が消えないようにする。
		SetMessageOpacity(1.0f - mMessageElapsedTime / mMessageFadeDuration);
		break;
	default:
		break;
	}
}

void WakeUpCutscene::RestoreHud()
{
	if (GameObject* hud = mHudObject.Get())
	{
		hud->SetActive(mHudWasActive);
	}
	if (mItemPickupMarker)
	{
		mItemPickupMarker->SetEnabled(mMarkerWasEnabled);
	}
}

void WakeUpCutscene::ApplyPose(const Pose& pose)
{
	if (mCameraTransform)
	{
		// 水平位置はプレイヤーの子としての配置を保ち、目線の高さだけを床から立ち姿勢まで動かす。
		Vector3 position = mCameraTransform->GetLocalPosition();
		position.y = pose.cameraHeight;
		mCameraTransform->SetLocalPosition(position);

		// 左右の向きはFirstPersonCameraと同じくプレイヤー側の回転に任せ、カメラには上下角と傾きだけを与える。
		// rollは上下に向けた後の視線を軸に回るため、天井を見上げたまま頭を横に倒した見え方になる。
		mCameraTransform->SetLocalRotation(pose.pitch, 0.0f, pose.roll);
	}

	SetBlackoutAlpha(pose.blackoutAlpha);
	ScreenEffectState::SetVisionBlur(pose.blurStrength, mMaxBlurRadiusPixels);
}

void WakeUpCutscene::SetBlackoutAlpha(float alpha)
{
	if (!mBlackoutImage) return;

	// 色はシーン側の設定を残し、黒以外の色で目覚めの明暗を付けたい場合にも使えるようにする。
	DirectX::SimpleMath::Color color = mBlackoutImage->GetColor();
	color.w = std::clamp(alpha, 0.0f, 1.0f);
	mBlackoutImage->SetColor(color);
}
