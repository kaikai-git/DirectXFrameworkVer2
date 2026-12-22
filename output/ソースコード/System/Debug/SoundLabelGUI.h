#pragma once

#include "SoundTypes.h"
#include <vector>

/**
 * @brief SEをInspectorやエディターで選ばせるGUIの関数群
 *
 * SEは名前で保存するため、手入力させず一覧から選ばせて、綴りの誤りで鳴らない設定ができることを防ぐ。
 */
namespace SoundLabelGUI
{
	/**
	 * @brief SEを一覧から1つ選ばせるコンボを表示する
	 * @param comboLabel ImGuiのコンボの名前
	 * @param preview 閉じているコンボに表示する文字列
	 * @param selected 一覧の中で選択中として示すSE。無い場合は空
	 * @return このフレームに選ばれたSE。選ばれなかった場合は空
	 */
	std::optional<SELabel> DrawCombo(const char* comboLabel, const char* preview, std::optional<SELabel> selected);

	/**
	 * @brief 音の候補の一覧を表示し、差し替え・削除・追加を受け付ける
	 * @param label 一覧の見出しに表示する名前
	 * @param sounds 編集する候補の一覧
	 * @return 候補が変更された場合はtrue
	 */
	bool DrawList(const char* label, std::vector<SELabel>& sounds);
}
