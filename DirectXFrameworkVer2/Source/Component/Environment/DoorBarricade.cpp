#include "DoorBarricade.h"

#include "Component/Item/ItemComponent.h"
#include "Component/Player/PlayerInventory.h"
#include "DoorBehaviour.h"
#include "GameObject.h"
#include "Prefab/PrefabInstance.h"
#include "Prefab/PrefabUtility.h"
#include "SceneManager.h"
#include "SoundManager.h"
#include "Transform.h"
#include <imgui.h>
#include <algorithm>
#include <cstddef>
#include <iostream>

namespace
{
	const char* const PlankPrefabName = "WoodPlankPrefab";	//板として生成するプレハブ
	constexpr int MaxPlankCount = 8;						//ドアに収まる板の枚数の上限
	constexpr float MinPryDuration = 0.1f;					//0秒での除算を避けるための、調べる秒数の下限
}

DoorBarricade::DoorBarricade(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// プロジェクトに/utf-8指定が無く、通常の文字列リテラルはCP932になるため、UTF-8として明示する。
	mPromptName = reinterpret_cast<const char*>(u8"打ち付けられた板");

	RegisterIntProperty("PlankCount", "Plank Count", mPlankCount, 1.0f, 1, MaxPlankCount);
	RegisterFloatProperty("PryDuration", "Pry Duration", mPryDuration, 0.1f, MinPryDuration, 120.0f);
	RegisterStringProperty("RequiredItemId", "Required Item Id", mRequiredItemId);
	RegisterStringProperty("PromptName", "Prompt Name", mPromptName);
	RegisterVector3Property("PlankLayoutCenter", "Plank Layout Center", mPlankLayoutCenter);
	RegisterFloatProperty("PlankLayoutHeight", "Plank Layout Height", mPlankLayoutHeight, 0.01f, 0.0f, 20.0f);
	RegisterFloatProperty("PlankTiltDegrees", "Plank Tilt Degrees", mPlankTiltDegrees, 0.1f, -45.0f, 45.0f);

	RegisterCustomProperty(PropertyFlags::Default,
		[this]
		{
			// 手作業で動かした板を枚数変更のたびに崩さないよう、並べ直しはボタンを押した場合だけ行う。
			if (ImGui::Button("Reset Plank Layout"))
			{
				std::vector<GameObject*> planks;
				for (const GameObjectReference& reference : mPlanks)
				{
					if (GameObject* plank = reference.Get())
					{
						planks.push_back(plank);
					}
				}
				ArrangePlanks(planks);
			}
		},
		[this](const nlohmann::json& json)
		{
			// キーが無い場合は現在の板を保持し、Propertyだけの部分的な読み込みで板を失わないようにする。
			if (!json.contains("Planks") || !json["Planks"].is_array())
			{
				return;
			}
			mPlanks.clear();
			for (const auto& uuidJson : json["Planks"])
			{
				GameObjectReference reference;
				// 読み込み時は板が未生成の場合があるため、使用時に解決するUUIDだけを保持する。
				reference.SetUUID(uuidJson.is_string() ? uuidJson.get<std::string>() : std::string{});
				mPlanks.push_back(reference);
			}
		},
		[this](nlohmann::json& json)
		{
			nlohmann::json uuids = nlohmann::json::array();
			for (const GameObjectReference& reference : mPlanks)
			{
				uuids.push_back(reference.GetUUID());
			}
			json["Planks"] = uuids;
		});

	// 進行はPlayごとに最初からやり直すため、確認専用としシーンには保存しない。
	constexpr PropertyFlags RuntimeFlags = PropertyFlags::Debug | PropertyFlags::ReadOnly;
	RegisterFloatProperty("ElapsedTime", "Elapsed Time", mElapsedTime, 0.01f, 0.0f, 0.0f, RuntimeFlags);
	RegisterIntProperty("RemovedPlankCount", "Removed Plank Count", mRemovedPlankCount, 1.0f, 0, 0, RuntimeFlags);
	RegisterBoolProperty("IsCleared", "Cleared", mIsCleared, RuntimeFlags);
}

