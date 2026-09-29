#include "PropertyRegistry.h"
#include "GameObject/GameObjectReference.h"
#include <cstring>
#include <cmath>
#include <limits>

const ComponentProperty* PropertyRegistry::Find(const std::string& key) const
{
	if (key.empty()) return nullptr;
	for (const auto& property : mProperties) if (property.key == key) return &property;
	return nullptr;
}

nlohmann::json PropertyRegistry::ReadValue(const std::string& key) const
{
	const auto* property = Find(key);
	if (!property || !property->save) return nullptr;
	nlohmann::json data = nlohmann::json::object();
	property->save(data);
	return data.contains(key) ? data[key] : nlohmann::json();
}

bool PropertyRegistry::ValidateValue(const std::string& key, const nlohmann::json& value, std::string& error) const
{
	const auto* property = Find(key);
	if (!property) { error = "未登録のProperty Keyです"; return false; }
	const auto number = [property](const nlohmann::json& item)
	{
		if (!item.is_number()) return false;
		const double v = item.get<double>();
		return std::isfinite(v) && std::abs(v) <= (std::numeric_limits<float>::max)() &&
			(property->minimum >= property->maximum || (v >= property->minimum && v <= property->maximum));
	};
	const auto vector = [&number, &value](const std::vector<std::string>& names)
	{
		if (value.is_array())
		{
			if (value.size() != names.size()) return false;
			for (const auto& item : value) if (!number(item)) return false;
			return true;
		}
		if (!value.is_object()) return false;
		for (const auto& name : names) if (!value.contains(name) || !number(value[name])) return false;
		return true;
	};
	bool valid = false;
	try
	{
		switch (property->type)
		{
		case PropertyType::Float: valid = number(value); break;
		case PropertyType::Int:
		case PropertyType::Enum:
			valid = value.is_number_integer() && number(value) && value.get<double>() >= (std::numeric_limits<int>::min)() && value.get<double>() <= (std::numeric_limits<int>::max)();
			if (valid && property->type == PropertyType::Enum) valid = value.get<int>() >= 0 && static_cast<std::size_t>(value.get<int>()) < property->optionCount;
			break;
		case PropertyType::Bool: valid = value.is_boolean(); break;
		case PropertyType::String:
		case PropertyType::GameObjectReference: valid = value.is_string(); break;
		case PropertyType::Vector2: valid = vector({ "x", "y" }); break;
		case PropertyType::Vector3:
		case PropertyType::Color3: valid = vector({ "x", "y", "z" }); break;
		case PropertyType::Color4: valid = vector({ "r", "g", "b", "a" }); break;
		case PropertyType::Quaternion:
			valid = value.is_object() && vector({ "x", "y", "z", "w" });
			if (valid)
			{
				double lengthSquared = 0.0;
				for (const auto* axis : { "x", "y", "z", "w" }) { const double v = value[axis].get<double>(); lengthSquared += v * v; }
                // 正規化時のゼロ除算とfloatの長さ計算のOverflowを防ぎ、適用後も有効な回転を保つ。
				valid = std::isfinite(lengthSquared) && lengthSquared > 1.0e-12 &&
                    lengthSquared <= (std::numeric_limits<float>::max)();
			}
			break;
		default: valid = false; break;
		}
	}
	catch (const nlohmann::json::exception&) { valid = false; }
	if (!valid) error = "Propertyの型、形式または数値範囲が不正です";
	return valid;
}

void PropertyRegistry::WriteValue(const std::string& key, const nlohmann::json& value)
{
	const auto* property = Find(key);
	if (property && property->load) property->load(nlohmann::json{ {key, value} });
}

void PropertyRegistry::NotifyUserEdited(const std::string& key)
{
	if (mEdited && !key.empty()) mEdited(key);
}

void PropertyRegistry::SetEditorCallbacks(std::function<void(const std::string&)> edited,
	std::function<bool(const std::string&)> canEdit, std::function<bool(const std::string&)> overridden)
{
	mEdited = std::move(edited);
	mCanEdit = std::move(canEdit);
	mIsOverridden = std::move(overridden);
}

void PropertyRegistry::SetPolicy(const std::string& key, PrefabOverridePolicy policy)
{
	for (auto& property : mProperties)
        if (property.key == key)
        {
            property.policy = policy;
            if (policy == PrefabOverridePolicy::RuntimeOnly) property.referenceUsage = ReferenceUsage::RuntimeOnly;
        }
}

void PropertyRegistry::RegisterCustom(std::string key, PropertyType type, PropertyFlags flags,
	std::function<void()> drawDebug, std::function<void(const nlohmann::json&)> load,
	std::function<void(nlohmann::json&)> save)
{
	RegisterCustom(flags, std::move(drawDebug), std::move(load), std::move(save));
	auto& property = mProperties.back();
	property.key = std::move(key);
	property.type = type;
	property.policy = PrefabOverridePolicy::Overrideable;
}

