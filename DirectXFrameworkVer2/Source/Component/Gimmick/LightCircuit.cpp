#include "LightCircuit.h"

#include "GameObject.h"
#include "LightComponent.h"
#include "LightSwitch.h"
#include <imgui.h>
#include <string>

namespace
{
	/**
	 * @brief 指定したオブジェクトとその子孫にあるLightComponentの有効状態をそろえる
	 * @param object 起点のGameObject
	 * @param enabled ライトを点ける場合true
	 */
	void SetLightsEnabled(GameObject* object, bool enabled)
	{
		if (!object)
		{
			return;
		}

		for (const auto& component : object->mComponents)
		{
			if (auto* light = dynamic_cast<LightComponent*>(component.get()))
			{
				// LightManagerは無効なライトを描画と照度判定の両方から外すため、有効状態だけで点灯を表せる。
				light->SetEnabled(enabled);
			}
		}

		// ランプのプレハブでは光源が子にあるため、ルートを指定しても点灯できるよう子孫までたどる。
		for (GameObject* child : object->GetChildren())
		{
			SetLightsEnabled(child, enabled);
		}
	}

	/**
	 * @brief 指定したオブジェクトとその子孫にあるスイッチのボタンを、点灯状態の向きにそろえる
	 * @param object 起点のGameObject
	 * @param isOn 点灯している場合true
	 */
	void SetSwitchButtonsOn(GameObject* object, bool isOn)
	{
		if (!object)
		{
			return;
		}

		if (LightSwitch* lightSwitch = object->GetComponent<LightSwitch>())
		{
			lightSwitch->SetButtonOn(isOn);
		}

		for (GameObject* child : object->GetChildren())
		{
			SetSwitchButtonsOn(child, isOn);
		}
	}
}

LightCircuit::LightCircuit(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterBoolProperty("IsOn", "Is On", mIsOn);
	RegisterBoolProperty("CollectChildren", "Collect Children", mCollectChildren);
	RegisterCustomProperty(
		PropertyFlags::Default,
		[this]
		{
			GameObjectReferenceList::DrawGUI("Switches", mSwitches);
			GameObjectReferenceList::DrawGUI("Lights", mLights);
		},
		[this](const nlohmann::json& json)
		{
			GameObjectReferenceList::Load(json, "Switches", mSwitches);
			GameObjectReferenceList::Load(json, "Lights", mLights);
		},
		[this](nlohmann::json& json)
		{
			GameObjectReferenceList::Save(json, "Switches", mSwitches);
			GameObjectReferenceList::Save(json, "Lights", mLights);
		});
}

void LightCircuit::StartEditor()
{
	Apply();
}

void LightCircuit::StartRuntime()
{
	Apply();
	// シーンを読み込んだ直後は、回路より後に開始されるランプの子の親子関係がまだ解決されておらず、
	// 子にある光源へ届かないことがある。全オブジェクトの開始後になる最初の更新で反映し直す。
	mNeedsRuntimeApply = true;
}

void LightCircuit::UpdateRuntime(float)
{
	if (!mNeedsRuntimeApply)
	{
		return;
	}

	mNeedsRuntimeApply = false;
	Apply();
}

void LightCircuit::UpdateEditor(float)
{
	// Inspectorで初期状態や紐付けを変えたときに、Playしなくても結果を確認できるようにする。
	// シーン読み込み直後のStartEditorでは子の親子関係が未解決のことがあるため、その反映漏れもここで補う。
	Apply();
}

void LightCircuit::SetOn(bool isOn)
{
	mIsOn = isOn;
	Apply();
}

bool LightCircuit::ContainsSwitch(const GameObject* switchObject) const
{
	if (!switchObject)
	{
		return false;
	}

	// 参照先をシーンから探さず、保存しているUUIDだけで比べて判定を軽くする。
	const std::string& uuid = switchObject->GetUUID();
	for (const GameObjectReference& reference : mSwitches)
	{
		if (reference.GetUUID() == uuid)
		{
			return true;
		}
	}

	// プレハブ内のスイッチはUUIDがインスタンスごとに変わるため、参照ではなく親子関係で回路の一員と判定する。
	if (mCollectChildren)
	{
		for (const GameObject* current = switchObject->GetParent(); current; current = current->GetParent())
		{
			if (current == mOwner)
			{
				return true;
			}
		}
	}
	return false;
}

void LightCircuit::Apply()
{
	// 子孫のスイッチとライトは、回路のオブジェクトを起点にまとめて切り替える。
	if (mCollectChildren)
	{
		for (GameObject* child : mOwner->GetChildren())
		{
			SetLightsEnabled(child, mIsOn);
			SetSwitchButtonsOn(child, mIsOn);
		}
	}

	for (const GameObjectReference& reference : mLights)
	{
		SetLightsEnabled(reference.Get(), mIsOn);
	}

	// 回路内のどのスイッチで切り替えても、すべてのスイッチのボタンが同じ向きになるようにそろえる。
	for (const GameObjectReference& reference : mSwitches)
	{
		SetSwitchButtonsOn(reference.Get(), mIsOn);
	}
}
