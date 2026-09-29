#pragma once
#include "ComponentProperty.h"
#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include <imgui.h>
#include <SimpleMath.h>

class GameObjectReference;

/**
 * @brief Componentが所有する設定値の登録・Inspector表示・JSON入出力をまとめる
 * @details 登録した値は所有せず参照するため、参照先メンバを所有するComponent内でのみ使用する。
 */
class PropertyRegistry
{
private:
	std::vector<ComponentProperty> mProperties;
	std::function<void(const std::string&)> mEdited;
	std::function<bool(const std::string&)> mCanEdit;
	std::function<bool(const std::string&)> mIsOverridden;

public:
	PropertyRegistry() = default;
	// 登録元から参照を持ち出さないよう、一覧のコピーと移動を禁止する。
	PropertyRegistry(const PropertyRegistry&) = delete;
	PropertyRegistry& operator=(const PropertyRegistry&) = delete;
	PropertyRegistry(PropertyRegistry&&) = delete;
	PropertyRegistry& operator=(PropertyRegistry&&) = delete;

	/** @brief Debug指定の項目を登録順に表示し、ReadOnly指定の編集を無効にする */
	void DrawDebug();
	/** @brief Serialize指定の項目を既存のJSON形式で読み込む
	 * @param compJson Componentの設定データ
	 */
	void Load(const nlohmann::json& compJson);
	/** @brief Serialize指定の項目を書き込み、呼び出し元の追加データを保持する
	 * @param compJson 設定値の書き込み先JSONオブジェクト
	 */
	void Save(nlohmann::json& compJson);
	const std::vector<ComponentProperty>& GetProperties() const { return mProperties; }
	/** @brief 安定した保存キーからPropertyを解決する @param key 保存キー @return 登録情報。未登録ならnullptr */
	const ComponentProperty* Find(const std::string& key) const;
	/** @brief 単一Propertyの保存値を取得する @param key 保存キー @return 値。対象がなければnull */
	nlohmann::json ReadValue(const std::string& key) const;
	/** @brief 実体を変更せず保存値の型・範囲を検証する @param key 保存キー @param value 候補値 @param error 失敗理由 @return 適用可能ならtrue */
	bool ValidateValue(const std::string& key, const nlohmann::json& value, std::string& error) const;
	/** @brief 検証済みの値だけを指定キーへ書き込む @param key 保存キー @param value 検証済み値 */
	void WriteValue(const std::string& key, const nlohmann::json& value);
	/** @brief 独自GUIも含む明示的な編集イベントを共通経路へ渡す @param key 編集した保存キー */
	void NotifyUserEdited(const std::string& key);
	/** @brief 所有Componentの編集通知と表示制限を接続する @param edited 編集通知 @param canEdit 編集可否 @param overridden Override表示判定 */
	void SetEditorCallbacks(std::function<void(const std::string&)> edited,
		std::function<bool(const std::string&)> canEdit, std::function<bool(const std::string&)> overridden);
	/** @brief 保存属性に関係なくPrefab用途を明示する @param key 保存キー @param policy Prefab用途 */
	void SetPolicy(const std::string& key, PrefabOverridePolicy policy);
	/** @brief Custom Propertyにも安定キーと検証型を与える @param key 保存キー @param type 値形式 @param flags 表示・保存属性 @param drawDebug 独自表示 @param load 読込 @param save 保存 */
	void RegisterCustom(std::string key, PropertyType type, PropertyFlags flags,
		std::function<void()> drawDebug, std::function<void(const nlohmann::json&)> load,
		std::function<void(nlohmann::json&)> save);