namespace
{
	float ClampPropertyValue(float value, float minimum, float maximum)
	{
		return minimum < maximum ? std::clamp(value, minimum, maximum) : value;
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
		value.x = ClampPropertyValue(value.x, minimum, maximum);
		value.y = ClampPropertyValue(value.y, minimum, maximum);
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
		ImGui::BeginDisabled(HasFlag(property.flags, PropertyFlags::ReadOnly) || (mCanEdit && !mCanEdit(property.key)));
		if (mIsOverridden && mIsOverridden(property.key))
		{
			ImGui::TextUnformatted("*");
			ImGui::SameLine();
		}
		property.drawDebug();
		ImGui::EndDisabled();
		ImGui::PopID();
	}
#endif
}

void PropertyRegistry::Save(nlohmann::json& compJson)
{
	for (const ComponentProperty& property : mProperties)
	{
		if (HasFlag(property.flags, PropertyFlags::Serialize) && property.referenceUsage != ReferenceUsage::RuntimeOnly && property.save)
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
		if (HasFlag(property.flags, PropertyFlags::Serialize) && property.referenceUsage != ReferenceUsage::RuntimeOnly && property.load)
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
	property.policy = PrefabOverridePolicy::NotOverrideable;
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
 * @param flags Inspector表示・永続化・読み取り専用の用途指定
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
	float* valuePointer = &value;
	const bool hasRange = minimum < maximum;
	ComponentProperty property;
	property.key = key;
	property.type = PropertyType::Float;
	property.flags = flags;
	property.minimum = minimum;
	property.maximum = maximum;
	property.drawDebug = [this, key, valuePointer, label, speed, minimum, maximum, hasRange]
	{
		// 表示だけではRuntime値を補正せず、利用者が編集したときだけ制約を適用する。
		if (ImGui::DragFloat(
			label.c_str(),
			valuePointer,
			speed,
			hasRange ? minimum : 0.0f,
			hasRange ? maximum : 0.0f))
		{
			*valuePointer = ClampPropertyValue(*valuePointer, minimum, maximum);
			NotifyUserEdited(key);
		}
	};
	property.load = [valuePointer, key, minimum, maximum, hasRange](const nlohmann::json& json)
	{
		if (json.contains(key) && json[key].is_number())
		{
			*valuePointer = json[key].get<float>();
			if (hasRange)
			{
				*valuePointer = std::clamp(*valuePointer, minimum, maximum);
			}
		}
	};
	property.save = [valuePointer, key](nlohmann::json& json)
	{
		json[key] = *valuePointer;
	};
	mProperties.emplace_back(std::move(property));
}

/**
 * @brief InspectorとJSONで共通に扱う真偽値Propertyを登録する
 * @param key JSONに使用するキー
 * @param label Inspectorに表示する名前
 * @param value 設定値への参照
 * @param flags Inspector表示・永続化・読み取り専用の用途指定
 */
void PropertyRegistry::RegisterBool(std::string key, std::string label, bool& value, PropertyFlags flags)
{
	bool* valuePointer = &value;
	ComponentProperty property;
	property.key = key;
	property.type = PropertyType::Bool;
	property.flags = flags;
	property.drawDebug = [this, key, valuePointer, label]
	{
		if (ImGui::Checkbox(label.c_str(), valuePointer)) NotifyUserEdited(key);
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
 * @param flags Inspector表示・永続化・読み取り専用の用途指定
 */
void PropertyRegistry::RegisterString(std::string key, std::string label, std::string& value, PropertyFlags flags)
{
	std::string* valuePointer = &value;
	ComponentProperty property;
	property.key = key;
	property.type = PropertyType::String;
	property.flags = flags;
	property.drawDebug = [this, key, valuePointer, label]
	{
		char buffer[256]{};
		strncpy_s(buffer, valuePointer->c_str(), _TRUNCATE);
		if (ImGui::InputText(label.c_str(), buffer, sizeof(buffer)))
		{
			*valuePointer = buffer;
			NotifyUserEdited(key);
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
 * @param flags Inspector表示・永続化・読み取り専用の用途指定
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
	DirectX::SimpleMath::Vector3* valuePointer = &value;
	const bool hasRange = minimum < maximum;
	ComponentProperty property;
	property.key = key;
	property.type = PropertyType::Vector3;
	property.flags = flags;
	property.minimum = minimum;
	property.maximum = maximum;
	property.drawDebug = [this, key, valuePointer, label, speed, minimum, maximum, hasRange]
	{
		if (ImGui::DragFloat3(
			label.c_str(),
			&valuePointer->x,
			speed,
			hasRange ? minimum : 0.0f,
			hasRange ? maximum : 0.0f))
		{
			ClampPropertyValue(*valuePointer, minimum, maximum);
			NotifyUserEdited(key);
		}
	};
	property.load = [valuePointer, key, minimum, maximum, hasRange](const nlohmann::json& json)
	{
		if (json.contains(key) && TryReadVector3(json[key], *valuePointer) && hasRange)
		{
			ClampPropertyValue(*valuePointer, minimum, maximum);
		}
	};
	property.save = [valuePointer, key](nlohmann::json& json)
	{
		json[key] = SaveVector3(*valuePointer);
	};
	mProperties.emplace_back(std::move(property));
}

/**
 * @brief RGB色をInspectorで編集し、Vector3形式でJSONへ保存するPropertyを登録する
 * @param key JSONに使用するキー
 * @param label Inspectorに表示する名前
 * @param value RGB値への参照
 * @param minimum 各色成分の最小値
 * @param maximum 各色成分の最大値
 * @param flags Inspector表示・永続化・読み取り専用の用途指定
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
	property.key = key;
	property.type = PropertyType::Color3;
	property.flags = flags;
	property.minimum = minimum;
	property.maximum = maximum;
	property.drawDebug = [this, key, valuePointer, label, minimum, maximum]
	{
		if (ImGui::ColorEdit3(label.c_str(), &valuePointer->x))
		{
			ClampPropertyValue(*valuePointer, minimum, maximum);
			NotifyUserEdited(key);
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
	int* valuePointer = &value;
	const bool hasRange = minimum < maximum;
	ComponentProperty property;
	property.key = key;
	property.type = PropertyType::Int;
	property.flags = flags;
	property.minimum = minimum;
	property.maximum = maximum;
	property.drawDebug = [this, key, valuePointer, label, speed, minimum, maximum, hasRange]
	{
		// 表示だけではRuntime値を補正せず、利用者が編集したときだけ制約を適用する。
		if (ImGui::DragInt(
			label.c_str(),
			valuePointer,
			speed,
			hasRange ? minimum : 0,
			hasRange ? maximum : 0))
		{
			if (hasRange) *valuePointer = std::clamp(*valuePointer, minimum, maximum);
			NotifyUserEdited(key);
		}
	};
	property.load = [valuePointer, key, minimum, maximum, hasRange](const nlohmann::json& json)
	{
		if (json.contains(key) && json[key].is_number_integer())
		{
			*valuePointer = json[key].get<int>();
			if (hasRange)
			{
				*valuePointer = std::clamp(*valuePointer, minimum, maximum);
			}
		}
	};
	property.save = [valuePointer, key](nlohmann::json& json)
	{
		json[key] = *valuePointer;
	};
	mProperties.emplace_back(std::move(property));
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
	DirectX::SimpleMath::Vector2* valuePointer = &value;
	const bool hasRange = minimum < maximum;
	ComponentProperty property;
	property.key = key;
	property.type = PropertyType::Vector2;
	property.flags = flags;
	property.minimum = minimum;
	property.maximum = maximum;
	property.drawDebug = [this, key, valuePointer, label, speed, minimum, maximum, hasRange]
	{
		if (ImGui::DragFloat2(
			label.c_str(),
			&valuePointer->x,
			speed,
			hasRange ? minimum : 0.0f,
			hasRange ? maximum : 0.0f))
		{
			ClampPropertyValue(*valuePointer, minimum, maximum);
			NotifyUserEdited(key);
		}
	};
	property.load = [valuePointer, key, minimum, maximum, hasRange](const nlohmann::json& json)
	{
		if (json.contains(key) && TryReadVector2(json[key], *valuePointer) && hasRange)
		{
			ClampPropertyValue(*valuePointer, minimum, maximum);
		}
	};
	property.save = [valuePointer, key](nlohmann::json& json)
	{
		json[key] = SaveVector2(*valuePointer);
	};
	mProperties.emplace_back(std::move(property));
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
	auto* valuePointer = &value;
	ComponentProperty property;
	property.key = key;
	property.type = PropertyType::Color4;
	property.flags = flags;
	property.drawDebug = [this, key, valuePointer, label]
	{
		if (ImGui::ColorEdit4(label.c_str(), &valuePointer->x)) NotifyUserEdited(key);
	};
	property.load = [valuePointer, key](const nlohmann::json& json)
	{
		if (!json.contains(key)) return;
		const auto& color = json[key];
		if (color.is_array() && color.size() == 4)
		{
			for (const auto& channel : color)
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
 * @param usage 永続化する参照か実行時専用の役割かの用途
 * @param flags Inspector表示・永続化・読み取り専用の用途指定
 */
void PropertyRegistry::RegisterGameObjectProperty(
	std::string key,
	std::string label,
	GameObjectReference& reference,
	PropertyFlags flags, ReferenceUsage usage)
{
	GameObjectReference* referencePointer = &reference;
	ComponentProperty property;
	property.key = key;
	property.type = PropertyType::GameObjectReference;
	property.flags = flags;
	property.referenceUsage = usage;
	if (usage == ReferenceUsage::RuntimeOnly) property.policy = PrefabOverridePolicy::RuntimeOnly;
	property.drawDebug = [this, key, referencePointer, label]
	{
		if (referencePointer->DebugGUI(label.c_str())) NotifyUserEdited(key);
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
