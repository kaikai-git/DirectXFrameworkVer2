#pragma once

#include <stdexcept>
#include <string>

/**
 * @brief 条件不成立時にテストを中断し、失敗した操作を報告する
 * @param condition 成功条件
 * @param message 失敗の説明
 */
inline void Require(bool condition, const char* message)
{
	if (!condition)
	{
		throw std::runtime_error(message);
	}
}

/**
 * @brief 値を埋め込んだ失敗メッセージを使うテスト向けの多重定義
 * @param condition 成功条件
 * @param message 失敗の説明
 */
inline void Require(bool condition, const std::string& message)
{
	if (!condition)
	{
		throw std::runtime_error(message);
	}
}