	/**
	 * @brief 独自のInspector表示やJSON形式を使うPropertyを登録する
	 * @param flags Inspector表示・永続化・読み取り専用の用途指定
	 * @param drawDebug Inspector上で値を表示・編集する処理
	 * @param load JSONから値を読み込む処理
	 * @param save 値をJSONへ書き込む処理
	 */
	void RegisterCustom(
		PropertyFlags flags,
		std::function<void()> drawDebug = {},
		std::function<void(const nlohmann::json&)> load = {},
		std::function<void(nlohmann::json&)> save = {});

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
	void RegisterFloat(std::string key, std::string label, float& value, float speed = 0.1f, float minimum = 0.0f, float maximum = 0.0f, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief 真偽値設定をInspectorとJSONで共通に扱うPropertyとして登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value 設定値への参照
	 * @param flags Inspector表示・永続化・読み取り専用の用途指定
	 */
	void RegisterBool(std::string key, std::string label, bool& value, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief 文字列設定をInspectorとJSONで共通に扱うPropertyとして登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value 設定値への参照
	 * @param flags Inspector表示・永続化・読み取り専用の用途指定
	 */
	void RegisterString(std::string key, std::string label, std::string& value, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief GameObject参照のInspector表示とUUIDのJSON入出力を登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param usage 保存する参照か実行時だけ解決する役割かの用途
	 * @param reference Componentが所有する参照への参照
	 * @param flags Inspector表示・永続化・読み取り専用の用途指定
	 */
	void RegisterGameObjectProperty(std::string key, std::string label, GameObjectReference& reference, PropertyFlags flags = PropertyFlags::Default, ReferenceUsage usage = ReferenceUsage::Serialized);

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
	void RegisterVector3(std::string key, std::string label, DirectX::SimpleMath::Vector3& value, float speed = 0.01f, float minimum = 0.0f, float maximum = 0.0f, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief RGB色設定をInspectorとJSONで共通に扱うPropertyとして登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value RGB値への参照
	 * @param minimum 各色成分の最小値
	 * @param maximum 各色成分の最大値
	 * @param flags Inspector表示・永続化・読み取り専用の用途指定
	 * @param saveAsArray 既存のRGB配列形式を維持する場合はtrue
	 */
	void RegisterColor3(std::string key, std::string label, DirectX::SimpleMath::Vector3& value, float minimum = 0.0f, float maximum = 1.0f, PropertyFlags flags = PropertyFlags::Default, bool saveAsArray = false);


	/**
	 * @brief 整数設定の編集範囲と読込時の制約を共通化する
	 * @param key JSONキー
	 * @param label Inspectorの表示名
	 * @param value 登録するメンバへの参照
	 * @param speed ドラッグ速度
	 * @param minimum 最小値。maximumと同じ場合は制限しない
	 * @param maximum 最大値
	 * @param flags 表示・保存・読み取り専用の用途
	 */
	void RegisterInt(std::string key, std::string label, int& value, float speed = 1.0f, int minimum = 0, int maximum = 0, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief UI座標などの2成分設定を既存のx/y形式で保存する
	 * @param key JSONキー
	 * @param label Inspectorの表示名
	 * @param value 登録するメンバへの参照
	 * @param speed ドラッグ速度
	 * @param minimum 各成分の最小値。maximumと同じ場合は制限しない
	 * @param maximum 各成分の最大値
	 * @param flags 表示・保存・読み取り専用の用途
	 */
	void RegisterVector2(std::string key, std::string label, DirectX::SimpleMath::Vector2& value, float speed = 0.1f, float minimum = 0.0f, float maximum = 0.0f, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief RGBA設定を共有し、既存シーンの配列形式またはr/g/b/a形式を維持する
	 * @param key JSONキー
	 * @param label Inspectorの表示名
	 * @param value 登録する色への参照
	 * @param flags 表示・保存・読み取り専用の用途
	 * @param saveAsObject trueならr/g/b/aオブジェクト、falseならRGBA配列で保存する
	 */
	void RegisterColor4(std::string key, std::string label, DirectX::SimpleMath::Color& value, PropertyFlags flags = PropertyFlags::Default, bool saveAsObject = false);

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
	void RegisterEnum(std::string key, std::string label, Enum& value, const char* const* options, std::size_t optionCount, PropertyFlags flags = PropertyFlags::Default)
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
		property.key = key;
		property.type = PropertyType::Enum;
		property.optionCount = optionNames.size();
		property.flags = flags;
		property.drawDebug = [this, key, valuePointer, label, optionNames]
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
				NotifyUserEdited(key);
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

};
