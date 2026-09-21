#include "Component.h"
#include "GameObject.h"
#include "imgui.h"
#include <algorithm>
#include <cstring>

namespace
{
	float ClampPropertyValue(float value, float minimum, float maximum)
	{
		return minimum < maximum ? std::clamp(value, minimum, maximum) : value;
	}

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
}
Component::Component(GameObject* owner, const int& updateOrder)
{
	mOwner = owner;
	mUpdateOrder = updateOrder;
}

Component::~Component()
{
	//mOwner->RemoveComponent(this);

}

void Component::Awake()
{

}

void Component::Start()
{

}


void Component::Update(float deltaTime)
{

}


void Component::Draw(Renderer* renderer)
{

}

void Component::DrawDebug(Renderer* renderer)
{

}


void Component::DebugComponent()
{
#ifdef _DEBUG
	// ComponentごとにIDを分け、同じ表示名のPropertyが別の入力項目と衝突しないようにする。
	ImGui::SetNextItemOpen(true, ImGuiCond_Once);
	ImGui::PushID(this);

	if (ImGui::TreeNode(GetTypeName()))
	{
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
			ImGui::EndDisabled();
			ImGui::PopID();
		}

		ImGui::TreePop();
	}
	ImGui::PopID();

#endif // DEBUG

}

nlohmann::json Component::SaveComponent()
{
	nlohmann::json compJson = nlohmann::json::object();
	for (const ComponentProperty& property : mProperties)
	{
		if (HasFlag(property.flags, PropertyFlags::Serialize) && property.save)
		{
			property.save(compJson);
		}
	}

	return compJson; 
}

void Component::LoadComponent(const nlohmann::json& compJson)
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
void Component::RegisterFloatProperty(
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
	property.flags = flags;
	property.drawDebug = [valuePointer, label, speed, minimum, maximum, hasRange]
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
void Component::RegisterBoolProperty(std::string key, std::string label, bool& value, PropertyFlags flags)
{
	bool* valuePointer = &value;
	ComponentProperty property;
	property.flags = flags;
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
 * @param flags Inspector表示・永続化・読み取り専用の用途指定
 */
void Component::RegisterStringProperty(std::string key, std::string label, std::string& value, PropertyFlags flags)
{
	std::string* valuePointer = &value;
	ComponentProperty property;
	property.flags = flags;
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
 * @param flags Inspector表示・永続化・読み取り専用の用途指定
 */
void Component::RegisterVector3Property(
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
	property.flags = flags;
	property.drawDebug = [valuePointer, label, speed, minimum, maximum, hasRange]
	{
		if (ImGui::DragFloat3(
			label.c_str(),
			&valuePointer->x,
			speed,
			hasRange ? minimum : 0.0f,
			hasRange ? maximum : 0.0f))
		{
			ClampPropertyValue(*valuePointer, minimum, maximum);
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
 */
void Component::RegisterColor3Property(
	std::string key,
	std::string label,
	DirectX::SimpleMath::Vector3& value,
	float minimum,
	float maximum,
	PropertyFlags flags)
{
	DirectX::SimpleMath::Vector3* valuePointer = &value;
	ComponentProperty property;
	property.flags = flags;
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
	property.save = [valuePointer, key](nlohmann::json& json)
	{
		json[key] = SaveVector3(*valuePointer);
	};
	mProperties.emplace_back(std::move(property));
}
