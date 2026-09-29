#include "Prefab/PrefabManager.h"
#include "Prefab/PrefabSerializer.h"
#include "Prefab/PrefabPath.h"
#include "ComponentFactory.h"
#include "Transform.h"
#include "Debugger.h"
#include "FirstPersonCamera.h"
#include "SceneCameraController.h"
#include "CameraComponent.h"
#include "WindowManager.h"
#include "LightComponent.h"
#include "BoxCollider.h"
#include "Component/Item/HealingItem.h"
#include "Component/Item/BottleItem.h"
#include "Asset/AssetRegistry.h"
#include "SoundDataBase.h"
#include "SoundManager.h"
#include "GameObject/GameObjectReference.h"
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <cmath>
#include <limits>

/** @brief 相互依存値・同型複数Component・内部参照・Lifecycleを実エンジンで観測する */
class PrefabProbe : public Component
{
	DECLARE_COMPONENT(PrefabProbe)
public:
	static inline bool reverseRegistration = false;
	float lower = 1.0f;
	float upper = 2.0f;
	float derived = 0.0f;
	int applyCount = 0;
	int awakeCount = 0;
	int editorCount = 0;
	int runtimeCount = 0;
	bool referenceReadyAtAwake = false;
	GameObjectReference target;
	GameObjectReference external;
	GameObjectReference runtimeRole;
	/** @brief 登録順を変えても同じ保存Keyと一括適用結果になるようにする @param owner 所有Object */
	explicit PrefabProbe(GameObject* owner) : Component(owner)
	{
		if (reverseRegistration)
		{
			RegisterFloatProperty("Upper", "Upper", upper);
			RegisterFloatProperty("Lower", "Lower", lower);
		}
		else
		{
			RegisterFloatProperty("Lower", "Lower", lower);
			RegisterFloatProperty("Upper", "Upper", upper);
		}
		RegisterGameObjectProperty("Target", "Target", target);
		RegisterGameObjectProperty("External", "External", external);
		RegisterGameObjectProperty("RuntimeRole", "RuntimeRole", runtimeRole, PropertyFlags::Default, ReferenceUsage::RuntimeOnly);
	}
	void Awake() override { ++awakeCount; referenceReadyAtAwake = target.GetUUID().empty() || target.Get() != nullptr; }
	void StartEditor() override { ++editorCount; }
	void StartRuntime() override { ++runtimeCount; }
	/** @brief 最終集合を検証し途中値のClampでLowerを失う不具合を検出する */
	bool ValidateProperties(const nlohmann::json& values, std::string& error) const override
	{
		if (values.value("Lower", lower) > values.value("Upper", upper)) { error = "LowerがUpperを超えています"; return false; }
		return true;
	}
	/** @brief 全値確定後の計算と呼出回数を記録する */
	void OnPropertiesApplied(const std::vector<std::string>& keys, PropertyUpdateSource source) override
	{
		derived = lower + upper;
		++applyCount;
	}
};

/** @brief 失敗箇所を実行結果として明確にする @param condition 成功条件 @param message 検証名 */
static void Require(bool condition, const std::string& message)
{
	if (!condition) throw std::runtime_error(message);
}

/** @brief 構造を変更せずAsset中の指定Componentを取得する @param asset Asset @param componentId 対象ID @return 対象データ */
static nlohmann::json& ComponentData(nlohmann::json& asset, const std::string& componentId)
{
	for (auto& object : asset["Objects"])
		for (auto& component : object["Components"])
			if (component["PrefabComponentId"] == componentId) return component;
	throw std::runtime_error("Component ID missing in asset");
}

/** @brief テストが作成した専用Sceneファイルから実際のSceneManagerで再ロードする @param manager 管理系 @param data 保存状態 */
static void ReloadScene(SceneManager& manager, const nlohmann::json& data)
{
	std::filesystem::create_directories("Json");
	std::ofstream stream("Json/TitleScene.json");
	stream << data.dump(2);
	stream.close();
	manager.RequestChangeScene(TITLE);
	manager.ApplyPendingChanges();
}

/** @brief ユーザー編集イベントを明示し値差分に頼らないOverrideを検証する @param probe 対象Component @param lower 下限値 @param upper 上限値 */
static void Edit(PrefabProbe& probe, float lower, float upper)
{
	probe.GetProperties().WriteValue("Lower", lower);
	probe.GetProperties().WriteValue("Upper", upper);
	probe.GetProperties().NotifyUserEdited("Lower");
	probe.GetProperties().NotifyUserEdited("Upper");
}

/**
 * @brief GPU描画なしでPrefab一覧と実体・MissingのInspectorのImGui構築を検証する
 * @param scene 表示対象Scene
 * @param object 選択Object。nullptrならMissing Recordを表示する
 * @param instanceId Missing時に選択するRecord
 */
