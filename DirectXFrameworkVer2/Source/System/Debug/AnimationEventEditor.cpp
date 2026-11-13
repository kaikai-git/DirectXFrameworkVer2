#include "AnimationEventEditor.h"
#include "AnimationClip.h"
#include "AnimationEvent.h"
#include "SoundManager.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <numeric>
#include <vector>

namespace
{
	constexpr float TimelineHeight = 40.0f;		// タイムラインの高さ（ピクセル）
	constexpr float MarkerPickRadius = 6.0f;	// 印をつかめる左右の幅（ピクセル）。細い線でも押しやすいよう線より広く取る
	constexpr float MarkerSize = 5.0f;			// 印の上端に描くひし形の半径（ピクセル）
	constexpr ImU32 MarkerColor = IM_COL32(110, 190, 255, 255);
	constexpr ImU32 SelectedMarkerColor = IM_COL32(255, 200, 60, 255);
	constexpr ImU32 PlayheadColor = IM_COL32(255, 80, 80, 255);
	constexpr ImVec4 WarningColor = ImVec4(1.0f, 0.8f, 0.3f, 1.0f);

	/**
	 * @brief 時刻をクリップのフレーム番号へ直す
	 * @param time 時刻（秒）
	 * @param ticksPerSecond 1秒当たりのフレーム数
	 * @return 最も近いフレーム番号
	 */
	int ToFrame(float time, float ticksPerSecond)
	{
		return static_cast<int>(std::lround(time * ticksPerSecond));
	}

	/**
	 * @brief 文字列を入力欄で編集する
	 * @param label 入力欄の名前
	 * @param value 編集する文字列
	 * @return 変更された場合はtrue
	 */
	bool InputString(const char* label, std::string& value)
	{
		char buffer[128]{};
		strncpy_s(buffer, value.c_str(), _TRUNCATE);
		if (!ImGui::InputText(label, buffer, sizeof(buffer)))
		{
			return false;
		}
		value = buffer;
		return true;
	}

	/**
	 * @brief タイムライン上で指定位置に最も近いイベントの印を探す
	 * @param events イベント一覧
	 * @param mouseX 調べる横位置（スクリーン座標）
	 * @param timeToX 時刻を横位置へ変換する関数
	 * @return MarkerPickRadius以内で最も近いイベントの番号。無ければ-1
	 */
	template<typename TimeToX>
	int FindMarkerAt(const std::vector<AnimationEvent>& events, float mouseX, const TimeToX& timeToX)
	{
		int nearestIndex = -1;
		float nearestDistance = MarkerPickRadius;
		for (int eventIndex = 0; eventIndex < static_cast<int>(events.size()); ++eventIndex)
		{
			const float distance = std::fabs(timeToX(events[eventIndex].time) - mouseX);
			if (distance <= nearestDistance)
			{
				nearestIndex = eventIndex;
				nearestDistance = distance;
			}
		}
		return nearestIndex;
	}
}

/**
 * @brief タイムラインとイベントの一覧・詳細を表示する
 * @param clip 編集するクリップ
 * @param currentTime 現在の再生時刻（秒）
 * @param canPreviewPlay プレビュー再生の切り替えを表示するか。Play中はゲームが再生を進めるためfalseにする
 * @param requestedTime 利用者が指定した再生時刻（秒）の格納先
 * @return 利用者が再生時刻を指定した場合はtrue
 */
