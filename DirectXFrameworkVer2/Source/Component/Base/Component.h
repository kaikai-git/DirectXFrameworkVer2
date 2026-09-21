#pragma once
#include <algorithm>
#include <functional>
#include <cstddef>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "Renderer.h"
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <SimpleMath.h>

class GameObject;

/** @brief Inspectorへの公開とJSON永続化を独立して指定する */
enum class PropertyFlags : unsigned int
{
	None = 0,
	Debug = 1 << 0,
	Serialize = 1 << 1,
	ReadOnly = 1 << 2,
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
	std::function<void()> drawDebug;
	std::function<void(const nlohmann::json&)> load;
	std::function<void(nlohmann::json&)> save;
};

// クラス宣言の先頭に置き、保存名とFactoryの登録名を同じ型名から取得する。
#define DECLARE_COMPONENT(TYPE) \
public: \
    static constexpr const char* TypeName = #TYPE; \
    const char* GetTypeName() const override { return TypeName; } \
private:

//コンポーネントの基底抽象クラス
class Component
{
private:
	std::vector<ComponentProperty> mProperties;

protected:
	GameObject* mOwner;
	int mUpdateOrder;// 更新順序小さいほど先に処理
	bool isEnabled = true;

	/**
	 * @brief 浮動小数点設定をInspectorとJSONで共通に扱うPropertyとして登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value 設定値への参照
	 * @param speed Inspectorのドラッグ速度
	 * @param minimum 制限する場合の最小値。範囲を使わない場合はmaximumと同じ値を指定する
	 * @param maximum 制限する場合の最大値。範囲を使わない場合はminimumと同じ値を指定する
	 * @param flags Inspector表示・永続化・読み取り専用の用途指定
	 */
	void RegisterFloatProperty(std::string key, std::string label, float& value, float speed = 0.1f, float minimum = 0.0f, float maximum = 0.0f, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief 真偽値設定をInspectorとJSONで共通に扱うPropertyとして登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value 設定値への参照
	 * @param flags Inspector表示・永続化・読み取り専用の用途指定
	 */
	void RegisterBoolProperty(std::string key, std::string label, bool& value, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief 文字列設定をInspectorとJSONで共通に扱うPropertyとして登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value 設定値への参照
	 * @param flags Inspector表示・永続化・読み取り専用の用途指定
	 */
	void RegisterStringProperty(std::string key, std::string label, std::string& value, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief Vector3設定をInspectorとJSONで共通に扱うPropertyとして登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value 設定値への参照
	 * @param speed Inspectorのドラッグ速度
	 * @param minimum 制限する場合の各成分の最小値
	 * @param maximum 制限する場合の各成分の最大値
	 * @param flags Inspector表示・永続化・読み取り専用の用途指定
	 */
	void RegisterVector3Property(std::string key, std::string label, DirectX::SimpleMath::Vector3& value, float speed = 0.01f, float minimum = 0.0f, float maximum = 0.0f, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief RGB色設定をInspectorとJSONで共通に扱うPropertyとして登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value RGB値への参照
	 * @param minimum 各色成分の最小値
	 * @param maximum 各色成分の最大値
	 * @param flags Inspector表示・永続化・読み取り専用の用途指定
	 */
	void RegisterColor3Property(std::string key, std::string label, DirectX::SimpleMath::Vector3& value, float minimum = 0.0f, float maximum = 1.0f, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief enum設定を選択肢付きInspectorと整数JSONで共通に扱うPropertyとして登録する
	 * @tparam Enum 登録するenum型
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value 設定値への参照
	 * @param options enum値の番号に対応する表示名一覧
	 * @param optionCount 選択肢の数
	 * @param flags Inspector表示・永続化・読み取り専用の用途指定
	 */
	template<typename Enum>
	void RegisterEnumProperty(std::string key, std::string label, Enum& value, const char* const* options, std::size_t optionCount, PropertyFlags flags = PropertyFlags::Default)
	{
		static_assert(std::is_enum_v<Enum>, "Enum must be an enum type");

		Enum* valuePointer = &value;
		std::vector<std::string> optionNames;
		optionNames.reserve(optionCount);
		for (std::size_t optionIndex = 0; optionIndex < optionCount; ++optionIndex)
		{
			const char* option = options ? options[optionIndex] : nullptr;
			optionNames.emplace_back(option ? option : "");
		}

		ComponentProperty property;
		property.flags = flags;
		property.drawDebug = [valuePointer, label, optionNames]
		{
			if (optionNames.empty())
			{
				return;
			}

			std::vector<const char*> labels;
			labels.reserve(optionNames.size());
			for (const std::string& option : optionNames)
			{
				labels.push_back(option.c_str());
			}

			const int maximumIndex = static_cast<int>(labels.size()) - 1;
			int selectedIndex = std::clamp(static_cast<int>(*valuePointer), 0, maximumIndex);
			if (ImGui::Combo(label.c_str(), &selectedIndex, labels.data(), static_cast<int>(labels.size())))
			{
				*valuePointer = static_cast<Enum>(selectedIndex);
			}
		};
		property.load = [valuePointer, key, optionCount = static_cast<int>(optionNames.size())](const nlohmann::json& json)
		{
			if (optionCount <= 0 || !json.contains(key) || !json[key].is_number_integer())
			{
				return;
			}

			const int selectedIndex = std::clamp(json[key].get<int>(), 0, optionCount - 1);
			*valuePointer = static_cast<Enum>(selectedIndex);
		};
		property.save = [valuePointer, key](nlohmann::json& json)
		{
			json[key] = static_cast<int>(*valuePointer);
		};
		mProperties.emplace_back(std::move(property));
	}


public:
	// Propertyが登録元メンバを参照するため、コピーや移動による参照先の取り違えを防ぐ。
	Component(const Component&) = delete;
	Component& operator=(const Component&) = delete;
	Component(Component&&) = delete;
	Component& operator=(Component&&) = delete;

	Component(GameObject* owner, const int& updateOrder = 100);//（ コンポーネントの所有者、更新順序）

	GameObject* GetOwner()const { return mOwner; }

	bool GetEnable()const { return isEnabled; }
	void SetEnable(bool _isEnabled) { isEnabled = _isEnabled; }
	virtual const char* GetTypeName() const = 0;

	virtual ~Component();
	virtual void Awake();
	virtual void Start();
	virtual void Update(float deltaTime);
	virtual void Draw(Renderer* renderer);
	virtual void DrawUI(Renderer* renderer) {}
	virtual void DrawDebug(Renderer* renderer);
	/** @brief Debug指定のPropertyだけを表示し、ReadOnly指定では編集を無効にする */
	virtual void DebugComponent();

	/** @brief Serialize指定のPropertyだけをJSONオブジェクトへ保存する @return Propertyを含むJSONオブジェクト */
	virtual nlohmann::json SaveComponent();	//非Propertyの追加データがあるComponentは必要に応じて拡張する
	/** @brief Serialize指定のPropertyだけをJSONから読み込む @param compJson Componentの設定データ */
	virtual void LoadComponent(const nlohmann::json& compJson);

	int GetUpdateOrder() const { return mUpdateOrder; }

};
