#include "Animator.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "ResourceManager.h"
#include "SceneManager.h"
#include "SkeletalMeshRenderer.h"
#include "System/GameLoop/GameTime.h"
#include "imgui.h"
#include <iostream>

/** @brief AIが判断する前に再生を進め、保存と編集に同じ再生設定を使う
 * @param owner 再生するモデルの所有者
 */
Animator::Animator(GameObject* owner) : Component(owner, 0)
{
	RegisterBoolProperty("Playing", "再生中", mPlaying);
	RegisterBoolProperty("Loop", "ループ再生", mLoop);
	RegisterFloatProperty("PlaybackSpeed", "再生速度", mPlaybackSpeed, 0.05f, 0.0f, 5.0f);
}

/** @brief シークや再生の切り替え前後の骨を一続きの振りとして扱わないようにする
 * @param updateSkin クリップや時刻が変わり、停止中でも姿勢の更新が必要か
 */
void Animator::InvalidatePose(bool updateSkin)
{
	if (auto* skin = mOwner->GetComponent<SkeletalMeshRenderer>()) skin->InvalidateAnimationPose(updateSkin);
}

/** @brief 選んだクリップを先頭から再生する
 * @details
 * - 登録名に対応するクリップへ即座に切り替える
 * - 切り替え前の姿勢との連続性を切る
 * @param key クリップの登録名
 * @param speed クリップ固有の再生倍率
 */
void Animator::SetAnimation(const std::string& key, float speed)
{
	mAnimationKey = key;
	mBlender.Play(LoadAnimationClip(key), speed);
	InvalidatePose(true);
}

/** @brief 現在の姿勢から新しいクリップへ滑らかにつなぐ
 * @details
 * - 選んだクリップへの補間を開始する
 * - 攻撃判定が前のクリップの刃と結ばれないようにする
 * @param key 切り替え先の登録名
 * @param duration 補間秒数
 * @param speed 切り替え先の再生倍率
 */
void Animator::BlendToAnimation(const std::string& key, float duration, float speed)
{
	mAnimationKey = key;
	mBlender.CrossFade(LoadAnimationClip(key), duration, speed);
	InvalidatePose(true);
}

/** @brief イベントを通過させずに再生位置を変更し、飛び越した姿勢を鉈の判定から外す
 * @details
 * - 指定された進行率に再生位置を合わせる
 * - 飛ばした区間との連続性を切り、次の描画で姿勢を更新する
 * @param phase クリップの先頭を0、終端を1とする進行率
 */
void Animator::SetAnimationPhase(float phase)
{
	mBlender.SetNormalizedTime(phase);
	InvalidatePose(true);
}

/** @brief 再生状態が変わったときだけ武器の履歴を区切る
 * @details
 * - 同じ状態への要求なら今の振りを継続する
 * - 停止・再開時は描画済みの姿勢を保ったまま履歴を区切る
 * @param playing 通常更新で再生位置を進めるか
 */
void Animator::SetPlaying(bool playing)
{
	if (mPlaying == playing) return;
	mPlaying = playing;
	InvalidatePose(false);
}

/** @brief 同じ登録名のキーデータを各キャラクターで共有する
 * @details
 * - 登録名をファイルのパスへ解決し、共有クリップを取得する
 * - 読み込みに失敗した登録名を報告する
 * @param animationKey クリップの登録名
 * @return 読み込んだクリップ。読み込めない場合は空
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
 * - モデルを描画できる場合だけ、所有者の時間倍率で再生を進める
 * - この更新で通過したイベントを描画側へ渡し、AIの通常更新前に通知する
 */
void Animator::UpdateRuntime()
{
	auto* skin = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!skin || !skin->IsEnabled() || !skin->GetMesh()) return;
	mBlender.Update(Time::GetDeltaTime(), mPlaybackSpeed, mPlaying, mLoop);
	skin->ApplyPlaybackEvents(mBlender.GetFiredEvents());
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
 * - 再生設定の編集を反映し、停止と再開の境目を姿勢へ伝える
 * - クリップの選択と、クロスフェード中の時刻と重みを表示する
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
 * - クリップと再生設定をこのコンポーネント内で復元する
 * - 次の描画に復元した設定を反映する
 */
void Animator::LoadComponent(const nlohmann::json& data)
{
	Component::LoadComponent(data);
	if (data.contains("AnimationPass")) SetAnimation(data.at("AnimationPass").get<std::string>());
	else InvalidatePose(true);
}
