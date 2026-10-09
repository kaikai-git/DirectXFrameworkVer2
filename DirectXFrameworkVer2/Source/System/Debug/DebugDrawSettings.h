#pragma once

/**
 * @brief 個別の描画設定を変えずにデバッグ図形全体の表示を切り替える
 */
class DebugDrawSettings
{
private:
	static bool mEnabled;

public:
	/**
	 * @brief 現在の一括表示設定を返す
	 * @return デバッグ図形を表示する場合はtrue
	 */
	static bool IsEnabled();

	/**
	 * @brief 個別設定を保持したまま一括表示設定を変更する
	 * @param enabled デバッグ図形を表示する場合はtrue
	 */
	static void SetEnabled(bool enabled);

	/**
	 * @brief 現在の一括表示設定を反転する
	 */
	static void Toggle();
};
