#include "LightSwitch.h"

#include "BoxCollider.h"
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

	// スイッチの大きさや取り付け位置に合わせて、プレハブごとにマーカーの見た目を調整できるようにする。
	RegisterBoolProperty("ShowMarker", "Show Marker", mShowMarker);
	RegisterFloatProperty("MarkerSize", "Marker Size", mMarkerSize, 0.05f, 0.1f, 20.0f);
	RegisterVector3Property("MarkerOffset", "Marker Offset", mMarkerOffset, 0.05f);
}

DirectX::SimpleMath::Vector3 LightSwitch::GetMarkerPosition() const
{
	DirectX::SimpleMath::Vector3 center;
	DirectX::SimpleMath::Vector3 top;
	GetMarkerAnchor(center, top);
	// 壁の向きによらずマーカーと案内が常に真上へ出るよう、オフセットはワールド空間で加える。
	return top + mMarkerOffset;
}

DirectX::SimpleMath::Vector3 LightSwitch::GetShapeCenter() const
{
	DirectX::SimpleMath::Vector3 center;
	DirectX::SimpleMath::Vector3 top;
	GetMarkerAnchor(center, top);
	return center;
}

void LightSwitch::GetMarkerAnchor(DirectX::SimpleMath::Vector3& outCenter, DirectX::SimpleMath::Vector3& outTop) const
{
	const DirectX::SimpleMath::Vector3 pivot = mTransform ? mTransform->GetWorldPosition() : DirectX::SimpleMath::Vector3::Zero;
	outCenter = pivot;
	outTop = pivot;

	// 調べる操作の照準が当たるBoxColliderの形状から位置を決め、見た目と判定の位置をそろえる。
	const BoxCollider* box = mOwner ? mOwner->GetComponent<BoxCollider>() : nullptr;
	if (!box)
	{
		return;
	}

	box->GetWorldCenterAndTop(outCenter, outTop);
}

void LightSwitch::OnInteracted()
{
	// PlayerDetectorはComponentのEnableを見ずに呼ぶため、無効なスイッチはここで反応させない。
	if (!IsEnabled())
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
	clickSound.seLabel = SELabel::LightSwitch;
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
		if (!object || !object->IsActive())
		{
			continue;
		}

		for (const auto& component : object->mComponents)
		{
			auto* circuit = dynamic_cast<LightCircuit*>(component.get());
			if (!circuit || !circuit->IsEnabled() || !circuit->ContainsSwitch(mOwner))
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