static void DrawPrefabUI(Scene& scene, GameObject* object, const std::string& instanceId = {})
{
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1280, 720};
    io.DeltaTime = 1.0f / 60.0f;
    unsigned char* pixels = nullptr;
    int width = 0, height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    ImGui::NewFrame();
    PrefabManager::GetInstance().DrawWindow(object);
    ImGui::Begin("Prefab Inspector Test");
    if (object)
    {
        PrefabManager::GetInstance().DrawInspector(*object);
        object->DebugGameObject();
        for (const auto& component : object->components) component->GetProperties().DrawDebug();
    }
    else PrefabManager::GetInstance().DrawRecordInspector(scene, instanceId);
    ImGui::End();
    ImGui::Render();
    Require(ImGui::GetDrawData() != nullptr, "Prefab ImGui draw data");
    ImGui::DestroyContext();
}

/** @brief 実際のFactory・Scene・Property・ファイル置換でPrefab V1の保存と状態境界を検証する @return 成功なら0 */
int main()
{
	const auto project = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	PrefabManager& prefabs = PrefabManager::GetInstance();
	try
	{
		ComponentFactory::RegisterComponents();
		REGISTER_COMPONENT(PrefabProbe)
		AssetRegistry::GetInstance().Initialize((project / "assets").string());
		SoundDataBase::GetInstance().Initialize();
		SoundManager::GetInstance().SetMasterVolume(0.0f);
		// 既存Scene・Assetへ書き込まず、各実行で新しい専用領域を使う。
		const auto fixture = project.parent_path() / "x64" / "PrefabTests" / "fixture" / std::to_string(GetTickCount64());
		std::filesystem::create_directories(fixture);
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(TITLE);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		auto anchorOwned = std::make_unique<GameObject>();
		GameObject* anchor = anchorOwned.get();
		scene->Instantiate(std::move(anchorOwned));
		auto rootOwned = std::make_unique<GameObject>();
		GameObject* a = rootOwned.get();
		auto* probeA = a->AddComponent<PrefabProbe>();
		auto* duplicateA = a->AddComponent<PrefabProbe>();
		a->AddComponent<HealingItem>();
		a->AddComponent<BoxCollider>();
		auto* lightA = a->AddComponent<LightComponent>();
		auto childOwned = std::make_unique<GameObject>();
		GameObject* childA = childOwned.get();
		childA->SetActive(false);
		childA->GetTransform()->SetParent(a->GetTransform(), false);
		auto grandOwned = std::make_unique<GameObject>();
		GameObject* grandA = grandOwned.get();
		grandA->GetTransform()->SetParent(childA->GetTransform(), false);
		probeA->target.Set(grandA);
		probeA->external.Set(anchor);
		probeA->runtimeRole.Set(anchor);
		scene->Instantiate(std::move(childOwned));
		scene->Instantiate(std::move(grandOwned));
		scene->Instantiate(std::move(rootOwned));
		auto observerOwned = std::make_unique<GameObject>();
		GameObject* observer = observerOwned.get();
		observer->AddComponent<PrefabProbe>()->target.Set(grandA);
		scene->Instantiate(std::move(observerOwned));
		scene->UpdateEditor(0.0f);
		const auto uuidA = a->GetUUID(), childUuid = childA->GetUUID(), grandUuid = grandA->GetUUID();
		const auto anchorUuid = anchor->GetUUID(), observerUuid = observer->GetUUID();
		const std::string path = "assets/Prefabs/Bottle.prefab.json";
		Require(static_cast<bool>(prefabs.Create(*scene, *a, path)), "Create failed");
		const auto instanceA = a->GetPrefabInstanceId();
		const auto probeId = probeA->GetPrefabComponentId();
		const auto duplicateId = duplicateA->GetPrefabComponentId();
		const auto lightId = lightA->GetPrefabComponentId();
		Require(a->GetUUID() == uuidA && childA->GetUUID() == childUuid && grandA->GetUUID() == grandUuid, "Create changed Scene UUID");
		Require(probeId != duplicateId && probeA->awakeCount == 1 && probeA->editorCount == 1, "Create identity or lifecycle");
		Require(scene->prefabInstances.at(instanceA).overrides.size() == 1, "External reference was not captured");
		nlohmann::json asset;
		Require(static_cast<bool>(PrefabSerializer::Load(path, asset)), "Asset read");
		Require(!asset["Objects"][0].contains("Uuid"), "Asset leaked Scene UUID");
		Require(!ComponentData(asset, probeId).contains("RuntimeRole"), "RuntimeOnly reference saved");
		Require(ComponentData(asset, probeId)["External"]["ReferenceType"] == "None", "External reference leaked into asset");
        DrawPrefabUI(*scene, a);
		PrefabProbe::reverseRegistration = true;
		GameObject* b = nullptr;
		Require(static_cast<bool>(prefabs.Instantiate(*scene, path, &b)), "Instantiate failed");
		PrefabProbe::reverseRegistration = false;
		scene->UpdateEditor(0.0f);
		auto* probeB = b->GetComponent<PrefabProbe>();
		const auto uuidB = b->GetUUID(), instanceB = b->GetPrefabInstanceId();
		Require(uuidB != uuidA && instanceB != instanceA, "Instance identity collision");
		Require(probeB->target.Get() && probeB->target.Get() != grandA && probeB->referenceReadyAtAwake, "Internal references or Awake order");
		Require(b->GetChildren().size() == 1 && !b->GetChildren()[0]->GetSelfActive() && b->GetChildren()[0]->GetParent() == b, "Inactive hierarchy");
		Require(probeB->awakeCount == 1 && probeB->editorCount == 1, "Deferred lifecycle duplicated");
		Require(!prefabs.CanEditProperty(*a->GetTransform(), "ParentUUID") && prefabs.CanEditProperty(*a->GetTransform(), "Position"), "Property policy");
		a->GetTransform()->SetLocalPosition(10, 0, 0);
		a->GetTransform()->GetProperties().NotifyUserEdited("Position");
		Require(scene->prefabInstances.at(instanceA).overrides.size() == 1 && scene->prefabInstances.at(instanceA).rootPlacement["Position"]["x"] == 10, "Root Placement became Override");
		Edit(*probeA, 10, 20);
		Require(prefabs.HasOverride(*probeA, "Lower") && !prefabs.HasOverride(*duplicateA, "Lower"), "Duplicate component Override collision");
		Require(static_cast<bool>(prefabs.Apply(*scene, instanceA)), "Apply failed");
		Require(probeB->lower == 1 && probeB->upper == 2, "Apply updated another Instance");
		Require(scene->prefabInstances.at(instanceA).overrides.size() == 1, "Apply cleared external reference Override");
		probeA->applyCount = probeB->applyCount = 0;
		Require(static_cast<bool>(prefabs.Reload(*scene, path)), "Reload failed");
		Require(probeA->derived == 30 && probeB->derived == 30 && probeA->applyCount == 1 && probeB->applyCount == 1, "Batch order or Hook count");
		Require(probeA->awakeCount == 1 && probeA->editorCount == 1 && probeA->runtimeCount == 0, "Reload restarted lifecycle");
		Require(a->GetTransform()->GetLocalPosition().x == 10 && a->GetUUID() == uuidA, "Reload changed placement or UUID");
		Edit(*probeA, 10, 20);
		Require(prefabs.HasOverride(*probeA, "Lower"), "Equal-valued Override auto-cleared");
		Require(static_cast<bool>(prefabs.Revert(*scene, instanceA)), "Revert failed");
		Require(scene->prefabInstances.at(instanceA).overrides.empty() && probeA->external.Get() == nullptr && a->GetTransform()->GetLocalPosition().x == 10, "Revert state");

        // 同じGizmo確定経路で、親があるChildの座標と非操作項目の不変性を確認する。
        auto& debugger = Debugger::GetInstance();
        using Operation = Debugger::TransformGizmoOperation;
        auto* childTransform = childA->GetTransform();
        const auto originalRotation = childTransform->GetLocalRotation();
        const auto originalScale = childTransform->GetLocalScale();
        auto gizmoWorld = childTransform->GetWorldMatrix();
        gizmoWorld.Translation({16, 5, 9});
        Require(debugger.ApplyTransformGizmo(*childTransform, gizmoWorld, Operation::Translate), "Translate Gizmo failed");
        Require((childTransform->GetLocalPosition() - DirectX::SimpleMath::Vector3(6, 5, 9)).Length() < 0.0001f &&
            childTransform->GetLocalRotation() == originalRotation && childTransform->GetLocalScale() == originalScale, "Translate changed Rotation/Scale or used world as local");
        Require(prefabs.HasOverride(*childTransform, "Position") && !prefabs.HasOverride(*childTransform, "Rotation") &&
            !prefabs.HasOverride(*childTransform, "Scale"), "Translate Override keys");
        const auto translatedPosition = childTransform->GetLocalPosition();
        const auto desiredRotation = DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(0.3f, 0.2f, 0.1f);
        const auto rotatedLocal = DirectX::SimpleMath::Matrix::CreateFromQuaternion(desiredRotation) *
            DirectX::SimpleMath::Matrix::CreateTranslation(translatedPosition);
        Require(debugger.ApplyTransformGizmo(*childTransform, rotatedLocal * a->GetTransform()->GetWorldMatrix(), Operation::Rotate), "Rotate Gizmo failed");
        Require(childTransform->GetLocalPosition() == translatedPosition && childTransform->GetLocalScale() == originalScale &&
            prefabs.HasOverride(*childTransform, "Rotation") && !prefabs.HasOverride(*childTransform, "Scale"), "Rotate changed Position/Scale");
        const auto rotatedRotation = childTransform->GetLocalRotation();
        const auto scaledLocal = DirectX::SimpleMath::Matrix::CreateScale(2, 3, 4) *
            DirectX::SimpleMath::Matrix::CreateFromQuaternion(rotatedRotation) *
            DirectX::SimpleMath::Matrix::CreateTranslation(translatedPosition);
        Require(debugger.ApplyTransformGizmo(*childTransform, scaledLocal * a->GetTransform()->GetWorldMatrix(), Operation::Scale), "Scale Gizmo failed");
        Require(childTransform->GetLocalPosition() == translatedPosition && childTransform->GetLocalRotation() == rotatedRotation &&
            (childTransform->GetLocalScale() - DirectX::SimpleMath::Vector3(2, 3, 4)).Length() < 0.0001f &&
            prefabs.HasOverride(*childTransform, "Scale"), "Scale changed Position/Rotation");
        auto* rootTransform = a->GetTransform();
        const auto rootScale = rootTransform->GetLocalScale();
        const auto rootRotation = rootTransform->GetLocalRotation();
        auto rootGizmo = DirectX::SimpleMath::Matrix::CreateFromQuaternion(desiredRotation) *
            DirectX::SimpleMath::Matrix::CreateTranslation(rootTransform->GetLocalPosition());
        const auto overrideCount = scene->prefabInstances.at(instanceA).overrides.size();
        Require(debugger.ApplyTransformGizmo(*rootTransform, rootGizmo, Operation::Rotate) &&
            scene->prefabInstances.at(instanceA).overrides.size() == overrideCount &&
            rootTransform->GetLocalScale() == rootScale, "Root Rotation is not placement");
        rootTransform->SetLocalRotation(rootRotation);
        rootTransform->GetProperties().NotifyUserEdited("Rotation");
        rootGizmo = DirectX::SimpleMath::Matrix::CreateScale(2) * rootTransform->GetWorldMatrix();
        Require(debugger.ApplyTransformGizmo(*rootTransform, rootGizmo, Operation::Scale) &&
            prefabs.HasOverride(*rootTransform, "Scale") && rootTransform->GetLocalRotation() == rootRotation, "Root Scale is not Override");
        // 逆行列を作れない親では、TransformもRecordも変更せず終了する。
        rootTransform->SetLocalScale(0, 0, 0);
        const auto singularBefore = scene->SerializePlaySnapshot();
        Require(!debugger.ApplyTransformGizmo(*childTransform, scaledLocal, Operation::Translate) &&
            scene->SerializePlaySnapshot() == singularBefore, "Singular parent changed state");
        rootTransform->SetLocalScale(rootScale);
        Require(static_cast<bool>(prefabs.Revert(*scene, instanceA)), "Gizmo Revert");
        GameObject cameraOwner;
        auto* cameraContract = cameraOwner.AddComponent<FirstPersonCamera>();
        std::string cameraError;
        Require(!cameraContract->ValidateProperties({{"MinPitch", 20}, {"MaxPitch", 10}}, cameraError), "Invalid camera pitch pair accepted");
        auto& cameraValues = cameraContract->GetProperties();
        cameraValues.WriteValue("MinPitch", -20);
        cameraValues.WriteValue("MaxPitch", 20);
        Require(cameraContract->ValidateProperties({{"MinPitch", -20}, {"MaxPitch", 20}}, cameraError), "Valid camera pitch pair rejected");
		Require(static_cast<bool>(PrefabSerializer::Load(path, asset)), "Asset read after Apply");
		ComponentData(asset, lightId)["InnerAngleDegrees"] = 60.0f;
		ComponentData(asset, lightId)["OuterAngleDegrees"] = 90.0f;
		Require(static_cast<bool>(PrefabSerializer::SaveAtomic(path, asset)), "Light asset save");
		Require(static_cast<bool>(prefabs.Reload(*scene, path)), "Light Reload");
		Require(std::abs(lightA->GetLightData().innerConeCos - std::cos(DirectX::XMConvertToRadians(30.0f))) < 0.00001f, "Light derived data stale");
		// 解決不能Overrideは保持し、正常なPropertyを更新する。
		scene->prefabInstances.at(instanceA).overrides.push_back({ {"ObjectId", a->GetPrefabObjectId()}, {"ComponentId", probeId}, {"Property", "RemovedKey"}, {"Value", 1} });
		ComponentData(asset, probeId)["Lower"] = 11.0f;
		Require(static_cast<bool>(PrefabSerializer::SaveAtomic(path, asset)), "Changed asset save");
		Require(static_cast<bool>(prefabs.Reload(*scene, path)), "Invalid Override prevented Reload");
		Require(scene->prefabInstances.at(instanceA).invalidOverrides.size() == 1 && probeA->lower == 11 && probeB->lower == 11, "Invalid Override preservation");
		const auto goodAsset = asset;
		const auto beforeReload = scene->SerializePlaySnapshot();
		auto changed = asset;
		changed["Objects"][0]["Active"] = !changed["Objects"][0]["Active"].get<bool>();
		Require(static_cast<bool>(PrefabSerializer::SaveAtomic(path, changed)), "Basic data fixture");
		Require(!prefabs.Reload(*scene, path) && scene->SerializePlaySnapshot() == beforeReload, "Unsupported change partially applied");
		Require(static_cast<bool>(PrefabSerializer::SaveAtomic(path, goodAsset)), "Restore basic data fixture");
		changed = goodAsset;
		auto added = changed["Objects"][0];
		added["ObjectId"] = "additional-object";
		added["ParentObjectId"] = changed["RootObjectId"];
		for (auto& component : added["Components"]) component["PrefabComponentId"] = "additional-" + component["PrefabComponentId"].get<std::string>();
		changed["Objects"].push_back(added);
		Require(static_cast<bool>(PrefabSerializer::SaveAtomic(path, changed)), "Structure fixture");
		Require(!prefabs.Reload(*scene, path) && scene->SerializePlaySnapshot() == beforeReload, "Structural change partially applied");
		Require(static_cast<bool>(PrefabSerializer::SaveAtomic(path, goodAsset)), "Restore structure fixture");
		changed = goodAsset;
		ComponentData(changed, probeId)["Lower"] = 12.0f;
		Require(static_cast<bool>(PrefabSerializer::SaveAtomic(path, changed)), "Atomic Reload fixture");
		scene->prefabInstances.at(instanceB).overrides.push_back({ {"ObjectId", b->GetPrefabObjectId()}, {"ComponentId", probeId}, {"Property", "Lower"}, {"Value", 1000.0f} });
		const auto invalidBefore = scene->SerializePlaySnapshot();
		Require(!prefabs.Reload(*scene, path) && scene->SerializePlaySnapshot() == invalidBefore, "One invalid Instance changed another Instance");
		scene->prefabInstances.at(instanceB).overrides.erase(scene->prefabInstances.at(instanceB).overrides.end() - 1);
		Require(static_cast<bool>(PrefabSerializer::SaveAtomic(path, goodAsset)), "Restore Atomic Reload fixture");
		std::string validationError;
		Require(!probeA->GetProperties().ValidateValue("Lower", "wrong", validationError), "Wrong type accepted");
		Require(!a->GetTransform()->GetProperties().ValidateValue("Rotation", nlohmann::json{{"x", 0}, {"y", 0}, {"z", 0}, {"w", 0}}, validationError), "Zero Quaternion accepted");
		Require(!a->GetTransform()->GetProperties().ValidateValue("Position", nlohmann::json{{"x", 0}}, validationError), "Partial Vector accepted");
        Require(!probeA->GetProperties().ValidateValue("Lower", (std::numeric_limits<double>::infinity)(), validationError), "Infinity accepted");
        Require(!probeA->GetProperties().ValidateValue("Lower", (std::numeric_limits<double>::quiet_NaN)(), validationError), "NaN accepted");
        Require(!lightA->GetProperties().ValidateValue("LightType", 99, validationError), "Enum out of range accepted");
        Require(!a->GetTransform()->GetProperties().ValidateValue("Rotation",
            nlohmann::json{{"x", 1.0e38f}, {"y", 0}, {"z", 0}, {"w", 1.0e38f}}, validationError), "Overflow Quaternion accepted");
		Edit(*probeA, 12, 22);
		const auto overridesBeforeSaveFailure = scene->prefabInstances.at(instanceA).overrides;
		HANDLE lock = CreateFileW(PrefabFilePath(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		Require(lock != INVALID_HANDLE_VALUE, "File lock fixture");
		const auto failedApply = prefabs.Apply(*scene, instanceA);
		CloseHandle(lock);
		Require(!failedApply && scene->prefabInstances.at(instanceA).overrides == overridesBeforeSaveFailure, "Apply failure cleared Override");
		Require(static_cast<bool>(PrefabSerializer::Load(path, changed)) && changed == goodAsset, "Failed save damaged original Asset");
		const auto snapshot = scene->SerializePlaySnapshot();
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
        Require(probeA->runtimeCount == 1 && !prefabs.Reload(*scene, path), "Runtime lifecycle or Edit guard");
        GameObject* runtimeObject = nullptr;
        Require(static_cast<bool>(prefabs.Instantiate(*scene, path, &runtimeObject)), "Runtime Instantiate");
        const auto runtimeInstanceId = runtimeObject->GetPrefabInstanceId();
        Require(scene->prefabInstances.at(runtimeInstanceId).runtimeCreated &&
            scene->SerializeSceneFile()["PrefabInstances"].size() == 2, "Runtime Instance saved to disk Scene");
        scene->StartRuntime();
        Require(runtimeObject->GetComponent<PrefabProbe>()->runtimeCount == 1, "Runtime Instance lifecycle");
        runtimeObject->Destroy();
        scene->Destroy();
        Require(!scene->prefabInstances.contains(runtimeInstanceId), "Runtime-created Record survived Destroy");
		const auto runtimeOverrides = scene->prefabInstances.at(instanceA).overrides;
		a->GetComponent<HealingItem>()->SetInventoryState(true, anchor->GetTransform());
		Require(a->GetParent() == anchor && a->GetPrefabInstanceId() == instanceA, "Held item lost membership");
		a->GetComponent<HealingItem>()->Drop({0, 0, 0});
		Require(!a->GetParent() && a->GetPrefabInstanceId() == instanceA, "Dropped item lost membership");
		a->GetComponent<HealingItem>()->SetInventoryState(true, anchor->GetTransform());
		a->SetActive(false);
		a->GetComponent<BoxCollider>()->SetEnable(false);
		probeA->GetProperties().NotifyUserEdited("Lower");
		Require(scene->prefabInstances.at(instanceA).overrides == runtimeOverrides, "Runtime edit created Override");
		childA->Destroy();
		scene->Destroy();
		Require(!scene->FindGameObjectByUUID(childUuid) && scene->prefabInstances.contains(instanceA), "Runtime child Destroy removed Record");
		a->Destroy();
		scene->Destroy();
		Require(!scene->FindGameObjectByUUID(uuidA) && !scene->FindGameObjectByUUID(grandUuid) && !scene->prefabInstances.contains(instanceA), "Runtime Root left members or Record");
		Require(scene->FindGameObjectByUUID(uuidB) && scene->prefabInstances.contains(instanceB) && scene->FindGameObjectByUUID(anchorUuid), "Instance Destroy affected other owners");
		{
			std::ofstream broken(PrefabFilePath(path));
			broken << "{broken";
		}
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		scene = manager.GetCurrentScene();
		Require(scene->SerializePlaySnapshot() == snapshot, "Stop read corrupted Asset or lost Record state");
		Require(static_cast<bool>(PrefabSerializer::SaveAtomic(path, goodAsset)), "Restore corrupted Asset");
		a = scene->FindGameObjectByUUID(uuidA);
		b = scene->FindGameObjectByUUID(uuidB);
		probeA = a->GetComponent<PrefabProbe>();
		probeB = b->GetComponent<PrefabProbe>();
		Edit(*probeA, 13, 30);
		prefabs.Request(*scene, PrefabOperation::Apply, instanceA);
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		Require(scene->prefabInstances.at(instanceA).overrides.empty(), "Apply ran after Snapshot");
		Require(static_cast<bool>(PrefabSerializer::Load(path, changed)), "Applied Asset read");
		Require(ComponentData(changed, probeId)["Lower"] == 13, "Apply + Play did not save Asset");
		ComponentData(changed, probeId)["Lower"] = 14.0f;
		Require(static_cast<bool>(PrefabSerializer::SaveAtomic(path, changed)), "Runtime external Asset edit");
		probeA->lower = 99;
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		scene = manager.GetCurrentScene();
		a = scene->FindGameObjectByUUID(uuidA); b = scene->FindGameObjectByUUID(uuidB);
		probeA = a->GetComponent<PrefabProbe>(); probeB = b->GetComponent<PrefabProbe>();
		Require(probeA->lower == 13 && probeB->lower == 11 && scene->prefabInstances.at(instanceA).overrides.empty(), "Apply + Play Snapshot did not preserve stale Instance");
		Edit(*probeA, 15, 35);
		lock = CreateFileW(PrefabFilePath(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		Require(lock != INVALID_HANDLE_VALUE, "Apply + Play failure fixture");
		prefabs.Request(*scene, PrefabOperation::Apply, instanceA);
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		CloseHandle(lock);
		Require(scene->prefabInstances.at(instanceA).overrides.size() == 2, "Failed Apply + Play cleared Override");
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		scene = manager.GetCurrentScene();
		a = scene->FindGameObjectByUUID(uuidA);
		Require(a->GetComponent<PrefabProbe>()->lower == 15 && scene->prefabInstances.at(instanceA).overrides.size() == 2, "Failed Apply + Play Snapshot state");
		const auto disk = scene->SerializeSceneFile();
		Require(disk["SceneVersion"] == 2 && disk["Objects"].size() == 2 && disk["PrefabInstances"].size() == 2, "Disk Scene is not sparse");
		ReloadScene(manager, disk);
		scene = manager.GetCurrentScene();
		a = scene->FindGameObjectByUUID(uuidA); b = scene->FindGameObjectByUUID(uuidB);
		Require(a && b && scene->FindGameObjectByUUID(grandUuid), "Scene UUID Map not restored");
		Require(scene->FindGameObjectByUUID(observerUuid)->GetComponent<PrefabProbe>()->target.Get() == scene->FindGameObjectByUUID(grandUuid), "Normal object reference to Prefab lost");
		Require(a->GetComponent<PrefabProbe>()->target.Get() == scene->FindGameObjectByUUID(grandUuid), "Internal reference mixed between Instances");
		Require(scene->FindGameObjectByUUID(childUuid)->GetParent() == a && !scene->FindGameObjectByUUID(childUuid)->GetSelfActive(), "Inactive hierarchy lost on Scene load");
		const auto validDisk = scene->SerializeSceneFile();
		Require(std::filesystem::remove(PrefabFilePath(path)), "Missing fixture delete");
		ReloadScene(manager, validDisk);
		scene = manager.GetCurrentScene();
		Require(!scene->FindGameObjectByUUID(uuidA) && scene->prefabInstances.at(instanceA).status == "Missing Prefab", "Missing Instance incorrectly instantiated");
        DrawPrefabUI(*scene, nullptr, instanceA);
		const auto missingDisk = scene->SerializeSceneFile();
		Require(missingDisk["PrefabInstances"].size() == 2 && scene->prefabInstances.at(instanceA).objectUuidMap.at(scene->prefabInstances.at(instanceA).rootObjectId) == uuidA, "Missing Record lost UUID Map");
		Require(scene->prefabInstances.at(instanceA).overrides.size() == 2 && scene->prefabInstances.at(instanceA).invalidOverrides.size() == 1, "Missing save lost Overrides");
		const auto missingBefore = scene->SerializePlaySnapshot();
        Require(!prefabs.Apply(*scene, instanceA) && !prefabs.Unpack(*scene, instanceA) &&
            scene->SerializePlaySnapshot() == missingBefore, "Missing editing lost Record");
        Require(static_cast<bool>(PrefabSerializer::SaveAtomic(path, changed)), "Missing Asset restore");
		Require(!prefabs.Reload(*scene, path) && !scene->FindGameObjectByUUID(uuidA), "Missing hot recovery unexpectedly ran");
		ReloadScene(manager, missingDisk);
		scene = manager.GetCurrentScene();
		a = scene->FindGameObjectByUUID(uuidA); b = scene->FindGameObjectByUUID(uuidB);
		Require(a && b && scene->prefabInstances.at(instanceA).status == "Ready", "Missing recovery through Scene load failed");
		probeA = a->GetComponent<PrefabProbe>();
		probeA->target.Set(scene->FindGameObjectByUUID(childUuid));
		probeA->GetProperties().NotifyUserEdited("Target");
		Require(static_cast<bool>(prefabs.Apply(*scene, instanceA)), "Internal Reference Apply");
		Require(static_cast<bool>(PrefabSerializer::Load(path, asset)), "Internal Reference Asset read");
		Require(ComponentData(asset, probeId)["Target"]["PrefabObjectId"] == scene->FindGameObjectByUUID(childUuid)->GetPrefabObjectId(), "Internal Reference stored Scene UUID");
		probeA->target.Clear();
		probeA->GetProperties().NotifyUserEdited("Target");
		Require(static_cast<bool>(prefabs.Reload(*scene, path)) && !probeA->target.Get(), "Explicit None treated as no Override");
		Require(static_cast<bool>(prefabs.Revert(*scene, instanceA)) && probeA->target.Get() == scene->FindGameObjectByUUID(childUuid), "Reference Revert");
		const auto unpackUuid = b->GetUUID();
		Require(static_cast<bool>(prefabs.Unpack(*scene, instanceB)), "Unpack failed");
		Require(b->GetUUID() == unpackUuid && !b->IsPrefabInstance() && b->GetComponent<PrefabProbe>()->GetPrefabComponentId().empty() && !scene->prefabInstances.contains(instanceB), "Unpack changed identity or retained connection");
		Require(scene->SerializeSceneFile()["Objects"].size() == 5, "Unpacked subtree not saved as normal Objects");
        const auto beforeCreateFailure = scene->SerializePlaySnapshot();
        std::ofstream blocked("assets/Prefabs/Blocked");
        blocked << "not a directory";
        blocked.close();
        Require(!prefabs.Create(*scene, *b, "assets/Prefabs/Blocked/Denied.prefab.json") &&
            scene->SerializePlaySnapshot() == beforeCreateFailure && !b->IsPrefabInstance(), "Failed Create changed source");
        const std::string japanesePath = "assets/Prefabs/回復アイテム.prefab.json";
        Require(static_cast<bool>(prefabs.Create(*scene, *b, japanesePath)) && b->GetUUID() == unpackUuid, "Japanese path Create");
        GameObject* japaneseInstance = nullptr;
        Require(static_cast<bool>(prefabs.Instantiate(*scene, japanesePath, &japaneseInstance)), "Japanese path Instantiate");
        Require(japaneseInstance->GetComponent<PrefabProbe>()->target.Get() &&
            japaneseInstance->GetComponent<PrefabProbe>()->target.Get() != b->GetComponent<PrefabProbe>()->target.Get(), "Japanese path internal references");
        japaneseInstance->Destroy();
        scene->Destroy();
        Require(static_cast<bool>(prefabs.Unpack(*scene, b->GetPrefabInstanceId())) &&
            !b->GetChildren()[0]->IsPrefabInstance() && !b->GetChildren()[0]->GetChildren()[0]->IsPrefabInstance(), "Japanese source Unpack alias");

		auto containerOwned = std::make_unique<GameObject>();
		GameObject* container = containerOwned.get();
		scene->Instantiate(std::move(containerOwned));
		a->GetTransform()->SetParent(container->GetTransform(), false);
		Require(!prefabs.Create(*scene, *container, "assets/Prefabs/Nested.prefab.json"), "Nested Prefab accepted");
		a->GetTransform()->SetParent(nullptr, false);
		auto uiOwned = std::make_unique<GameObject>(GameObjectSpace::UI);
		GameObject* ui = uiOwned.get();
		scene->Instantiate(std::move(uiOwned));
		Require(!prefabs.Create(*scene, *ui, "assets/Prefabs/UI.prefab.json"), "UI Prefab accepted");
		Scene legacy;
		legacy.LoadSceneFromJson({ {"Objects", nlohmann::json::array({scene->FindGameObjectByUUID(anchorUuid)->SaveGameObject()})} });
		Require(legacy.FindGameObjectByUUID(anchorUuid), "Legacy Objects Scene rejected");
        // SceneView用の通常Cameraが先頭へ移っても、Game Windowの視点を取り違えない。
        Scene cameras;
        auto editorCameraObject = std::make_unique<GameObject>();
        editorCameraObject->AddComponent<CameraComponent>();
        editorCameraObject->AddComponent<SceneCameraController>();
        cameras.Instantiate(std::move(editorCameraObject));
        auto gameCameraObject = std::make_unique<GameObject>();
        auto* gameCamera = gameCameraObject->AddComponent<CameraComponent>();
        cameras.Instantiate(std::move(gameCameraObject));
        cameras.StartEditor();
        WindowManager gameWindow;
        std::vector<WindowManager*> cameraWindows{&gameWindow};
        cameras.BindCameraWindow(cameraWindows);
        Require(gameWindow.GetTargetCamera() == gameCamera, "Sparse Scene changed Game Camera role");
		const auto oldSceneId = scene->GetSceneId();
		prefabs.Request(*scene, PrefabOperation::Unpack, instanceA);
		ReloadScene(manager, scene->SerializeSceneFile());
		scene = manager.GetCurrentScene();
		Require(scene->GetSceneId() != oldSceneId && scene->prefabInstances.contains(instanceA), "Old Scene Request affected new Scene");
		manager.Shutdown();
		std::filesystem::current_path(project);
		std::cout << "PASS: Prefab creation, identity, references, ImGui, Gizmo, batch validation, Atomic Reload/Apply, Runtime destruction, sparse Scene, Missing recovery, Snapshot and Apply + Play\n";
		return 0;
	}
	catch (const std::exception& e)
	{
		manager.Shutdown();
		std::filesystem::current_path(project);
		std::cerr << "FAIL: " << e.what() << '\n';
		return 1;
	}
}
