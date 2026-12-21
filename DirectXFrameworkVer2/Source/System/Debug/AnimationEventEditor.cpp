#include "AnimationEventEditor.h"
#include "AnimationClip.h"
#include "AnimationEvent.h"
#include "SoundManager.h"
#include "SoundLabelGUI.h"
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
	constexpr float RangeHeight = 10.0f;	// 上段を区間のシーク専用にし、同じ時刻の点を下段でつかめるようにする
	constexpr float MarkerPickRadius = 6.0f;	// 印をつかめる左右の幅（ピクセル）。細い線でも押しやすいよう線より広く取る
	constexpr float MarkerSize = 5.0f;			// 印の上端に描くひし形の半径（ピクセル）
	constexpr ImU32 MarkerColor = IM_COL32(110, 190, 255, 255);
	constexpr ImU32 SelectedMarkerColor = IM_COL32(255, 200, 60, 255);
	constexpr ImU32 PlayheadColor = IM_COL32(255, 80, 80, 255);
	constexpr ImVec4 WarningColor = ImVec4(1.0f, 0.8f, 0.3f, 1.0f);


	/**
	 * @brief このイベントに「開始フレーム」と「終了フレーム」の両方を表示するかを決める
	 */
	bool IsIntervalRow(const AnimationEvent& event)
	{
		//イベントの長さ duration が 0 秒よりながいか名前が "Hitbox"なら
		return event.IsRange() || event.name == HitboxEventName;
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
			// 区間のrイベントのの開始位置は点のドラッグ対象から外
			if (IsIntervalRow(events[eventIndex])) continue;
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

int AnimationEventEditor::SecondsToTick(float seconds, const AnimationClip& clip)
{
	return static_cast<int>(std::lround(seconds * clip.ticksPerSecond));
}

float AnimationEventEditor::TickToSeconds(int tick, const AnimationClip& clip)
{
	if (clip.ticksPerSecond <= 0.0) return 0.0f;
	return static_cast<float>(tick / clip.ticksPerSecond);
}

/**
 * @brief タイムラインとイベントの一覧・詳細を表示する
 * @param clip 編集するクリップ
 * @param currentTime 現在の再生時刻（秒）
 * @param canPreviewPlay プレビュー再生の切り替えを表示するか。Play中はゲームが再生を進めるためfalseにする
 * @param requestedTime ユーザーが指定した再生時刻（秒）の格納先
 * @return ユーザーが再生時刻を指定した場合はtrue
 */
bool AnimationEventEditor::Draw(const AnimationClip& clip, float currentTime, bool canPreviewPlay, float& requestedTime)
{
	if (!clip.events)
	{
		ImGui::TextDisabled("このクリップにはイベントファイルがありません。");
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
	bool hasRequestedTime = false;

	ImGui::Text("%s  %.3f / %.3f 秒  (フレーム %d / %d)",
		clip.name.c_str(), currentTime, duration, SecondsToTick(currentTime, clip), SecondsToTick(duration, clip));

	if (canPreviewPlay)
	{
		if (ImGui::Button(mIsPreviewPlaying ? "プレビューを一時停止" : "プレビューを再生"))
		{
			mIsPreviewPlaying = !mIsPreviewPlaying;
		}
	}
	else
	{
		// Play中はゲームが再生を進めるため、Editへ戻ったときに勝手に再生が始まらないようプレビューを止めておく。
		mIsPreviewPlaying = false;
	}

	hasRequestedTime |= DrawTimeline(table, clip, currentTime, requestedTime);

	if (ImGui::Button("イベントを追加"))
	{
		// 置きたい瞬間のポーズを見ながら追加できるよう、現在の再生位置に置く。最も使うSEの再生を既定にする。
		AnimationEvent animationEvent;
		animationEvent.time = std::clamp(currentTime, 0.0f, duration);
		animationEvent.name = PlaySEEventName;
		table.GetEvents().push_back(animationEvent);
		table.MarkDirty();
		mSelectedIndex = static_cast<int>(table.GetEvents().size()) - 1;
	}
	ImGui::SameLine();
	ImGui::BeginDisabled(!table.IsDirty());
	if (ImGui::Button("保存"))
	{
		mStatusMessage = table.Save() ? "保存しました。" : "保存に失敗しました。コンソールを確認してください。";
	}
	ImGui::SameLine();
	if (ImGui::Button("元に戻す"))
	{
		const bool hasLoaded = table.Load();
		mSelectedIndex = -1;
		mDraggingIndex = -1;
		mStatusMessage = hasLoaded ? "保存ファイルの内容に戻しました。" : "保存ファイルが無いため、イベントを空にしました。";
	}
	ImGui::EndDisabled();

	// 編集は同じクリップを使う全キャラクターへすぐ反映されるが、保存しないと終了時に失われるため、未保存であることを目立たせる。
	ImGui::TextDisabled("%s", table.GetFilePath().c_str());
	if (table.IsDirty())
	{
		ImGui::SameLine();
		ImGui::TextColored(WarningColor, "(未保存)");
	}
	if (!mStatusMessage.empty())
	{
		ImGui::TextUnformatted(mStatusMessage.c_str());
	}

	hasRequestedTime |= DrawEventList(table, clip, requestedTime);
	if (mSelectedIndex >= 0 && mSelectedIndex < static_cast<int>(table.GetEvents().size()))
	{
		hasRequestedTime |= DrawSelectedEvent(table, clip, requestedTime);
	}
	return hasRequestedTime;
}

/**
 * @brief 点をつかむ下段と、区間をシークする上段を同じ秒の目盛りで描く
 * @details
 * - 押した段と点の位置からドラッグ対象を決め、残りの場所はシークとして扱う
 * - 秒を横位置に換算し、区間の帯、点の印、現在の再生位置を重ねる
 * @param table 編集するイベント一覧
 * @param clip tickと横位置を合わせるクリップ
 * @param currentTime 現在表示している秒
 * @param requestedTime 指定されたシーク先
 * @return シーク先を指定した場合はtrue
 */
bool AnimationEventEditor::DrawTimeline(AnimationEventTable& table, const AnimationClip& clip, float currentTime, float& requestedTime)
{
	const float duration = static_cast<float>(clip.GetDurationSeconds());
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
		mDraggingIndex = -1;
		if (ImGui::GetIO().MousePos.y >= origin.y + RangeHeight)
		{
			mDraggingIndex = FindMarkerAt(events, mouseX, timeToX);
		}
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
	else if (mDraggingIndex >= 0 && !IsIntervalRow(events[mDraggingIndex]))
	{
		// 押しただけでは時刻を変えず、実際にドラッグしたときだけ動かす。
		// 動かした時刻はフレームの位置へ合わせ、キーのあるポーズとイベントの時刻をそろえやすくする。
		if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
		{
			float time = std::clamp(xToTime(mouseX) + mDragTimeOffset, 0.0f, duration);
			if (clip.ticksPerSecond > 0.0)
			{
				time = std::clamp(TickToSeconds(SecondsToTick(time, clip), clip), 0.0f, duration);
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
		const AnimationEvent& event = events[eventIndex];
		if (IsIntervalRow(event))
		{
			// 右端は判定が終わる秒。開始が同じ点のひし形を隠さないよう、帯は上段だけに描く。
			drawList->AddRectFilled(ImVec2(x, origin.y), ImVec2(timeToX(event.time + event.duration), origin.y + RangeHeight), color);
			continue;
		}
		const float top = origin.y + RangeHeight + MarkerSize;
		drawList->AddLine(ImVec2(x, top), ImVec2(x, corner.y), color, 2.0f);
		drawList->AddQuadFilled(
			ImVec2(x, top - MarkerSize), ImVec2(x + MarkerSize, top),
			ImVec2(x, top + MarkerSize), ImVec2(x - MarkerSize, top), color);
	}

	// 再生位置を動かしている間は、このフレームで指定した位置へ線を描き、ポーズの更新を待たずに位置が分かるようにする。
	const float playheadX = timeToX(hasRequestedTime ? requestedTime : currentTime);
	drawList->AddLine(ImVec2(playheadX, origin.y), ImVec2(playheadX, corner.y), PlayheadColor, 2.0f);

	if (isHovered && !isActive && ImGui::GetIO().MousePos.y >= origin.y + RangeHeight)
	{
		const int hoveredIndex = FindMarkerAt(events, mouseX, timeToX);
		if (hoveredIndex >= 0)
		{
			const AnimationEvent& hovered = events[hoveredIndex];
			ImGui::SetTooltip("%s %s\n%.3f 秒", hovered.name.c_str(), hovered.stringParameter.c_str(), hovered.time);
		}
	}
	return hasRequestedTime;
}

bool AnimationEventEditor::DrawEventList(const AnimationEventTable& table, const AnimationClip& clip, float& requestedTime)
{
	const std::vector<AnimationEvent>& events = table.GetEvents();
	if (events.empty())
	{
		ImGui::TextDisabled("イベントがありません。再生位置を動かして「イベントを追加」を押してください。");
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
		const int start = SecondsToTick(animationEvent.time, clip);
		if (animationEvent.IsRange())
		{
			const int end = SecondsToTick(animationEvent.time + animationEvent.duration, clip);
			sprintf_s(label, "[%d, %d)  %s", start, end, animationEvent.name.c_str());
		}
		else
		{
			sprintf_s(label, "%7.3f s  f%-5d %s  %s", animationEvent.time, start,
				animationEvent.name.c_str(), animationEvent.stringParameter.c_str());
		}
		if (ImGui::Selectable(label, eventIndex == mSelectedIndex))
		{
			// 選んだイベントの瞬間のポーズを確かめられるよう、再生位置もそのイベントへ移す。
			mSelectedIndex = eventIndex;
			requestedTime = animationEvent.time;
			hasRequestedTime = true;
		}
		ImGui::PopID();
	}
	return hasRequestedTime;
}

/**
 * @brief 点の時刻または半開区間の両端を編集し、同じクリップを使う再生側の検証結果を更新する
 * @details
 * - 区間は開始と終了を整数tickで受け取り、点は従来の秒とフレームの欄を使う
 * - 名前と引数の変更、時刻への移動、削除を処理する
 * @param table 編集する一覧
 * @param clip 変換と範囲の基準にするクリップ
 * @param requestedTime 選択したシーク先
 * @return シーク先を指定した場合はtrue
 */
bool AnimationEventEditor::DrawSelectedEvent(AnimationEventTable& table, const AnimationClip& clip, float& requestedTime)
{
	std::vector<AnimationEvent>& events = table.GetEvents();
	AnimationEvent& animationEvent = events[mSelectedIndex];
	bool hasChanged = false;
	bool hasRequestedTime = false;

	ImGui::SeparatorText("選択中のイベント");
	ImGui::PushID(mSelectedIndex);

	const float duration = static_cast<float>(clip.GetDurationSeconds());
	if (IsIntervalRow(animationEvent))
	{
		int start = SecondsToTick(animationEvent.time, clip);
		int end = SecondsToTick(animationEvent.time + animationEvent.duration, clip);
		const bool changedStart = ImGui::InputInt("開始フレーム", &start);
		const bool changedEnd = ImGui::InputInt("終了フレーム（含まない）", &end);
		if (changedStart || changedEnd)
		{
			const int last = static_cast<int>(std::floor(clip.durationTicks));
			if (start >= 0 && start < end && end <= last)
			{
				animationEvent.time = TickToSeconds(start, clip);
				// 長さは保存する開始秒との差で求め、終了を含まない側の境界を保つ。
				animationEvent.duration = TickToSeconds(end, clip) - animationEvent.time;
				hasChanged = true;
			}
			else
			{
				mStatusMessage = "開始は終了より前、終了はクリップの長さ以内にしてください。";
			}
		}
	}
	else
	{
		hasChanged |= ImGui::DragFloat("時刻", &animationEvent.time, 0.001f, 0.0f, duration, "%.4f 秒");
		if (clip.ticksPerSecond > 0.0)
		{
			// 点のドラッグと数字入力で同じtickに着地するよう、共通の換算を使う。
			int tick = SecondsToTick(animationEvent.time, clip);
			if (ImGui::InputInt("フレーム", &tick))
			{
				animationEvent.time = TickToSeconds(tick, clip);
				hasChanged = true;
			}
		}
		const float clampedTime = std::clamp(animationEvent.time, 0.0f, duration);
		if (clampedTime != animationEvent.time)
		{
			animationEvent.time = clampedTime;
			hasChanged = true;
		}
	}

	hasChanged |= InputString("名前", animationEvent.name);
	// リスナーが名前で処理を選ぶため、よく使う名前はボタンで入れて綴りの誤りを防ぐ。
	for (const char* presetName : { PlaySEEventName, FootstepEventName, HitboxEventName })
	{
		ImGui::SameLine();
		if (ImGui::SmallButton(presetName))
		{
			animationEvent.name = presetName;
			if (animationEvent.name == HitboxEventName && !animationEvent.IsRange() && clip.durationTicks >= 1.0)
			{
				// 終端で点を区間に替えた場合も、クリップ内に収まる最後の1tickから編集を始める。
				const int last = static_cast<int>(std::floor(clip.durationTicks));
				const int start = std::clamp(SecondsToTick(animationEvent.time, clip), 0, last - 1);
				animationEvent.time = TickToSeconds(start, clip);
				animationEvent.duration = TickToSeconds(start + 1, clip) - animationEvent.time;
			}
			hasChanged = true;
		}
	}

	if (animationEvent.name == PlaySEEventName)
	{
		// SEは名前で保存するため、一覧から選ばせて綴りの誤りで鳴らない状態を防ぐ。
		const std::optional<SELabel> currentLabel = FindSELabel(animationEvent.stringParameter);
		// 見つからない名前も、何が保存されているか分かるようそのまま表示する。
		const char* preview = "(なし)";
		if (currentLabel)
		{
			preview = EnumUtility::GetName(*currentLabel);
		}
		else if (!animationEvent.stringParameter.empty())
		{
			preview = animationEvent.stringParameter.c_str();
		}
		const std::optional<SELabel> pickedLabel = SoundLabelGUI::DrawCombo("SE", preview, currentLabel);
		if (pickedLabel)
		{
			animationEvent.stringParameter = EnumUtility::GetName(*pickedLabel);
			hasChanged = true;
		}
		ImGui::SameLine();
		const std::optional<SELabel> testLabel = FindSELabel(animationEvent.stringParameter);
		if (ImGui::SmallButton("試聴") && testLabel)
		{
			SoundManager::GetInstance().PlaySE(*testLabel);
		}
		if (!testLabel)
		{
			ImGui::TextColored(WarningColor, "SEを選んでください。登録されていない名前は再生されません。");
		}
	}
	else
	{
		hasChanged |= InputString("文字列", animationEvent.stringParameter);
		hasChanged |= ImGui::DragFloat("小数", &animationEvent.floatParameter, 0.01f);
		hasChanged |= ImGui::InputInt("整数", &animationEvent.intParameter);
	}

	hasChanged |= ImGui::Checkbox("常に発火", &animationEvent.alwaysFire);
	ImGui::SetItemTooltip("クロスフェード中、このクリップのウェイトが一番大きくなくてもイベントを発火する。");

	if (ImGui::Button("この時刻へ移動"))
	{
		requestedTime = animationEvent.time;
		hasRequestedTime = true;
	}
	ImGui::SameLine();
	const bool shouldDelete = ImGui::Button("削除");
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