void DoorBarricade::StartRuntime()
{
	if (mOwner->GetLayer() != Layer::Interactable)
	{
		// ドアをGUIから組み立てた場合も、調査用レイの対象レイヤーへ自動的に登録する。
		mOwner->SetLayer(Layer::Interactable);
	}

	// Edit中に一度も更新されずにPlayへ入ったシーンでも、板がそろった状態で始める。
	SyncPlanks();

	mElapsedTime = 0.0f;
	mRemovedPlankCount = 0;
	mIsCleared = false;
	mIsHoldRequested = false;

	for (const GameObjectReference& reference : mPlanks)
	{
		// Play中に保存したシーンでは外した板が非表示のまま残るため、残量と見た目をそろえる。
		if (GameObject* plank = reference.Get())
		{
			plank->SetActive(true);
		}
	}

	if (DoorBehaviour* door = mOwner->GetComponent<DoorBehaviour>())
	{
		// StartRuntimeは無効なComponentでも呼ばれるため、無効なら封鎖せずドアを通常どおり動かせるようにする。
		door->SetLocked(mIsEnabled);
	}
}

void DoorBarricade::UpdateRuntime(float deltaTime)
{
	// OnInteractingは調査レイが当たっている間しか呼ばれず、視線を外すと終了通知も届かない。
	// 記録を毎回消費することで、終了通知の有無によらず調べていないフレームには進行しない。
	const bool isHoldRequested = mIsHoldRequested;
	mIsHoldRequested = false;
	if (isHoldRequested && !mIsCleared)
	{
		AdvanceProgress(deltaTime);
	}
}

void DoorBarricade::UpdateEditor(float)
{
	// Pause中も呼ばれるが、進行中に板を作り直すと外した板の状態が失われるためEdit中に限定する。
	if (SceneManager::GetInstance().IsEditMode())
	{
		SyncPlanks();
	}
}

void DoorBarricade::OnInteractStart(GameObject*)
{
	// 進行はOnInteractingだけで扱うため、押し始めに固有の処理は無い
}

void DoorBarricade::OnInteracting(GameObject* interactor)
{
	// 経過時間はここへ届かないため、進行はUpdateRuntimeで進める。
	if (CanHoldProgress(interactor))
	{
		mIsHoldRequested = true;
	}
}

void DoorBarricade::OnInteractEnd(GameObject*)
{
	mIsHoldRequested = false;
}

bool DoorBarricade::CanHoldProgress(const GameObject* interactor) const
{
	return !mIsCleared && IsHoldingRequiredItem(interactor);
}

float DoorBarricade::GetRemainingRatio() const
{
	if (mIsCleared)
	{
		return 0.0f;
	}
	return 1.0f - std::clamp(mElapsedTime / (std::max)(mPryDuration, MinPryDuration), 0.0f, 1.0f);
}

void DoorBarricade::SyncPlanks()
{
	// 破棄予定のドアも同じフレームの更新は呼ばれる。板も破棄予定で見つからないため、ここで作り直すと
	// 解放されるドアを親に持つ板が残ってしまう。
	if (mOwner->IsDestroyed())
	{
		return;
	}

	std::vector<GameObject*> planks;
	planks.reserve(mPlanks.size());
	for (const GameObjectReference& reference : mPlanks)
	{
		// 階層から削除された板や、プレハブの更新で消えた板は参照先が見つからない。
		if (GameObject* plank = reference.Get())
		{
			planks.push_back(plank);
		}
	}

	// JSONから範囲外の枚数を読み込んだ場合も、ドアに収まる枚数へ収める。
	const std::size_t targetCount = static_cast<std::size_t>(std::clamp(mPlankCount, 1, MaxPlankCount));
	if (planks.size() == targetCount && mPlanks.size() == targetCount)
	{
		return;
	}

	while (planks.size() > targetCount)
	{
		planks.back()->Destroy();
		planks.pop_back();
	}
	while (planks.size() < targetCount)
	{
		GameObject* plank = CreatePlank();
		if (!plank)
		{
			break;
		}
		planks.push_back(plank);
	}

	mPlanks.clear();
	for (GameObject* plank : planks)
	{
		GameObjectReference reference;
		reference.Set(plank);
		mPlanks.push_back(reference);
	}

	// 枚数が変わると各板の区画も変わるため、重ならないよう全体を並べ直す。
	ArrangePlanks(planks);
}