bool AnimationEventEditor::Draw(const AnimationClip& clip, float currentTime, bool canPreviewPlay, float& requestedTime)
{
	if (!clip.events)
	{
		ImGui::TextDisabled("This clip has no event file.");
		return false;
	}

	AnimationEventTable& table = *clip.events;
	// 選択はイベントの番号で覚えているため、別のクリップへ替わると別のイベントを指してしまう。替わったら解除する。
	if (mEditingTable != &table)
	{
		mEditingTable = &table;
		mSelectedIndex = -1;
		mDraggingIndex = -1;
		mStatusMessage.clear();
	}
	// 同じクリップを表示している別のInspectorでの削除や読み直しで件数が減った場合も、範囲外を参照しないようにする。
	const int eventCount = static_cast<int>(table.GetEvents().size());
	if (mSelectedIndex >= eventCount) mSelectedIndex = -1;
	if (mDraggingIndex >= eventCount) mDraggingIndex = -1;

	const float duration = static_cast<float>(clip.GetDurationSeconds());
	const float ticksPerSecond = static_cast<float>(clip.ticksPerSecond);
	bool hasRequestedTime = false;

	ImGui::Text("%s  %.3f / %.3f s  (frame %d / %d)",
		clip.name.c_str(), currentTime, duration, ToFrame(currentTime, ticksPerSecond), ToFrame(duration, ticksPerSecond));

	if (canPreviewPlay)
	{
		if (ImGui::Button(mIsPreviewPlaying ? "Pause Preview" : "Play Preview"))
		{
			mIsPreviewPlaying = !mIsPreviewPlaying;
		}
	}
	else
	{
		// Play中はゲームが再生を進めるため、Editへ戻ったときに勝手に再生が始まらないようプレビューを止めておく。
		mIsPreviewPlaying = false;
	}

	hasRequestedTime |= DrawTimeline(table, duration, ticksPerSecond, currentTime, requestedTime);

	if (ImGui::Button("Add Event"))
	{
		// 置きたい瞬間の姿勢を見ながら追加できるよう、現在の再生位置に置く。最も使うSEの再生を既定にする。
		AnimationEvent animationEvent;
		animationEvent.time = std::clamp(currentTime, 0.0f, duration);
		animationEvent.name = PlaySEEventName;
		table.GetEvents().push_back(animationEvent);
		table.MarkDirty();
		mSelectedIndex = static_cast<int>(table.GetEvents().size()) - 1;
	}
	ImGui::SameLine();
	ImGui::BeginDisabled(!table.IsDirty());
	if (ImGui::Button("Save"))
	{
		mStatusMessage = table.Save() ? "Saved." : "Failed to save. See the console.";
	}
	ImGui::SameLine();
	if (ImGui::Button("Revert"))
	{
		const bool hasLoaded = table.Load();
		mSelectedIndex = -1;
		mDraggingIndex = -1;
		mStatusMessage = hasLoaded ? "Reverted to the saved file." : "No saved file. Events were cleared.";
	}
	ImGui::EndDisabled();

	// 編集は同じクリップを使う全キャラクターへすぐ反映されるが、保存しないと終了時に失われるため、未保存であることを目立たせる。
	ImGui::TextDisabled("%s", table.GetFilePath().c_str());
	if (table.IsDirty())
	{
		ImGui::SameLine();
		ImGui::TextColored(WarningColor, "(unsaved)");
	}
	if (!mStatusMessage.empty())
	{
		ImGui::TextUnformatted(mStatusMessage.c_str());
	}

	hasRequestedTime |= DrawEventList(table, ticksPerSecond, requestedTime);
	if (mSelectedIndex >= 0)
	{
		hasRequestedTime |= DrawSelectedEvent(table, duration, ticksPerSecond, requestedTime);
	}
	return hasRequestedTime;
}

