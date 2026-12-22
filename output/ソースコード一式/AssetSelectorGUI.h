#pragma once

#include <map>
#include <string>

namespace AssetSelectorGUI
{
	/**
	 * @brief アセット一覧から使用するアセットキーを選択するGUIを表示する
	 * @param label GUIに表示する項目名
	 * @param selectedKey 現在選択中のキー。選択が変わった場合は新しいキーが入る
	 * @param assets 選択肢として表示するアセット一覧
	 * @param emptyPreview 未選択時に表示する文字列
	 * @return 選択内容が変更された場合はtrue
	 */
	bool Draw(
		const char* label,
		std::string& selectedKey,
		const std::map<std::string, std::string>& assets,
		const char* emptyPreview = "None");
}
