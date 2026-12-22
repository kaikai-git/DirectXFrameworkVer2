#include "CameraAnimationEditor.h"
#include "CameraAnimation.h"
#include "Animation/Animator.h"
#include "Debugger.h"
#include "Renderer.h"
#include "Transform.h"
#include "SceneManager.h"
#include "WindowManager.h"
#include <imgui.h>
#include <imgui_internal.h>
#include "ImGuizmo.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

/**
 * @details
 * - GameViewを取得し、別のカメラを編集中ならそのタイムラインを閉じる
 * - クリップを読み込み、GameViewの視点変更とタイムラインの表示をImGuiに登録する
 */
void CameraAnimationEditor::Open()
{
	if (sOpenEditor == this) return;

	// 分離したタイムラインにフォーカスが移っても、プレビュー先はメインウィンドウに固定する。
	// WindowManagerはウィンドウ作成時に自身をGWLP_USERDATAへ登録している。
	const HWND handle = static_cast<HWND>(ImGui::GetMainViewport()->PlatformHandleRaw);
	mGameView = reinterpret_cast<WindowManager*>(GetWindowLongPtr(handle, GWLP_USERDATA));
	if (!mGameView) return;

	if (sOpenEditor) sOpenEditor->Close();
	sOpenEditor = this;
	mClip = Animator::LoadAnimationClip(mAnimation.GetClipKey());

	// Inspectorは選択中しか更新されないため、タイムラインはImGuiのフレームに合わせて表示する。
	mContext = ImGui::GetCurrentContext();
	ImGuiContextHook hook;
	hook.UserData = this;
	hook.Type = ImGuiContextHookType_NewFramePost;
	hook.Callback = [](ImGuiContext*, ImGuiContextHook* entry)
	{
		static_cast<CameraAnimationEditor*>(entry->UserData)->ApplyCameraPreview();
	};
	mBeginHook = ImGui::AddContextHook(mContext, &hook);

	hook.Type = ImGuiContextHookType_EndFramePre;
	hook.Callback = [](ImGuiContext*, ImGuiContextHook* entry)
	{
		// ドッキング先のパネルより先にタイムラインを描くと、ImGuiがドッキングを解除する。
		CameraAnimationEditor* editor = static_cast<CameraAnimationEditor*>(entry->UserData);
		if (editor->mPreview) ImGuizmo::Enable(true);
		editor->Draw();
	};
	mEndHook = ImGui::AddContextHook(mContext, &hook);
}

/**
 * @details
 * - カメラが削除された場合もプレビューと効果音を解除する
 * - 次のフレームからこのタイムラインが呼ばれないようにする
 */
void CameraAnimationEditor::Close()
{
	if (sOpenEditor != this) return;
	if (mPreview) ImGuizmo::Enable(true);
	StopPreview();
	if (ImGui::GetCurrentContext() == mContext)
	{
		ImGui::RemoveContextHook(mContext, mBeginHook);
		ImGui::RemoveContextHook(mContext, mEndHook);
	}
	mClip.reset();
	sOpenEditor = nullptr;
}

void CameraAnimationEditor::StopPreview()
{
	if (mPlaying) mAnimation.StopSounds();
	mPlaying = false;
	mPreview = false;
	mBlackout = false;
}

/**
 * @details
 * - 指定された位置で再生と暗転を解除する
 * - 同時刻のキーがあれば正確な時刻に合わせて選択する
 */
void CameraAnimationEditor::Seek(const CameraAnimation& animation, float seconds)
{
	if (!std::isfinite(seconds)) return;
	if (mPlaying) animation.StopSounds();
	mPlaying = false;
	mBlackout = false;
	mTime = (std::max)(0.0f, seconds);
	mSelection = animation.FindKey(mTime);
	if (mSelection) mTime = animation.GetKeys()[*mSelection].time;
}

/**
 * @details
 * - Inspectorで敵やAnimatorを付け替えられるため、現在の参照先を調べる
 * - 敵が有効でスケルトンがあれば、そのAnimatorを返す
 */
