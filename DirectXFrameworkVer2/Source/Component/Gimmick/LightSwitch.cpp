#include "LightSwitch.h"

#include "GameObject.h"
#include "LightCircuit.h"
#include "SceneManager.h"
#include "SoundEmitRequest.h"
#include "SoundEventSystem.h"
#include "Transform.h"
#include <iostream>

LightSwitch::LightSwitch(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("ButtonObject", "Button Object", mButtonObject);
	RegisterVector3Property("ButtonOnRotation", "Button On Rotation", mButtonOnRotation, 1.0f);
	RegisterVector3Property("ButtonOffRotation", "Button Off Rotation", mButtonOffRotation, 1.0f);
}

void LightSwitch::OnInteracted()
{
	// PlayerDetectorはComponentのEnableを見ずに呼ぶため、無効なスイッチはここで反応させない。
	if (!GetEnable())
	{
		return;
	}

	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	if (!scene)
	{
		return;
	}

	// 回路に入っていないスイッチでも押した手応えが分かるよう、切り替え結果に関係なく押すたびに1回鳴らす。
	// SoundEventSystem経由にしておき、SoundDatabase.jsonでAffectsGameplayを有効にした場合は、
	// スイッチの位置からの距離減衰と敵の聴覚への通知も行われるようにする。
	SoundEmitRequest clickSound{};
	clickSound.seLabel = SE_LABEL::LIGHT_SWITCH;
	clickSound.source = mOwner;
	if (mTransform)
	{
		clickSound.position = mTransform->GetWorldPosition();
	}
	SoundEventSystem::GetInstance().Emit(clickSound);

	// スイッチ側に回路の参照を持たせるとプレハブ更新で失われるため、押されたときに自分を含む回路を探す。
	// 探すのは調べる操作のときだけなので、毎フレームの負荷にはならない。
	bool hasCircuit = false;
	for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
	{
		if (!object || !object->GetActive())
		{
			continue;
		}

		for (const auto& component : object->components)
		{
			auto* circuit = dynamic_cast<LightCircuit*>(component.get());
			if (!circuit || !circuit->GetEnable() || !circuit->ContainsSwitch(mOwner))
			{
				continue;
			}

			circuit->Toggle();
			hasCircuit = true;
		}
	}

	if (!hasCircuit)
	{
		std::cerr << "LightSwitch: " << mOwner->GetName() << " is not registered in any LightCircuit." << std::endl;
	}
}

void LightSwitch::SetButtonOn(bool isOn)
{
	GameObject* button = mButtonObject.Get();
	if (!button)
	{
		return;
	}

	if (Transform* buttonTransform = button->GetTransform())
	{
		buttonTransform->SetLocalRotation(isOn ? mButtonOnRotation : mButtonOffRotation);
	}
}
