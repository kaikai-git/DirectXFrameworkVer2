#include "PropertyRegistry.h"
#include "GameObject/GameObjectReference.h"
#include <cstring>

namespace
{
	/**
	 * @brief Inspectorと読込で同じ範囲制約を適用し、範囲未指定では値を保持する
	 * @param value 制約を適用する値
	 * @param minimum 最小値
	 * @param maximum 最大値
	 */
	template <typename ScalarType>
	void ClampPropertyValue(ScalarType& value, ScalarType minimum, ScalarType maximum)
	{
		if (minimum < maximum)
		{
			value = std::clamp(value, minimum, maximum);
		}
	}

	/**
	 * @brief Inspectorと読込で同じ成分制約を適用し、範囲未指定では値を保持する
	 * @param value 制約を適用する値
	 * @param minimum 各成分の最小値
	 * @param maximum 各成分の最大値
	 */
	void ClampPropertyValue(DirectX::SimpleMath::Vector3& value, float minimum, float maximum)
	{
		if (minimum >= maximum)
		{
			return;
		}

		value.x = std::clamp(value.x, minimum, maximum);
		value.y = std::clamp(value.y, minimum, maximum);
		value.z = std::clamp(value.z, minimum, maximum);
	}

	/**
	 * @brief 配列とx/y/z形式の両方を受け付け、既存シーンとの互換性を保つ
	 * @param json 読込対象の設定値
	 * @param value 読込先。オブジェクト形式で省略された成分は現在値を保つ
	 * @return 対応する形式を読み込んだ場合はtrue
	 */
	bool TryReadVector3(const nlohmann::json& json, DirectX::SimpleMath::Vector3& value)
	{
		if (json.is_array() && json.size() == 3 &&
			json[0].is_number() && json[1].is_number() && json[2].is_number())
		{
			value = { json[0].get<float>(), json[1].get<float>(), json[2].get<float>() };
			return true;
		}

		if (json.is_object())
		{
			value.x = json.value("x", value.x);
			value.y = json.value("y", value.y);
			value.z = json.value("z", value.z);
			return true;
		}

		return false;
	}

	nlohmann::json SaveVector3(const DirectX::SimpleMath::Vector3& value)
	{
		return
		{
			{ "x", value.x },
			{ "y", value.y },
			{ "z", value.z }
		};
	}
	/** @brief UI座標の各成分に同じ編集・読込制約を適用する */
	void ClampPropertyValue(DirectX::SimpleMath::Vector2& value, float minimum, float maximum)
	{
		ClampPropertyValue(value.x, minimum, maximum);
		ClampPropertyValue(value.y, minimum, maximum);
	}

	/**
	 * @brief 既存のx/y形式と配列形式のUI座標を読み込む
	 * @param json 読込対象の設定値
	 * @param value 読込先。オブジェクト形式で省略された成分は現在値を保つ
	 * @return 対応する形式を読み込んだ場合はtrue
	 */
	bool TryReadVector2(const nlohmann::json& json, DirectX::SimpleMath::Vector2& value)
	{
		if (json.is_array() && json.size() == 2 && json[0].is_number() && json[1].is_number())
		{
			value = { json[0].get<float>(), json[1].get<float>() };
			return true;
		}
		if (json.is_object())
		{
			value.x = json.value("x", value.x);
			value.y = json.value("y", value.y);
			return true;
		}
		return false;
	}

	nlohmann::json SaveVector2(const DirectX::SimpleMath::Vector2& value)
	{
		return { { "x", value.x }, { "y", value.y } };
	}

