#pragma once
#include <filesystem>
#include <string>

/** @brief UTF-8の保存パスをWindowsのUnicodeファイルパスへ変換する @param value 保存パス @return ファイルパス */
inline std::filesystem::path PrefabFilePath(const std::string& value)
{
	return std::filesystem::path(std::u8string(value.begin(), value.end()));
}

/** @brief ファイル名をImGuiとJSONで共通のUTF-8へ変換する @param path ファイルパス @return UTF-8文字列 */
inline std::string PrefabPathText(const std::filesystem::path& path)
{
	const auto value = path.generic_u8string();
	return std::string(value.begin(), value.end());
}