Animator* CameraAnimationEditor::GetPreviewAnimator() const
{
	GameObject* enemy = mAnimation.GetEnemy();
	if (!enemy || !enemy->IsActive() || enemy->IsDestroyed()) return nullptr;
	Animator* animator = enemy->GetComponent<Animator>();
	if (!animator || !animator->IsEnabled() || !animator->HasSkeleton()) return nullptr;
	return animator;
}

/**
 * @details
 * - 編集画面でプレビューが有効なときだけ、対象の敵とカメラを確認する
 * - 再生中は時刻を進め、ジャンプスケアの効果音と暗転のタイミングを判定する
 * - 描画前にAnimatorがポーズを確定できるように、クリップと時刻を渡す
 */
void CameraAnimationEditor::Update(float deltaTime)
{
	if (!mPreview || !SceneManager::GetInstance().IsEditMode() || !Debugger::GetInstance().IsVisible()) return;

	CameraComponent* camera = mGameView->GetActiveCamera();
	Animator* animator = GetPreviewAnimator();
	if (!camera || camera->HasViewOverride() || !animator || !mClip) return;

	if (mPlaying)
	{
		const float previousTime = mTime;
		mTime = (std::min)(mAnimation.GetDuration(), mTime + deltaTime);
		// キーの移動や手動シークでは効果音を鳴らさない。
		mAnimation.PlaySounds(previousTime, mTime);
		if (mTime >= mAnimation.GetDuration())
		{
			mPlaying = false;
			mBlackout = true;
		}
	}
	animator->PreviewPose(mClip, mTime);
}

/**
 * @details
 * - 編集を終えた場合やカメラが無効な場合はタイムラインを閉じる
 * - 敵視点が無効ならGameViewだけにタイムラインの視点と暗転を反映する
 */
void CameraAnimationEditor::ApplyCameraPreview()
{
	if (!SceneManager::GetInstance().IsEditMode() || !mAnimation.IsEnabled() || !mAnimation.GetOwner()->IsActive())
	{
		Close();
		return;
	}

	CameraComponent* camera = mGameView->GetActiveCamera();
	if (!mPreview || !camera || camera->HasViewOverride() || !GetPreviewAnimator()) return;

	// シーンカメラと異なる構図での誤操作を防ぐ。GameViewの描画後にギズモを戻す。
	ImGuizmo::Enable(false);
	DirectX::SimpleMath::Matrix view = mAnimation.GetView(*mAnimation.GetEnemy()->GetTransform(), mTime);
	mGameView->GetRenderer().SetViewMatrix(&view);
	if (mBlackout)
	{
		// 操作パネルを残して背景だけ隠す。手動シーク時は最後の構図も確認できる。
		ImGuiViewport* viewport = ImGui::GetMainViewport();
		ImGui::GetBackgroundDrawList(viewport)->AddRectFilled(viewport->Pos,
			{ viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y }, IM_COL32_BLACK);
	}
}

/**
 * @details
 * - タイムラインを閉じた場合や折りたたんだ場合はプレビューを止める
 * - 対象の敵とクリップを確認し、再生操作とキーの編集を次の描画に反映する
 */