	/**
	 * @brief ドラッグ編集と読込で同じ範囲制約を使うPropertyを組み立てる
	 * @param key JSONに使用するキー
	 * @param label Inspectorに表示する名前
	 * @param value 設定値への参照
	 * @param speed Inspectorのドラッグ速度
	 * @param minimum 制限する場合の最小値。maximum以上なら制限しない
	 * @param maximum 制限する場合の最大値
	 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
	 * @param drag 表示名・値・速度・最小値・最大値を受け取り、編集されたらtrueを返すImGui呼び出し
	 * @param tryRead JSONの値を読み込み、対応する形式ならtrueを返す関数
	 * @param save 値を保存用のJSONへ変換する関数
	 * @return 登録するProperty
	 */
	template <typename ValueType, typename RangeType, typename DragFunction, typename ReadFunction, typename SaveFunction>
	ComponentProperty MakeRangedProperty(
		const std::string& key,
		const std::string& label,
		ValueType& value,
		float speed,
		RangeType minimum,
		RangeType maximum,
		PropertyFlags flags,
		DragFunction drag,
		ReadFunction tryRead,
		SaveFunction save)
	{
		ValueType* valuePointer = &value;
		const bool hasRange = minimum < maximum;
		ComponentProperty property;
		property.flags = flags;
		property.key = key;
		property.drawDebug = [valuePointer, label, speed, minimum, maximum, hasRange, drag]
		{
			// 表示だけではRuntime値を補正せず、ユーザーが編集したときだけ制約を適用する。
			if (drag(
				label.c_str(),
				valuePointer,
				speed,
				hasRange ? minimum : RangeType{},
				hasRange ? maximum : RangeType{}))
			{
				ClampPropertyValue(*valuePointer, minimum, maximum);
			}
		};
		property.load = [valuePointer, key, minimum, maximum, tryRead](const nlohmann::json& json)
		{
			if (json.contains(key) && tryRead(json[key], *valuePointer))
			{
				ClampPropertyValue(*valuePointer, minimum, maximum);
			}
		};
		property.save = [valuePointer, key, save](nlohmann::json& json)
		{
			json[key] = save(*valuePointer);
		};
		return property;
	}
}
void PropertyRegistry::DrawDebug()
{
#ifdef _DEBUG
	// 登録順のIDを使い、同じ表示名を持つ設定同士の入力衝突を防ぐ。
	for (std::size_t propertyIndex = 0; propertyIndex < mProperties.size(); ++propertyIndex)
	{
		ComponentProperty& property = mProperties[propertyIndex];
		if (!HasFlag(property.flags, PropertyFlags::Debug) || !property.drawDebug)
		{
			continue;
		}

		ImGui::PushID(static_cast<int>(propertyIndex));
		ImGui::BeginDisabled(HasFlag(property.flags, PropertyFlags::ReadOnly));
		property.drawDebug();
		// 表示名からはコード上の名前が分からないため、項目に乗せたときにJSONのキーを出して、検索の手掛かりにする。
		if (!property.key.empty())
		{
			ImGui::SetItemTooltip("%s", property.key.c_str());
		}
		ImGui::EndDisabled();
		ImGui::PopID();
	}
#endif
}

void PropertyRegistry::Save(nlohmann::json& compJson)
{
	for (const ComponentProperty& property : mProperties)
	{
		if (HasFlag(property.flags, PropertyFlags::Serialize) && property.save)
		{
			property.save(compJson);
		}
	}
}

void PropertyRegistry::Load(const nlohmann::json& compJson)
{
	if (!compJson.is_object())
	{
		return;
	}

	for (const ComponentProperty& property : mProperties)
	{
		if (HasFlag(property.flags, PropertyFlags::Serialize) && property.load)
		{
			property.load(compJson);
		}
	}
}

void PropertyRegistry::RegisterCustom(
	PropertyFlags flags,
	std::function<void()> drawDebug,
	std::function<void(const nlohmann::json&)> load,
	std::function<void(nlohmann::json&)> save)
{
	ComponentProperty property;
	property.flags = flags;
	property.drawDebug = std::move(drawDebug);
	property.load = std::move(load);
	property.save = std::move(save);
	mProperties.emplace_back(std::move(property));
}

/**
 * @brief InspectorとJSONで共通の範囲制約を使う浮動小数点Propertyを登録する
 * @param key JSONに使用するキー
 * @param label Inspectorに表示する名前
 * @param value 設定値への参照
 * @param speed Inspectorのドラッグ速度
 * @param minimum 制限する場合の最小値
 * @param maximum 制限する場合の最大値
 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
 */
void PropertyRegistry::RegisterFloat(
	std::string key,
	std::string label,
	float& value,
	float speed,
	float minimum,
	float maximum,
	PropertyFlags flags)
{
	mProperties.emplace_back(MakeRangedProperty(
		key, label, value, speed, minimum, maximum, flags,
		[](const char* text, float* target, float dragSpeed, float low, float high)
		{
			return ImGui::DragFloat(text, target, dragSpeed, low, high);
		},
		[](const nlohmann::json& json, float& target)
		{
			if (!json.is_number())
			{
				return false;
			}
			target = json.get<float>();
			return true;
		},
		[](float target) { return nlohmann::json(target); }));
}

/**
 * @brief InspectorとJSONで共通に扱う真偽値Propertyを登録する
 * @param key JSONに使用するキー
 * @param label Inspectorに表示する名前
 * @param value 設定値への参照
 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
 */
