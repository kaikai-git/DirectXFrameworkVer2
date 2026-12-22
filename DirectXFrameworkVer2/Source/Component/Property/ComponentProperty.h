#pragma once
#include <functional>
#include <nlohmann/json.hpp>

/** @brief 、Property登録のオプション */
enum class PropertyFlags : unsigned int
{
	None = 0,
	Debug = 1 << 0,		//Inspectorに表示する
	Serialize = 1 << 1,	//JSONに保存する
	ReadOnly = 1 << 2,	//値変更不可
	Default = Debug | Serialize
};

constexpr PropertyFlags operator|(PropertyFlags left, PropertyFlags right)
{
	return static_cast<PropertyFlags>(static_cast<unsigned int>(left) | static_cast<unsigned int>(right));
}

constexpr bool HasFlag(PropertyFlags flags, PropertyFlags flag)
{
	return (static_cast<unsigned int>(flags) & static_cast<unsigned int>(flag)) == static_cast<unsigned int>(flag);
}


/**
 * @brief 1つの設定値についてInspector表示とJSON入出力をまとめる操作群
 */
struct ComponentProperty
{
	PropertyFlags flags = PropertyFlags::Default;
	// JSONに保存するキー。表示名を日本語にしてもコード上の名前を探せるよう、Inspectorで項目に乗せたときに表示する。
	// RegisterCustomで登録した項目は、1つのキーに対応しないため空にする。
	std::string key;
	std::function<void()> drawDebug;
	std::function<void(const nlohmann::json&)> load;
	std::function<void(nlohmann::json&)> save;
};