bool AnimationEventEditor::DrawTimeline(AnimationEventTable& table, float duration, float ticksPerSecond, float currentTime, float& requestedTime)
{
	const float width = (std::max)(ImGui::GetContentRegionAvail().x, 1.0f);
	const ImVec2 origin = ImGui::GetCursorScreenPos();
	const ImVec2 corner(origin.x + width, origin.y + TimelineHeight);
	ImGui::InvisibleButton("##AnimationEventTimeline", ImVec2(width, TimelineHeight));
	const bool isHovered = ImGui::IsItemHovered();
	const bool isActive = ImGui::IsItemActive();

	// 時刻とタイムライン上の横位置を相互に変換する。長さ0のクリップでは割り算ができないため、すべて左端に置く。
	const auto timeToX = [&](float time)
		{
			return origin.x + (duration > 0.0f ? time / duration : 0.0f) * width;
		};
	const auto xToTime = [&](float x)
		{
			return duration > 0.0f ? std::clamp((x - origin.x) / width, 0.0f, 1.0f) * duration : 0.0f;
		};

	std::vector<AnimationEvent>& events = table.GetEvents();
	const float mouseX = ImGui::GetIO().MousePos.x;
	bool hasRequestedTime = false;

	if (ImGui::IsItemActivated())
	{
		// 押した位置の近くに印があればそのイベントをつかみ、無ければ再生位置を動かす操作として扱う。
		mDraggingIndex = FindMarkerAt(events, mouseX, timeToX);
		if (mDraggingIndex >= 0)
		{
			mSelectedIndex = mDraggingIndex;
			mDragTimeOffset = events[mDraggingIndex].time - xToTime(mouseX);
		}
	}

	if (!isActive)
	{
		mDraggingIndex = -1;
	}
	else if (mDraggingIndex >= 0)
	{
		// 押しただけでは時刻を変えず、実際にドラッグしたときだけ動かす。
		// 動かした時刻はフレームの位置へ合わせ、キーのある姿勢とイベントの時刻をそろえやすくする。
		if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
		{
			float time = std::clamp(xToTime(mouseX) + mDragTimeOffset, 0.0f, duration);
			if (ticksPerSecond > 0.0f)
			{
				time = std::clamp(static_cast<float>(ToFrame(time, ticksPerSecond)) / ticksPerSecond, 0.0f, duration);
			}
			if (events[mDraggingIndex].time != time)
			{
				events[mDraggingIndex].time = time;
				table.MarkDirty();
			}
		}
	}
	else
	{
		requestedTime = xToTime(mouseX);
		hasRequestedTime = true;
	}

	ImDrawList* drawList = ImGui::GetWindowDrawList();
	drawList->AddRectFilled(origin, corner, ImGui::GetColorU32(ImGuiCol_FrameBg));

	// 1秒ごとに目盛りを描き、イベントのおおよその時刻を読み取れるようにする。
	const ImU32 tickColor = ImGui::GetColorU32(ImGuiCol_TextDisabled);
	for (int second = 0; static_cast<float>(second) <= duration; ++second)
	{
		const float x = timeToX(static_cast<float>(second));
		drawList->AddLine(ImVec2(x, corner.y - 8.0f), ImVec2(x, corner.y), tickColor);
	}

	for (int eventIndex = 0; eventIndex < static_cast<int>(events.size()); ++eventIndex)
	{
		const float x = timeToX(events[eventIndex].time);
		const ImU32 color = eventIndex == mSelectedIndex ? SelectedMarkerColor : MarkerColor;
		const float top = origin.y + MarkerSize;
		drawList->AddLine(ImVec2(x, top), ImVec2(x, corner.y), color, 2.0f);
		drawList->AddQuadFilled(
			ImVec2(x, top - MarkerSize), ImVec2(x + MarkerSize, top),
			ImVec2(x, top + MarkerSize), ImVec2(x - MarkerSize, top), color);
	}

	// 再生位置を動かしている間は、このフレームで指定した位置へ線を描き、姿勢の更新を待たずに位置が分かるようにする。
	const float playheadX = timeToX(hasRequestedTime ? requestedTime : currentTime);
	drawList->AddLine(ImVec2(playheadX, origin.y), ImVec2(playheadX, corner.y), PlayheadColor, 2.0f);

	if (isHovered && !isActive)
	{
		const int hoveredIndex = FindMarkerAt(events, mouseX, timeToX);
		if (hoveredIndex >= 0)
		{
			const AnimationEvent& hovered = events[hoveredIndex];
			ImGui::SetTooltip("%s %s\n%.3f s", hovered.name.c_str(), hovered.stringParameter.c_str(), hovered.time);
		}
	}
	return hasRequestedTime;
}

bool AnimationEventEditor::DrawEventList(const AnimationEventTable& table, float ticksPerSecond, float& requestedTime)
{
	const std::vector<AnimationEvent>& events = table.GetEvents();
	if (events.empty())
	{
		ImGui::TextDisabled("No events. Move the playhead and press Add Event.");
		return false;
	}

	// 保存されている並びを変えると選択中の番号がずれるため、表示のときだけ時刻順に並べた番号の列を作る。
	std::vector<int> order(events.size());
	std::iota(order.begin(), order.end(), 0);
	std::stable_sort(order.begin(), order.end(),
		[&events](int left, int right) { return events[left].time < events[right].time; });

	bool hasRequestedTime = false;
	for (const int eventIndex : order)
	{
		const AnimationEvent& animationEvent = events[eventIndex];
		ImGui::PushID(eventIndex);
		char label[192];
		sprintf_s(label, "%7.3f s  f%-5d %s  %s",
			animationEvent.time, ToFrame(animationEvent.time, ticksPerSecond),
			animationEvent.name.c_str(), animationEvent.stringParameter.c_str());
		if (ImGui::Selectable(label, eventIndex == mSelectedIndex))
		{
			// 選んだイベントの瞬間の姿勢を確かめられるよう、再生位置もそのイベントへ移す。
			mSelectedIndex = eventIndex;
			requestedTime = animationEvent.time;
			hasRequestedTime = true;
		}
		ImGui::PopID();
	}
	return hasRequestedTime;
}