void PropertyRegistry::RegisterBool(std::string key, std::string label, bool& value, PropertyFlags flags)
{
	bool* valuePointer = &value;
	ComponentProperty property;
	property.flags = flags;
	property.key = key;
	property.drawDebug = [valuePointer, label]
	{
		ImGui::Checkbox(label.c_str(), valuePointer);
	};
	property.load = [valuePointer, key](const nlohmann::json& json)
	{
		if (json.contains(key) && json[key].is_boolean())
		{
			*valuePointer = json[key].get<bool>();
		}
	};
	property.save = [valuePointer, key](nlohmann::json& json)
	{
		json[key] = *valuePointer;
	};
	mProperties.emplace_back(std::move(property));
}

/**
 * @brief InspectorとJSONで共通に扱う文字列Propertyを登録する
 * @param key JSONに使用するキー
 * @param label Inspectorに表示する名前
 * @param value 設定値への参照
 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
 */
void PropertyRegistry::RegisterString(std::string key, std::string label, std::string& value, PropertyFlags flags)
{
	std::string* valuePointer = &value;
	ComponentProperty property;
	property.flags = flags;
	property.key = key;
	property.drawDebug = [valuePointer, label]
	{
		char buffer[256]{};
		strncpy_s(buffer, valuePointer->c_str(), _TRUNCATE);
		if (ImGui::InputText(label.c_str(), buffer, sizeof(buffer)))
		{
			*valuePointer = buffer;
		}
	};
	property.load = [valuePointer, key](const nlohmann::json& json)
	{
		if (json.contains(key) && json[key].is_string())
		{
			*valuePointer = json[key].get<std::string>();
		}
	};
	property.save = [valuePointer, key](nlohmann::json& json)
	{
		json[key] = *valuePointer;
	};
	mProperties.emplace_back(std::move(property));
}

/**
 * @brief InspectorとJSONで共通の範囲制約を使うVector3 Propertyを登録する
 * @param key JSONに使用するキー
 * @param label Inspectorに表示する名前
 * @param value 設定値への参照
 * @param speed Inspectorのドラッグ速度
 * @param minimum 制限する場合の各成分の最小値
 * @param maximum 制限する場合の各成分の最大値
 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
 */
void PropertyRegistry::RegisterVector3(
	std::string key,
	std::string label,
	DirectX::SimpleMath::Vector3& value,
	float speed,
	float minimum,
	float maximum,
	PropertyFlags flags)
{
	mProperties.emplace_back(MakeRangedProperty(
		key, label, value, speed, minimum, maximum, flags,
		[](const char* text, DirectX::SimpleMath::Vector3* target, float dragSpeed, float low, float high)
		{
			return ImGui::DragFloat3(text, &target->x, dragSpeed, low, high);
		},
		TryReadVector3,
		SaveVector3));
}

/**
 * @brief RGB色をInspectorで編集し、Vector3形式でJSONへ保存するPropertyを登録する
 * @param key JSONに使用するキー
 * @param label Inspectorに表示する名前
 * @param value RGB値への参照
 * @param minimum 各色成分の最小値
 * @param maximum 各色成分の最大値
 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
 * @param saveAsArray RGB配列形式を維持する場合はtrue
 */
