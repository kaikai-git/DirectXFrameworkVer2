#include "Component/Gimmick/GrandfatherClock.h"
#include "ComponentFactory.h"
#include "Component/Item/ItemComponent.h"
#include "Asset/AssetRegistry.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "SoundEventSystem.h"
#include "Transform.h"
#include "Prefab/PrefabUtility.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>

/**
 * @brief 古時計の状態が期待どおりでない場合にテストを失敗させる
 * @param condition 成功条件
 * @param message 失敗時に表示する内容
 */
static void Require(bool condition, const char* message)
{
	if (!condition)
	{
		throw std::runtime_error(message);
	}
}

/**
 * @brief 分針の取り付け・拒否・保存状態の初期表示を音声再生なしで検証する
 * @return すべて成功した場合は0、それ以外は1
 */
int main()
{
	const auto originalDirectory = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		ComponentFactory::RegisterComponents();
		const auto fixture = originalDirectory.parent_path() / "x64" / "GrandfatherClockTests" / "fixture";
		std::filesystem::create_directories(fixture);
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(TITLE);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "Test scene must exist");

		GameObject* clockObject = GameObject::Instantiate("Clock");
		GameObject* installedHand = GameObject::Instantiate("InstalledMinuteHand");
		installedHand->GetTransform()->SetParent(clockObject->GetTransform(), false);
		GrandfatherClock* clock = clockObject->AddComponent<GrandfatherClock>();
		clock->LoadComponent({ { "InstalledHandObject", installedHand->GetUUID() }, { "IsHandInstalled", false } });

		GameObject* completedClockObject = GameObject::Instantiate("CompletedClock");
		GameObject* completedHand = GameObject::Instantiate("CompletedHand");
		completedHand->GetTransform()->SetParent(completedClockObject->GetTransform(), false);
		completedHand->SetActive(false);
		GrandfatherClock* completedClock = completedClockObject->AddComponent<GrandfatherClock>();
		completedClock->LoadComponent({ { "InstalledHandObject", completedHand->GetUUID() }, { "IsHandInstalled", true } });

		GameObject* itemObject = GameObject::Instantiate("MinuteHandItem");
		ItemComponent* minuteHand = itemObject->AddComponent<ItemComponent>();
		minuteHand->LoadComponent({ { "ItemId", "clock_minute_hand" }, { "ConsumeOnSuccessfulUse", true } });
		GameObject* wrongItemObject = GameObject::Instantiate("OtherItem");
		ItemComponent* wrongItem = wrongItemObject->AddComponent<ItemComponent>();
		wrongItem->LoadComponent({ { "ItemId", "other_item" } });
		scene->UpdateEditor(0.0f);

		Require(!installedHand->GetActive(), "Uninstalled hand must start hidden");
		Require(completedHand->GetActive(), "Preinstalled hand must be visible at StartEditor");
		Require(clock->SaveComponent().at("InstalledHandObject") == installedHand->GetUUID(),
			"Installed hand reference must be saved by UUID");
		const SoundData& chime = SoundDataBase::GetInstance().GetDefinition(SE_LABEL::CLOCK_CHIME);
		Require(chime.assetKey == "SE_Clock" && !chime.loop && !chime.affectsGameplay &&
			chime.baseVolume == 1.0f && chime.maxDistance == 20.0f,
			"Clock sound must be a non-gameplay one-shot using the WAV asset");

		ItemUseContext context{};
		context.target = clockObject;
		Require(clock->OnItemUsed(*wrongItem, context) == ItemUseResult::Failed,
			"Another item must be rejected");
		Require(!installedHand->GetActive() && !clock->SaveComponent().at("IsHandInstalled").get<bool>(),
			"Rejected item must not change the clock");
		Require(clock->OnItemUsed(*minuteHand, context) == ItemUseResult::Succeeded,
			"Minute hand must install successfully");
		Require(installedHand->GetActive() && clock->SaveComponent().at("IsHandInstalled").get<bool>(),
			"Successful installation must display and save the hand");
		Require(clock->OnItemUsed(*minuteHand, context) == ItemUseResult::Failed,
			"An installed clock must reject another hand");
		SoundEventSystem::GetInstance().Clear();

		clock->LoadComponent({ { "InstalledHandObject", installedHand->GetUUID() }, { "IsHandInstalled", false } });
		clock->StartEditor();
		Require(minuteHand->Use(context) == ItemUseResult::Consumed,
			"Successful use must consume the configured quest item");
		SoundEventSystem::GetInstance().Clear();
		completedHand->SetActive(false);
		completedClock->StartRuntime();
		Require(completedHand->GetActive(), "Preinstalled hand must be visible at StartRuntime");

		// 保存済みプレハブを読み直し、参照の付け替え後も実際の分針を消費できることを確かめる。
		std::filesystem::current_path(originalDirectory);
		GameObject* savedClockObject = PrefabUtility::InstantiatePrefab("GrandfatherClock_v04");
		GameObject* savedItemObject = PrefabUtility::InstantiatePrefab("ClockMinuteHand_v04");
		Require(savedClockObject && savedItemObject, "Saved clock prefabs must instantiate");
		scene->StartEditor();
		GrandfatherClock* savedClock = savedClockObject->GetComponent<GrandfatherClock>();
		ItemComponent* savedItem = savedItemObject->GetComponent<ItemComponent>();
		Require(savedClock && savedItem && savedClockObject->GetLayer() == Layer::Interactable,
			"Saved clock must be an interactable item target");
		const std::string handUuid = savedClock->SaveComponent().at("InstalledHandObject").get<std::string>();
		GameObject* savedHand = scene->FindGameObjectByUUID(handUuid);
		Require(savedHand && !savedHand->GetActive(), "Saved clock must have a hidden installed hand");
		ItemUseContext savedContext{};
		savedContext.target = savedClockObject;
		Require(savedItem->Use(savedContext) == ItemUseResult::Consumed && savedHand->GetActive(),
			"Saved minute-hand prefab must install and be consumed");
		SoundEventSystem::GetInstance().Clear();
		AssetRegistry::GetInstance().Initialize("assets");
		Require(!AssetRegistry::GetInstance().GetModelPath("clock_v04_MissingMinuteHand_GEO").empty() &&
			!AssetRegistry::GetInstance().GetModelPath("clock_v04_MinuteHand_GEO").empty() &&
			!AssetRegistry::GetInstance().GetSoundPath("SE_Clock").empty(),
			"Clock models and sound must be registered assets");

		manager.Shutdown();
		std::filesystem::current_path(originalDirectory);
		std::cout << "GrandfatherClockTests passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		SoundEventSystem::GetInstance().Clear();
		manager.Shutdown();
		std::filesystem::current_path(originalDirectory);
		std::cerr << "GrandfatherClockTests failed: " << error.what() << '\n';
		return 1;
	}
}
