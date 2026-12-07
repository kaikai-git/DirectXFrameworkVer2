#include "Animator.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "IAnimationEventReceiver.h"
#include "ResourceManager.h"
#include "SceneManager.h"
#include "SkeletalMeshRenderer.h"
#include "System/GameLoop/GameTime.h"
#include "imgui.h"
#include <iostream>

/** @details
 * - 同じ GameObject で後から更新される部品がそのフレームの再生状態を参照できるよう、更新順を 0 にする
 */
Animator::Animator(GameObject* owner) : Component(owner, 0)
{
	RegisterBoolProperty("Playing", "再生中", mPlaying);
	RegisterBoolProperty("Loop", "ループ再生", mLoop);
	RegisterFloatProperty("PlaybackSpeed", "再生速度", mPlaybackSpeed, 0.05f, 0.0f, 5.0f);
}

void Animator::InvalidatePose(bool updateSkin)
{
	if (auto* skin = mOwner->GetComponent<SkeletalMeshRenderer>()) skin->InvalidateAnimationPose(updateSkin);
}

/** @details
 * - 登録名を保存し、クリップの先頭を指定の倍率で再生するよう設定する
 * - 切り替え前後の姿勢を区別し、次の描画で新しい姿勢を計算するようにする
 */
void Animator::SetAnimation(const std::string& key, float speed)
{
	mAnimationKey = key;
	mBlender.Play(LoadAnimationClip(key), speed);
	InvalidatePose(true);
}

/** @details
 * - 切り替え先の登録名を保存し、指定した秒数でクリップ間の補間を始める
 * - 切り替え前後の姿勢を区別し、次の描画で補間結果を反映する
 */
void Animator::BlendToAnimation(const std::string& key, float duration, float speed)
{
	mAnimationKey = key;
	mBlender.CrossFade(LoadAnimationClip(key), duration, speed);
	InvalidatePose(true);
}

/** @details
 * - 指定された進行率に再生位置を合わせる
 * - シーク前後の姿勢を区別し、次の描画で指定位置の姿勢を反映する
 */
void Animator::SetAnimationPhase(float phase)
{
	mBlender.SetNormalizedTime(phase);
	InvalidatePose(true);
}

/** @details
 * - 再生状態が同じなら、そのまま終了する
 * - 再生状態を切り替え、最後に描画した姿勢を保ったまま、切り替え前後を区別する
 */
void Animator::SetPlaying(bool playing)
{
	if (mPlaying == playing) return;
	mPlaying = playing;
	InvalidatePose(false);
}

/** @details
 * - 登録名が空ならクリップ未選択として nullptr を返す
 * - 登録名からファイルのパスを求めて共有クリップを取得し、読み込みに失敗した場合は登録名を出力する
 */
std::shared_ptr<const AnimationClip> Animator::LoadAnimationClip(const std::string& animationKey)
{
	// 空の登録名はクリップ未選択の初期姿勢を表す。
	if (animationKey.empty()) return nullptr;
	const std::string animationPath =
		AssetRegistry::GetInstance().GetModelPath(animationKey);
	// キーデータは共有し、切替時の同期インポートと全キーのコピーを避ける。
	std::shared_ptr<const AnimationClip> clip = ResourceManager::LoadAnimation(animationPath);
	if (!clip)
	{
		std::cerr << "Animation not found: " << animationKey << std::endl;
	}
	return clip;
}

/** @details
 * - 同じ GameObject の Renderer が有効でモデルがある場合だけ、ゲームの経過時間と再生倍率でクリップを進める
 * - 次の描画で姿勢を更新するよう依頼し、通過したイベントを通知する
 */
void Animator::UpdateRuntime()
{
	auto* skin = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!skin || !skin->IsEnabled() || !skin->GetMesh()) return;
	mBlender.Update(Time::GetDeltaTime(), mPlaybackSpeed, mPlaying, mLoop);
	skin->RequestSkinUpdate();
	DispatchAnimationEvents();
}

/** @details
 * - 通過したイベントがなければ、受け取り側を探さずに終了する
 * - 所有者からコンポーネントの更新順に受け取り側を集め、イベントごとにその順で通知する
 */