void CameraAnimationEditor::Draw()
{
	CameraAnimation& animation = mAnimation;
	bool open = true;
	ImGui::SetNextWindowSize({ 580, 367 }, ImGuiCond_FirstUseEver);
	if (!ImGui::Begin("ジャンプスケアのカメラアニメーション", &open) || !open)
	{
		ImGui::End();
		if (open) StopPreview();
		else Close();
		return;
	}
	if (mTimelineEnd == 0.0f)
	{
		Seek(animation, 0.0f);
		mTimelineEnd = (std::max)(animation.GetDuration(), 0.1f);
	}
	if (mSelection && *mSelection >= animation.GetKeys().size()) Seek(animation, mTime);

	CameraComponent* camera = mGameView->GetActiveCamera();
	const bool overridden = camera && camera->HasViewOverride();
	Animator* animator = GetPreviewAnimator();
	if (!animator) ImGui::TextDisabled("InspectorでモデルとAnimatorを持つ敵を指定してください");
	else if (overridden) ImGui::TextDisabled("GameViewの敵視点を解除してください");
	else if (!mClip) ImGui::TextDisabled("クリップを読み込めません  %s", animation.GetClipKey());
	else ImGui::TextDisabled("%s   /   %s", animator->GetOwner()->GetName().c_str(), animation.GetClipKey());

	const bool available = camera && animator && !overridden && mClip;
	ImGui::BeginDisabled(!available);
	ImGui::Checkbox("プレビュー", &mPreview);
	if (!available || !mPreview) StopPreview();
	ImGui::SameLine();
	if (ImGui::Button(mPlaying ? "一時停止" : "再生"))
	{
		if (mTime >= animation.GetDuration()) mTime = 0.0f;
		animation.StopSounds();
		mPlaying = !mPlaying;
		mPreview = true;
		mBlackout = false;
		mSelection.reset();
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	if (ImGui::Button("停止")) Seek(animation, 0.0f);
	ImGui::SameLine();
	ImGui::Text("終了 %.3f 秒", animation.GetDuration());
	DrawTrack(animation);
	DrawKeyControls(animation);
	ImGui::Separator();
	ImGui::TextWrapped("敵の足元が原点。+Y は上、+Z は敵の正面。角度はピッチ・ヨー・ロールの順。");
	ImGui::TextDisabled("ひし形をドラッグで移動   /   Ctrl+S でシーン保存");
	ImGui::End();

	// プレビュー中にGameViewをクリックしても、シーンカメラの位置から選択を行わない。
	if (mPreview) ImGui::SetNextFrameWantCaptureMouse(true);
}

/**
 * @details
 * - 再生位置の数値入力と表示範囲の変更を反映する
 * - ひし形のドラッグでキーを移動し、空白のドラッグで再生位置を変更する
 * - 同じ表示範囲を使って秒数、再生位置、キーの順に描画する
 */
void CameraAnimationEditor::DrawTrack(CameraAnimation& animation)
{
	const std::vector<CameraKeyframe>& keys = animation.GetKeys();
	ImGui::SetNextItemWidth(150);
	float time = mTime;
	if (ImGui::InputFloat("再生位置 (秒)", &time, 0.01f, 0.1f, "%.3f")) Seek(animation, time);
	ImGui::SameLine();
	if (ImGui::Button("全体表示")) mTimelineEnd = 0.0f;
	// 最後のキーより後に数値入力して演出を延長できるよう、入力位置まで表示範囲を広げる。
	mTimelineEnd = (std::max)({ 0.1f, mTimelineEnd, animation.GetDuration(), mTime });
	const ImVec2 origin = ImGui::GetCursorScreenPos();
	const float width = (std::max)(100.0f, ImGui::GetContentRegionAvail().x);
	const float left = origin.x + 12;
	const float span = width - 24;
	const float row = origin.y + 42;
	ImGui::InvisibleButton("##CameraTrack", { width, 60 });
	const ImVec2 mouse = ImGui::GetIO().MousePos;
	if (ImGui::IsItemClicked())
	{
		mDraggingKey = false;
		// 近くに複数のキーがあるときは最も近いキーを選ぶ。上段の目盛りでは常にスクラブできる。
		float nearest = 9;
		if (std::abs(mouse.y - row) <= 10)
		{
			for (size_t i = 0; i < keys.size(); ++i)
			{
				const float distance = std::abs(mouse.x - (left + keys[i].time / mTimelineEnd * span));
				if (distance < nearest)
				{
					nearest = distance;
					Seek(animation, keys[i].time);
					mDraggingKey = true;
				}
			}
		}
	}
	if (ImGui::IsItemActive())
	{
		// タイムラインを越えてドラッグしても範囲外にキーが移動しないようにする。
		const float seconds = std::clamp((mouse.x - left) / span, 0.0f, 1.0f) * mTimelineEnd;
		if (!mDraggingKey) Seek(animation, seconds);
		else if (mSelection && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
		{
			CameraKeyframe key = keys[*mSelection];
			key.time = seconds;
			if (animation.SetKey(key, mSelection)) Seek(animation, seconds);
		}
	}

	ImDrawList* draw = ImGui::GetWindowDrawList();
	draw->AddRectFilled(origin, { origin.x + width, origin.y + 60 }, ImGui::GetColorU32(ImGuiCol_FrameBg), 4);
	// ウィンドウ幅に合わせて目盛りを間引き、左右端のラベルも領域内に収める。
	const int divisions = (std::max)(1, static_cast<int>(span / 75));
	for (int i = 0; i <= divisions; ++i)
	{
		const float ratio = static_cast<float>(i) / divisions;
		const float x = left + ratio * span;
		char label[32];
		std::snprintf(label, sizeof(label), "%.2f", mTimelineEnd * ratio);
		const float labelX = (std::min)(x, origin.x + width - ImGui::CalcTextSize(label).x - 4);
		draw->AddText({ labelX, origin.y + 3 }, ImGui::GetColorU32(ImGuiCol_TextDisabled), label);
		draw->AddLine({ x, origin.y + 24 }, { x, origin.y + 56 }, ImGui::GetColorU32(ImGuiCol_Border));
	}
	const float cursor = left + mTime / mTimelineEnd * span;
	draw->AddLine({ cursor, origin.y }, { cursor, origin.y + 60 }, IM_COL32(255, 108, 85, 255), 2);
	for (size_t i = 0; i < keys.size(); ++i)
	{
		const float x = left + keys[i].time / mTimelineEnd * span;
		ImU32 color = IM_COL32(129, 203, 255, 255);
		if (mSelection == i) color = IM_COL32(255, 206, 92, 255);
		draw->AddQuadFilled({ x, row - 7 }, { x + 7, row }, { x, row + 7 }, { x - 7, row }, color);
	}
}

/**
 * @details
 * - 一覧から既存キーを選ぶか、現在の補間結果を新しいキーとして追加する
 * - 選択したキーを削除するか、時刻と構図の編集結果を反映する
 */
void CameraAnimationEditor::DrawKeyControls(CameraAnimation& animation)
{
	const std::vector<CameraKeyframe>& keys = animation.GetKeys();
	char label[48] = "キー選択";
	if (mSelection) std::snprintf(label, sizeof(label), "%.3f 秒", keys[*mSelection].time);
	ImGui::SetNextItemWidth(150);
	if (ImGui::BeginCombo("##CameraKeys", label))
	{
		for (size_t i = 0; i < keys.size(); ++i)
		{
			std::snprintf(label, sizeof(label), "%.3f 秒", keys[i].time);
			if (ImGui::Selectable(label, mSelection == i)) Seek(animation, keys[i].time);
		}
		ImGui::EndCombo();
	}
	ImGui::SameLine();
	if (ImGui::Button("キー追加"))
	{
		// 同じ時刻で追加した場合は既存の構図を維持して選択だけを行う。
		if (!animation.FindKey(mTime)) animation.SetKey(animation.Evaluate(mTime));
		Seek(animation, mTime);
	}
	ImGui::SameLine();
	ImGui::BeginDisabled(!mSelection || keys.size() <= 1);
	if (ImGui::Button("キー削除") && mSelection)
	{
		animation.RemoveKey(*mSelection);
		Seek(animation, mTime);
	}
	ImGui::EndDisabled();
	if (!mSelection) return;

	CameraKeyframe key = keys[*mSelection];
	bool changed = ImGui::DragFloat("キー時刻 (秒)", &key.time, 0.005f, 0, 0, "%.3f");
	changed |= ImGui::DragFloat3("位置 XYZ", &key.position.x, 0.05f);
	changed |= ImGui::DragFloat3("角度 XYZ (度)", &key.rotation.x, 0.25f);
	if (changed)
	{
		if (animation.SetKey(key, mSelection)) Seek(animation, key.time);
		else ImGui::TextDisabled("0秒以上で、ほかのキーと重ならない時刻を指定してください");
	}
}
