#pragma once
#include "ComponentProperty.h"
#include "EnumUtility.h"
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

	/**
	 * @brief 独自のInspector表示やJSON形式を使うPropertyを登録する
	 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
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
	 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
	 */
	void RegisterFloat(std::string key, std::string label, float& value, float speed = 0.1f, float minimum = 0.0f, float maximum = 0.0f, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief 真偽値設定をInspectorとJSONで共通に扱うPropertyとして登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value 設定値への参照
	 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
	 */
	void RegisterBool(std::string key, std::string label, bool& value, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief 文字列設定をInspectorとJSONで共通に扱うPropertyとして登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value 設定値への参照
	 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
	 */
	void RegisterString(std::string key, std::string label, std::string& value, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief GameObject参照のInspector表示とUUIDのJSON入出力を登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param reference Componentが所有する参照への参照
	 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
	 */
	void RegisterGameObjectProperty(std::string key, std::string label, GameObjectReference& reference, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief Vector3設定をInspectorとJSONで共通に扱うPropertyとして登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value 設定値への参照
	 * @param speed Inspectorのドラッグ速度
	 * @param minimum 制限する場合の各成分の最小値
	 * @param maximum 制限する場合の各成分の最大値
	 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
	 */
	void RegisterVector3(std::string key, std::string label, DirectX::SimpleMath::Vector3& value, float speed = 0.01f, float minimum = 0.0f, float maximum = 0.0f, PropertyFlags flags = PropertyFlags::Default);

	/**
	 * @brief RGB色設定をInspectorとJSONで共通に扱うPropertyとして登録する
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value RGB値への参照
	 * @param minimum 各色成分の最小値
	 * @param maximum 各色成分の最大値
	 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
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
	 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
	 *
	 * 選択肢と表示名はenumの定義からmagic_enumで作るため、名前の表を用意する必要はない。
	 * JSONには名前ではなく値の番号を保存する。名前で保存すると、enumの値をリネームしたときに保存済みのシーンが読めなくなるため。
	 */
	template<typename Enum>
	void RegisterEnum(std::string key, std::string label, Enum& value, PropertyFlags flags = PropertyFlags::Default)
	{
		static_assert(std::is_enum_v<Enum>, "Enum must be an enum type");

		Enum* valuePointer = &value;
		// 値が0から連続していないenumもあるため、Comboの番号と値は、この一覧の位置で対応させる。
		// 一覧はmagic_enumが静的に持つ配列なので、ラムダへはコピーして渡しても値の数だけの小さなコピーで済む。
		const std::array<Enum, EnumUtility::GetCount<Enum>()>& optionValues = EnumUtility::GetValues<Enum>();

		ComponentProperty property;
		property.flags = flags;
		property.key = key;
		property.drawDebug = [valuePointer, label, optionValues]
		{
			if (optionValues.empty())
			{
				return;
			}

			std::vector<const char*> labels;
			labels.reserve(optionValues.size());
			int selectedIndex = 0;
			for (std::size_t index = 0; index < optionValues.size(); ++index)
			{
				labels.push_back(EnumUtility::GetName(optionValues[index]));
				if (optionValues[index] == *valuePointer)
				{
					selectedIndex = static_cast<int>(index);
				}
			}

			if (ImGui::Combo(label.c_str(), &selectedIndex, labels.data(), static_cast<int>(labels.size())))
			{
				*valuePointer = optionValues[selectedIndex];
			}
		};
		property.load = [valuePointer, key](const nlohmann::json& json)
		{
			if (!json.contains(key) || !json[key].is_number_integer())
			{
				return;
			}
			*valuePointer = EnumUtility::FromSavedValue(json[key].get<int>(), *valuePointer);
		};
		property.save = [valuePointer, key](nlohmann::json& json)
		{
			json[key] = static_cast<int>(*valuePointer);
		};
		mProperties.emplace_back(std::move(property));
	}

};