GameObject* DoorBarricade::CreatePlank()
{
	if (mHasPlankCreationFailed)
	{
		return nullptr;
	}

	GameObject* plank = PrefabUtility::InstantiatePrefab(PlankPrefabName);
	if (!plank)
	{
		// 枚数がそろわない間は毎フレーム呼ばれるため、エラーの表示は一度だけにする。
		mHasPlankCreationFailed = true;
		std::cerr << "DoorBarricade: plank prefab could not be instantiated: " << PlankPrefabName << std::endl;
		return nullptr;
	}

	// プレハブのインスタンスを子に持つと、ドア側をプレハブとして保存・更新できなくなるため、紐付けを外す。
	plank->RemoveComponent(plank->GetComponent<PrefabInstance>());
	plank->GetTransform()->SetParent(mTransform, false);
	return plank;
}

void DoorBarricade::ArrangePlanks(const std::vector<GameObject*>& planks)
{
	const std::size_t plankCount = planks.size();
	for (std::size_t index = 0; index < plankCount; ++index)
	{
		// 範囲を枚数で等分した各区画の中央へ、上から順に置く。枚数によらず範囲内に均等に収まる。
		const float sectionRatio = (static_cast<float>(index) + 0.5f) / static_cast<float>(plankCount);
		const float localY = mPlankLayoutCenter.y + mPlankLayoutHeight * (0.5f - sectionRatio);

		// 傾きを1枚ごとに反転
		const float tilt = index % 2 == 0 ? mPlankTiltDegrees : -mPlankTiltDegrees;

		// 板のモデルは表が-Z向きなので、ドアの+Z側へ打ち付ける場合は半回転して、釘のある表を手前へ向ける。
		const float yaw = mPlankLayoutCenter.z > 0.0f ? 180.0f : 0.0f;

		Transform* transform = planks[index]->GetTransform();
		transform->SetLocalPosition(mPlankLayoutCenter.x, localY, mPlankLayoutCenter.z);
		transform->SetLocalRotation(0.0f, yaw, tilt);
		transform->SetLocalScale(1.0f, 1.0f, 1.0f);
	}
}

void DoorBarricade::AdvanceProgress(float deltaTime)
{
	const float duration = (std::max)(mPryDuration, MinPryDuration);
	mElapsedTime = (std::min)(mElapsedTime + deltaTime, duration);

	// 指定時間を板の枚数で等分し、区間を終えるごとに1枚外す。
	// 最後の区間の終わりは指定時間ちょうどなので、浮動小数の丸めで残らないよう到達時は全枚数とする。
	const int plankCount = static_cast<int>(mPlanks.size());
	const bool hasReachedDuration = mElapsedTime >= duration;
	const int targetRemovedCount = hasReachedDuration
		? plankCount
		: static_cast<int>(mElapsedTime / duration * static_cast<float>(plankCount));

	// 経過時間が長いフレームでも取りこぼさないよう、到達した枚数まで順に外す。
	while (mRemovedPlankCount < targetRemovedCount)
	{
		if (GameObject* plank = mPlanks[static_cast<std::size_t>(mRemovedPlankCount)].Get())
		{
			RemovePlank(plank);
		}
		++mRemovedPlankCount;
	}

	if (hasReachedDuration)
	{
		mIsCleared = true;
		if (DoorBehaviour* door = mOwner->GetComponent<DoorBehaviour>())
		{
			door->SetLocked(false);
		}
	}
}

void DoorBarricade::RemovePlank(GameObject* plank)
{

	SoundManager::GetInstance().PlaySE(SELabel::ItemDrop);

	// 破棄するとPlay中の保存やStartRuntimeで元に戻せないため、非表示にして当たり判定と描画から外す。
	plank->SetActive(false);
}

bool DoorBarricade::IsHoldingRequiredItem(const GameObject* interactor) const
{
	const PlayerInventory* inventory = interactor ? interactor->GetComponent<PlayerInventory>() : nullptr;
	const ItemComponent* item = inventory ? inventory->GetSelectedItem() : nullptr;
	// 所持しているだけでは足りず、選択して手に持っている必要がある。
	return item && item->IsHeld() && item->GetItemID() == mRequiredItemId;
}
