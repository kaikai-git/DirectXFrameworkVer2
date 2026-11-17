#pragma once
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

/**
 * @brief ロード画面に表示するチップスを、偏りと連続なく順に選ぶ
 *
 * 全件を一巡するまで同じものを出さず、巡回の境目でも同じものが続かないようにする。
 */
class LoadingTipPicker
{
public:
	LoadingTipPicker() = default;
	/**
	 * @brief 表示するチップスを設定し、最初から選び直す
	 * @param tips チップスの一覧
	 * @param seed 表示順の乱数の種
	 */
	void SetTips(std::vector<std::string> tips, std::uint32_t seed);
	bool HasTips() const { return !mTips.empty(); }
	/**
	 * @brief 次に表示するチップスを選ぶ
	 * @return チップスの本文。一覧が空なら空文字列
	 */
	const std::string& Next();

	/**
	 * @brief チップスのJSONファイルを読む
	 * @param filePath {"Tips": ["本文", ...]} の形式のファイル
	 * @return チップスの一覧。読めない場合は空。ロード画面の表示を止めないよう例外は投げない
	 */
	static std::vector<std::string> LoadFromFile(const std::string& filePath);

private:
	std::vector<std::string> mTips;	// シャッフル済みのチップス
	std::size_t mNextIndex = 0;		// 次に表示する番号
	std::mt19937 mRandom;			// 表示順の乱数
};
