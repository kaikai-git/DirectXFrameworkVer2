#pragma once
#include <functional>
#include <string>
#include <nlohmann/json.hpp>

/** @brief 保存値の形式を実体変更前に検証するための型区分 */
enum class PropertyType { Custom, Float, Int, Bool, String, Vector2, Vector3, Color3, Color4, Enum, Quaternion, GameObjectReference };
/** @brief 保存可否とは別にPrefabでの編集用途を定義する */
enum class PrefabOverridePolicy { NotOverrideable, Overrideable, RootPlacement, RuntimeOnly };
/** @brief ユーザー編集とロード・実行時変更を区別する */
enum class PropertyUpdateSource { UserEdit, SceneLoad, PrefabLoad, Reload, Revert, Runtime };
/** @brief Componentが実行時に解決する参照を永続化対象から除外する */
enum class ReferenceUsage { Serialized, RuntimeOnly };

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
	std::string key;
	PropertyType type = PropertyType::Custom;
	PrefabOverridePolicy policy = PrefabOverridePolicy::Overrideable;
	ReferenceUsage referenceUsage = ReferenceUsage::Serialized;
	double minimum = 0.0;
	double maximum = 0.0;
	std::size_t optionCount = 0;
	PropertyFlags flags = PropertyFlags::Default;
	std::function<void()> drawDebug;
	std::function<void(const nlohmann::json&)> load;
	std::function<void(nlohmann::json&)> save;
};