bool AnimationEventEditor::DrawSelectedEvent(AnimationEventTable& table, float duration, float ticksPerSecond, float& requestedTime)
{
	std::vector<AnimationEvent>& events = table.GetEvents();
	AnimationEvent& animationEvent = events[mSelectedIndex];
	bool hasChanged = false;
	bool hasRequestedTime = false;

	ImGui::SeparatorText("Selected Event");
	ImGui::PushID(mSelectedIndex);

	hasChanged |= ImGui::DragFloat("Time", &animationEvent.time, 0.001f, 0.0f, duration, "%.4f s");
	if (ticksPerSecond > 0.0f)
	{
		// キーはフレーム単位で打たれているため、DCCツールで確認したフレーム番号をそのまま入力できるようにする。
		int frame = ToFrame(animationEvent.time, ticksPerSecond);
		if (ImGui::InputInt("Frame", &frame))
		{
			animationEvent.time = static_cast<float>(frame) / ticksPerSecond;
			hasChanged = true;
		}
	}
	// 直接入力ではドラッグの範囲制限が効かず、別のクリップ用に作ったJSONでは長さを超えることもあるため、クリップの中へ収める。
	const float clampedTime = std::clamp(animationEvent.time, 0.0f, duration);
	if (clampedTime != animationEvent.time)
	{
		animationEvent.time = clampedTime;
		hasChanged = true;
	}

	hasChanged |= InputString("Name", animationEvent.name);
	// 受け取り側が名前で処理を選ぶため、よく使う名前はボタンで入れて綴りの誤りを防ぐ。
	for (const char* presetName : { PlaySEEventName, FootstepEventName })
	{
		ImGui::SameLine();
		if (ImGui::SmallButton(presetName))
		{
			animationEvent.name = presetName;
			hasChanged = true;
		}
	}

	if (animationEvent.name == PlaySEEventName)
	{
		// SEは名前で保存するため、一覧から選ばせて綴りの誤りで鳴らない状態を防ぐ。
		const SELabel currentLabel = FindSELabel(animationEvent.stringParameter);
		const char* preview = currentLabel != SELabel::Max ? GetLabelName(currentLabel)
			: animationEvent.stringParameter.empty() ? "(none)" : animationEvent.stringParameter.c_str();
		if (ImGui::BeginCombo("SE", preview))
		{
			for (int labelIndex = 0; labelIndex < static_cast<int>(SELabel::Max); ++labelIndex)
			{
				const SELabel label = static_cast<SELabel>(labelIndex);
				if (ImGui::Selectable(GetLabelName(label), label == currentLabel))
				{
					animationEvent.stringParameter = GetLabelName(label);
					hasChanged = true;
				}
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("Test"))
		{
			SoundManager::GetInstance().PlaySE(FindSELabel(animationEvent.stringParameter));
		}
		if (FindSELabel(animationEvent.stringParameter) == SELabel::Max)
		{
			ImGui::TextColored(WarningColor, "Select an SE. Unknown names are not played.");
		}
	}
	else
	{
		hasChanged |= InputString("String", animationEvent.stringParameter);
		hasChanged |= ImGui::DragFloat("Float", &animationEvent.floatParameter, 0.01f);
		hasChanged |= ImGui::InputInt("Int", &animationEvent.intParameter);
	}

	hasChanged |= ImGui::Checkbox("Always Fire", &animationEvent.alwaysFire);
	ImGui::SetItemTooltip("Fire even while this clip is not the heaviest one in a cross fade.");

	if (ImGui::Button("Go To"))
	{
		requestedTime = animationEvent.time;
		hasRequestedTime = true;
	}
	ImGui::SameLine();
	const bool shouldDelete = ImGui::Button("Delete");
	ImGui::PopID();

	// 削除すると参照が無効になるため、このイベントの編集をすべて終えてから最後に消す。
	if (shouldDelete)
	{
		events.erase(events.begin() + mSelectedIndex);
		mSelectedIndex = -1;
		hasChanged = true;
	}
	if (hasChanged)
	{
		table.MarkDirty();
	}
	return hasRequestedTime;
}