void PropertyRegistry::RegisterColor3(
	std::string key,
	std::string label,
	DirectX::SimpleMath::Vector3& value,
	float minimum,
	float maximum,
	PropertyFlags flags, bool saveAsArray)
{
	DirectX::SimpleMath::Vector3* valuePointer = &value;
	ComponentProperty property;
	property.flags = flags;
	property.key = key;
	property.drawDebug = [valuePointer, label, minimum, maximum]
	{
		if (ImGui::ColorEdit3(label.c_str(), &valuePointer->x))
		{
			ClampPropertyValue(*valuePointer, minimum, maximum);
		}
	};
	property.load = [valuePointer, key, minimum, maximum](const nlohmann::json& json)
	{
		if (json.contains(key) && TryReadVector3(json[key], *valuePointer))
		{
			ClampPropertyValue(*valuePointer, minimum, maximum);
		}
	};
	property.save = [valuePointer, key, saveAsArray](nlohmann::json& json)
	{
		json[key] = saveAsArray ? nlohmann::json{ valuePointer->x, valuePointer->y, valuePointer->z } : SaveVector3(*valuePointer);
	};
	mProperties.emplace_back(std::move(property));
}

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
void PropertyRegistry::RegisterInt(
	std::string key,
	std::string label,
	int& value,
	float speed,
	int minimum,
	int maximum,
	PropertyFlags flags)
{
	mProperties.emplace_back(MakeRangedProperty(
		key, label, value, speed, minimum, maximum, flags,
		[](const char* text, int* target, float dragSpeed, int low, int high)
		{
			return ImGui::DragInt(text, target, dragSpeed, low, high);
		},
		[](const nlohmann::json& json, int& target)
		{
			if (!json.is_number_integer())
			{
				return false;
			}
			target = json.get<int>();
			return true;
		},
		[](int target) { return nlohmann::json(target); }));
}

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
void PropertyRegistry::RegisterVector2(
	std::string key,
	std::string label,
	DirectX::SimpleMath::Vector2& value,
	float speed,
	float minimum,
	float maximum,
	PropertyFlags flags)
{
	mProperties.emplace_back(MakeRangedProperty(
		key, label, value, speed, minimum, maximum, flags,
		[](const char* text, DirectX::SimpleMath::Vector2* target, float dragSpeed, float low, float high)
		{
			return ImGui::DragFloat2(text, &target->x, dragSpeed, low, high);
		},
		TryReadVector2,
		SaveVector2));
}

/**
 * @brief RGBA設定を共有し、既存シーンの配列形式またはr/g/b/a形式を維持する
 * @param key JSONキー
 * @param label Inspectorの表示名
 * @param value 登録する色への参照
 * @param flags 表示・保存・読み取り専用の用途
 * @param saveAsObject trueならr/g/b/aオブジェクト、falseならRGBA配列で保存する
 */
void PropertyRegistry::RegisterColor4(std::string key, std::string label,
	DirectX::SimpleMath::Color& value, PropertyFlags flags, bool saveAsObject)
{
	DirectX::SimpleMath::Color* valuePointer = &value;
	ComponentProperty property;
	property.flags = flags;
	property.key = key;
	property.drawDebug = [valuePointer, label]
	{
		ImGui::ColorEdit4(label.c_str(), &valuePointer->x);
	};
	property.load = [valuePointer, key](const nlohmann::json& json)
	{
		if (!json.contains(key)) return;
		const nlohmann::json& color = json[key];
		if (color.is_array() && color.size() == 4)
		{
			for (const nlohmann::json& channel : color)
			{
				if (!channel.is_number()) return;
			}
			*valuePointer = DirectX::SimpleMath::Color(color[0].get<float>(), color[1].get<float>(),
				color[2].get<float>(), color[3].get<float>());
		}
		else if (color.is_object())
		{
			*valuePointer = DirectX::SimpleMath::Color(color.value("r", valuePointer->x),
				color.value("g", valuePointer->y), color.value("b", valuePointer->z), color.value("a", valuePointer->w));
		}
	};
	property.save = [valuePointer, key, saveAsObject](nlohmann::json& json)
	{
		json[key] = saveAsObject
			? nlohmann::json{ {"r", valuePointer->x}, {"g", valuePointer->y}, {"b", valuePointer->z}, {"a", valuePointer->w} }
			: nlohmann::json{ valuePointer->x, valuePointer->y, valuePointer->z, valuePointer->w };
	};
	mProperties.emplace_back(std::move(property));
}
/**
 * @brief 参照先の解決は行わず、Component所有の参照をUUIDとして入出力する
 * @param key JSONに使用するキー
 * @param label Inspectorに表示する名前
 * @param reference Componentが所有する参照
 * @param flags Inspector表示・永続化・読み取り専用を指定するフラグ
 */
void PropertyRegistry::RegisterGameObjectProperty(
	std::string key,
	std::string label,
	GameObjectReference& reference,
	PropertyFlags flags)
{
	GameObjectReference* referencePointer = &reference;
	ComponentProperty property;
	property.flags = flags;
	property.key = key;
	property.drawDebug = [referencePointer, label]
	{
		referencePointer->DebugGUI(label.c_str());
	};
	property.load = [referencePointer, key](const nlohmann::json& json)
	{
		// 不正な型では既存のUUIDを壊さず、参照先の解決はComponent側に任せる。
		if (json.contains(key) && json[key].is_string())
		{
			referencePointer->SetUUID(json[key].get<std::string>());
		}
	};
	property.save = [referencePointer, key](nlohmann::json& json)
	{
		json[key] = referencePointer->GetUUID();
	};
	mProperties.emplace_back(std::move(property));
}