void Animator::DispatchAnimationEvents()
{
	const auto& firedEvents = mBlender.GetFiredEvents();
	if (firedEvents.empty()) return;

	// 受け取り側のポインタを保持すると、Componentが削除されたときに無効なポインタが残るため、発火したフレームごとに探し直す。
	std::vector<IAnimationEventReceiver*> receivers;
	for (Component* component : mOwner->SnapshotComponents())
	{
		if (auto* receiver = dynamic_cast<IAnimationEventReceiver*>(component))
		{
			receivers.push_back(receiver);
		}
	}

	for (const AnimationEventInfo& info : firedEvents)
	{
		for (IAnimationEventReceiver* receiver : receivers)
		{
			receiver->OnAnimationEvent(info);
		}
	}
}

/** @details
 * - 有効なモデルでInspectorのプレビューが再生中かを確認する
 * - 編集用の時間で進め、通過した音を試聴する
 */
void Animator::UpdateEditor(float deltaTime)
{
	auto* skin = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!skin || !skin->IsEnabled() || !skin->GetMesh() || !skin->IsPreviewPlaying()) return;
	mBlender.Update(deltaTime, mPlaybackSpeed, true, mLoop);
	skin->PreviewPlaybackEvents(mBlender.GetFiredEvents());
}

/** @details
 * - 再生設定を編集し、再生と停止が切り替わった場合は描画側に知らせる
 * - 選んだクリップへ Play 中は補間して切り替え、Edit・Pause 中はすぐに切り替える
 * - 各トラックのクリップ名・時刻・重み・速度を表示する
 */
void Animator::DebugComponent()
{
	const bool wasPlaying = mPlaying;
	Component::DebugComponent();
	if (wasPlaying != mPlaying) InvalidatePose(false);
	ImGui::DragFloat("プレビューのクロスフェード時間 (秒)", &mDebugCrossFadeSeconds, 0.01f, 0.0f, 2.0f, "%.2f 秒");
	std::string selectedAnimationKey = mAnimationKey;
	if (AssetSelectorGUI::Draw(
		"アニメーション",
		selectedAnimationKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		// Play中は補間の速さや見た目をその場で確かめられるよう、Inspectorからの切り替えにもクロスフェードを使う。
		// Edit・Pause中はUpdateRuntimeが呼ばれず補間が進まないため、即座に切り替えて選んだモーションを表示する。
		if (SceneManager::GetInstance().IsSimulationRunning())
		{
			BlendToAnimation(selectedAnimationKey, mDebugCrossFadeSeconds);
		}
		else
		{
			SetAnimation(selectedAnimationKey);
		}
	}

	// どのクリップがどの重みで混ざっているかを表示し、遷移時間の調整に使う。末尾が現在のクリップ。
	for (int trackIndex = 0; trackIndex < mBlender.GetTrackCount(); ++trackIndex)
	{
		const AnimationClip* clip = mBlender.GetTrackClip(trackIndex);
		ImGui::Text("%s  重み %.2f  時刻 %.2f  速度 x%.2f",
			clip ? clip->name.c_str() : "(初期姿勢)",
			mBlender.GetTrackWeight(trackIndex),
			mBlender.GetTrackTime(trackIndex),
			mBlender.GetTrackSpeed(trackIndex));
	}
}

/** @details
 * - 再生設定を登録プロパティから保存する
 * - シーンで選択したクリップの登録名を保存する
 */
nlohmann::json Animator::SaveComponent()
{
	auto data = Component::SaveComponent();
	data["AnimationPass"] = mAnimationKey;
	return data;
}

/** @details
 * - 登録プロパティから再生中・ループ・共通の速度を復元する
 * - 登録名があればそのクリップに切り替え、登録名がない場合も次の描画で姿勢を更新する
 */
void Animator::LoadComponent(const nlohmann::json& data)
{
	Component::LoadComponent(data);
	if (data.contains("AnimationPass")) SetAnimation(data.at("AnimationPass").get<std::string>());
	else InvalidatePose(true);
}
