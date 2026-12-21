#include "Prefab/PrefabUtility.h"
#include "Prefab/PrefabInstance.h"
#include "Component/Item/ItemComponent.h"
#include "ComponentFactory.h"
#include "GameObjectReference.h"
#include "SceneManager.h"
#include "Transform.h"
#include "TestSupport.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

class PrefabProbe : public Component
{
	DECLARE_COMPONENT(PrefabProbe)
public:
	GameObjectReference mTarget;
	float mValue = 0.0f;

	/**
	 * @brief UUID参照と値のProperty保存・復元をプレハブ経由で検証できるよう登録する
	 * @param owner 所有するGameObject
	 */
	explicit PrefabProbe(GameObject* owner) : Component(owner)
	{
		RegisterGameObjectProperty("Target", "Target", mTarget);
		RegisterFloatProperty("Value", "Value", mValue);
	}
};

/**
 * @brief 生成後の同名の子を各インスタンスのルートから探す
 * @param root インスタンスのルート
 * @param name 子の名前
 * @return 見つかった子。無ければnullptr
 */
static GameObject* FindChild(GameObject* root, const std::string& name)
{
	for (GameObject* child : root->GetChildren())
	{
		if (child->GetName() == name)
		{
			return child;
		}
	}
	return nullptr;
}

/**
 * @brief 更新後もUUID・位置・内部参照が保たれているか確認する
 * @param root 確認するインスタンス
 * @param expectedValue 子Aの値
 * @param expectedX ルートのローカルX座標
 * @param expectedMap 更新前のLocalIdとUUIDの対応表
 */
static void RequireInstanceState(GameObject* root, float expectedValue, float expectedX,
	const std::unordered_map<std::string, std::string>& expectedMap)
{
	Require(root != nullptr, "Updated root must exist");
	const PrefabInstance* instance = root->GetComponent<PrefabInstance>();
	Require(instance && instance->GetObjectMap() == expectedMap, "Existing UUID mapping must survive update");
	Require(root->GetTransform()->GetLocalPosition().x == expectedX, "Root position must survive update");
	GameObject* childA = FindChild(root, "ChildA");
	GameObject* childB = FindChild(root, "ChildB");
	Require(childA && childB && childA->GetParent() == root && childB->GetParent() == root,
		"Children must stay under their own root");
	PrefabProbe* probe = childA->GetComponent<PrefabProbe>();
	Require(probe && probe->mValue == expectedValue && probe->mTarget.Get() == childB,
		"Probe value and internal target must match the updated prefab");
}

/**
 * @brief プレハブJSONのUuidをLocalId集合として取得する
 * @param prefabJson 確認するJSON
 * @return LocalIdの集合
 */
static std::unordered_set<std::string> GetLocalIDs(const nlohmann::json& prefabJson)
{
	std::unordered_set<std::string> ids;
	for (const nlohmann::json& object : prefabJson.at("Objects"))
	{
		ids.insert(object.at("Uuid").get<std::string>());
	}
	return ids;
}

/**
 * @brief インスタンスが自分の Grip を参照し、そのローカル位置と回転を取得できることを確認する
 * @param root アイテムの Prefab インスタンス
 * @param prefabName 失敗時に表示する Prefab 名
 * @return 参照先の Grip
 * @details
 * - アイテムの保存値を読み、自分の子 Grip を指す UUID であることを確かめる。
 * - Grip のローカル位置と回転から期待値を求め、取得した行列と照合する。
 */
static GameObject* RequireItemGrip(GameObject* root, const std::string& prefabName)
{
	Require(root != nullptr, "Item instance is missing for " + prefabName);
	GameObject* grip = FindChild(root, "Grip");
	ItemComponent* item = root->GetComponent<ItemComponent>();
	Require(grip && item && item->SaveComponent().at("GripPointUUID") == grip->GetUUID(),
		"Item must reference its own Grip child for " + prefabName);

	using DirectX::SimpleMath::Matrix;
	Matrix gripToItem;
	Require(item->TryGetGripToItemMatrix(gripToItem), "Item must resolve Grip for " + prefabName);
	const Transform* transform = grip->GetTransform();
	// Grip のローカル位置と回転だけから期待値を作り、軸ベクトルの長さまで比べることで、親や Grip のスケールが行列に入っていないことを確認する。
	const Matrix rotation = Matrix::CreateFromQuaternion(transform->GetLocalRotation());
	// クォータニオンから行列を作るときの単精度の丸め誤差だけを許し、スケールが入った場合の軸ベクトルの長さの差は検出できる幅にする。
	constexpr float MatrixTolerance = 0.00001f;
	Require((gripToItem.Translation() - transform->GetLocalPosition()).Length() < MatrixTolerance &&
		(gripToItem.Right() - rotation.Right()).Length() < MatrixTolerance &&
		(gripToItem.Up() - rotation.Up()).Length() < MatrixTolerance &&
		(gripToItem.Backward() - rotation.Backward()).Length() < MatrixTolerance,
		"Grip matrix must contain only local position and rotation for " + prefabName);
	return grip;
}

/**
 * @brief 配布するアイテムの Prefab を複数配置して保存・更新し、Grip が各インスタンス内で解決されることを確認する
 * @param scene インスタンスを配置するテスト用の編集シーン
 * @param prefabDirectory 配布する Prefab のフォルダ
 * @details
 * - アイテムごとに2つずつ配置し、それぞれが別々の UUID で自分の子 Grip を参照することを確かめる。
 * - 片方の Grip の位置とスケールを変えて Prefab に保存し、両インスタンスを更新する。
 * - 更新後も各インスタンスが元の UUID の Grip を参照し、保存した配置と手持ち設定を取得できることを確かめる。
 */
static void TestItemGripPrefabs(Scene& scene, const std::filesystem::path& prefabDirectory)
{
	using DirectX::SimpleMath::Vector3;
	for (const std::string prefabName : {"LighterPrefab", "CrowbarPrefab", "BottlePrefab"})
	{
		std::ifstream input(prefabDirectory / (prefabName + ".prefab.json"));
		Require(input.is_open(), "Cannot read production prefab for " + prefabName);
		const nlohmann::json prefab = nlohmann::json::parse(input);
		const nlohmann::json& components = prefab.at("Objects").front().at("Components");
		const auto originalItem = std::find_if(components.begin(), components.end(), [](const nlohmann::json& component)
		{
			return component.contains("GripPointUUID");
		});
		Require(originalItem != components.end(), "Item properties must exist in " + prefabName);
		GameObject* first = PrefabUtility::InstantiatePrefabJson(prefab, prefabName);
		GameObject* second = PrefabUtility::InstantiatePrefabJson(prefab, prefabName);
		scene.UpdateEditor(0.0f);
		GameObject* firstGrip = RequireItemGrip(first, prefabName);
		GameObject* secondGrip = RequireItemGrip(second, prefabName);
		const std::string firstGripUUID = firstGrip->GetUUID();
		const std::string secondGripUUID = secondGrip->GetUUID();
		Require(firstGripUUID != secondGripUUID, "Both instances must have different Grip UUIDs for " + prefabName);

		// 片方の Grip だけ位置とスケールを変えて保存し、Prefab 更新で両方のインスタンスへ反映されることを確かめる。
		// スケールを変えた直後にも行列を取得し、Grip のスケールが行列に入らないことを確かめる。
		const Vector3 updatedPosition = firstGrip->GetTransform()->GetLocalPosition() + Vector3(0.0f, 0.1f, 0.0f);
		const Vector3 updatedScale(2.0f, 3.0f, 4.0f);
		const DirectX::SimpleMath::Quaternion originalRotation = firstGrip->GetTransform()->GetLocalRotation();
		firstGrip->GetTransform()->SetLocalPosition(updatedPosition);
		firstGrip->GetTransform()->SetLocalScale(updatedScale);
		RequireItemGrip(first, prefabName);
		const nlohmann::json saved = PrefabUtility::BuildPrefabJson(first);
		const std::array<std::string, 2> rootUUIDs{first->GetUUID(), second->GetUUID()};
		const std::array<std::string, 2> gripUUIDs{firstGripUUID, secondGripUUID};
		Require(PrefabUtility::UpdateAllInstancesFromJson(prefabName, saved).size() == rootUUIDs.size(),
			"Prefab update must replace both instances for " + prefabName);
		scene.UpdateEditor(0.0f);

		// Prefab 更新は階層を置き換えるため、保存した UUID からルートと Grip を取得し直す。
		for (size_t index = 0; index < rootUUIDs.size(); ++index)
		{
			GameObject* root = scene.FindGameObjectByUUID(rootUUIDs[index]);
			GameObject* grip = RequireItemGrip(root, prefabName);
			Require(grip->GetUUID() == gripUUIDs[index] &&
				grip->GetTransform()->GetLocalPosition() == updatedPosition &&
				grip->GetTransform()->GetLocalRotation() == originalRotation &&
				grip->GetTransform()->GetLocalScale() == updatedScale,
				"Prefab update must preserve the instance Grip UUID and saved pose for " + prefabName);

			const nlohmann::json savedItem = root->GetComponent<ItemComponent>()->SaveComponent();
			Require(savedItem.at("GripCurl").get<float>() == originalItem->at("GripCurl").get<float>(),
				"Prefab update must preserve GripCurl for " + prefabName);
			// ライターやバールの実寸を含め、配布データを読み込んだ値が保存・更新で丸められないことを確かめる。
			for (const char* field : {"HeldPosition", "HeldRotation", "HeldScale"})
			{
				for (const char* axis : {"x", "y", "z"})
				{
					Require(savedItem.at(field).at(axis).get<float>() == originalItem->at(field).at(axis).get<float>(),
						"Prefab update must preserve " + std::string(field) + " for " + prefabName);
				}
			}
		}
	}
}

/**
 * @brief 一覧を再取得し、ファイルに記録された表示名または旧形式のIDを確かめる
 * @param id 一覧で探す保存用ID
 * @param label 期待する表示文字列
 */
static void RequirePrefabLabel(const std::string& id, const std::string& label)
{
	for (const PrefabUtility::PrefabListEntry& entry : PrefabUtility::GetPrefabEntries())
	{
		if (entry.id == id)
		{
			Require(entry.GetLabel() == label, "Incorrect display label for " + id);
			return;
		}
	}
	throw std::runtime_error("Missing prefab list entry for " + id);
}

/**
 * @brief 表示名の保存互換と、同じ表示名を持つ別IDの操作を検証する
 * @param scene テスト用の編集シーン
 */
static void TestPrefabDisplayNames(Scene* scene)
{
	const std::string firstId = "DisplayProbeA";
	const std::string secondId = "DisplayProbeB";
	const std::string label = "テスト用の椅子";
	GameObject* first = GameObject::Instantiate(firstId);
	GameObject* second = GameObject::Instantiate(secondId);
	scene->UpdateEditor(0.0f);

	// 旧形式を直接用意し、現在の保存処理が出力する形式に依存せず互換性を確認する。
	std::filesystem::create_directories("Json/Prefabs");
	const std::filesystem::path path = std::filesystem::path("Json/Prefabs") / (firstId + ".prefab.json");
	nlohmann::json oldJson = PrefabUtility::BuildPrefabJson(first);
	oldJson["Objects"][0]["Components"][0]["DisplayName"] = "別用途の表示名";
	std::ofstream(path) << oldJson;
	RequirePrefabLabel(firstId, firstId);
	oldJson["DisplayName"] = 42;
	std::ofstream(path) << oldJson;
	RequirePrefabLabel(firstId, firstId);

	Require(PrefabUtility::SavePrefab(first, firstId, label) &&
		PrefabUtility::SavePrefab(second, secondId, label), "Both IDs must accept the same label");
	RequirePrefabLabel(firstId, label);
	RequirePrefabLabel(secondId, label);
	Require(PrefabUtility::SavePrefab(first, firstId), "An existing caller must still save the prefab");
	RequirePrefabLabel(firstId, label);

	GameObject* copy = PrefabUtility::InstantiatePrefab(firstId);
	Require(copy && copy->GetName() == firstId, "The tree must keep the prefab ID as its default name");
	scene->UpdateEditor(0.0f);
	Require(PrefabUtility::UpdateAllInstances(firstId).size() == 2 && !second->IsDestroyed(),
		"Updating one ID must leave the other prefab with the same label intact");
	scene->UpdateEditor(0.0f);
	Require(PrefabUtility::DeletePrefab(firstId) && !PrefabUtility::PrefabFileExists(firstId),
		"Deleting by ID must remove the selected prefab");
	RequirePrefabLabel(secondId, label);
	Require(second->GetComponent<PrefabInstance>() &&
		second->GetComponent<PrefabInstance>()->GetPrefabName() == secondId,
		"Deleting the other ID must keep this instance linked");

	Require(PrefabUtility::SavePrefab(second, secondId, std::string{}), "A label can be explicitly cleared");
	RequirePrefabLabel(secondId, secondId);
	Require(PrefabUtility::DeletePrefab(secondId), "The other ID must remain deletable");
}

/**
 * @brief プレハブの生成・紐付け・更新と、表示名のファイル保存を検証する
 * @return 成功なら0、失敗なら1
 */
int main()
{
	SceneManager& manager = SceneManager::GetInstance();
	const std::filesystem::path originalDirectory = std::filesystem::current_path();
	try
	{
		ComponentFactory::RegisterComponents();
		REGISTER_COMPONENT(PrefabProbe)
		Require(PrefabUtility::IsValidPrefabName("Cabinet") &&
			PrefabUtility::IsValidPrefabName("Door_01") &&
			PrefabUtility::IsValidPrefabName("a-b"),
			"Valid prefab names must be accepted");
		Require(!PrefabUtility::IsValidPrefabName("") &&
			!PrefabUtility::IsValidPrefabName("戸棚") &&
			!PrefabUtility::IsValidPrefabName("../x") &&
			!PrefabUtility::IsValidPrefabName("a b"),
			"Empty, non-ASCII, path, and whitespace prefab names must be rejected");
		// 既存シーンを読まない空のSceneで、保存ファイルを作らずJSON版だけを試す。
		const std::filesystem::path fixture = originalDirectory.parent_path() / "x64" / "PrefabTests" / "fixture";
		std::filesystem::create_directories(fixture);
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(SceneName::Title);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "Scene was not created");

		GameObject* root = GameObject::Instantiate("PrefabRoot");
		GameObject* childA = GameObject::Instantiate("ChildA");
		GameObject* childB = GameObject::Instantiate("ChildB");
		childA->GetTransform()->SetParent(root->GetTransform(), false);
		childB->GetTransform()->SetParent(root->GetTransform(), false);
		PrefabProbe* originalProbe = childA->AddComponent<PrefabProbe>();
		originalProbe->mTarget.Set(childB);
		originalProbe->mValue = 2.5f;
		scene->UpdateEditor(0.0f);

		const nlohmann::json prefabJson = PrefabUtility::BuildPrefabJson(root);
		Require(!PrefabUtility::SavePrefab(root, "戸棚"),
			"Japanese prefab names must be rejected before writing a file");
		Require(prefabJson["Objects"].size() == 3, "Prefab must contain the root and two children");
		const std::unordered_set<std::string> originalLocalIds = GetLocalIDs(prefabJson);
		PrefabUtility::LinkToPrefab(root, "ProbePrefab");
		PrefabInstance* originalInstance = root->GetComponent<PrefabInstance>();
		Require(originalInstance && originalInstance->GetPrefabName() == "ProbePrefab",
			"Original root must be linked to the prefab");
		Require(originalInstance->GetObjectMap().size() == 3, "Original link must record three objects");
		for (GameObject* object : { root, childA, childB })
		{
			const std::unordered_map<std::string, std::string>& map = originalInstance->GetObjectMap();
			Require(map.at(object->GetUUID()) == object->GetUUID(), "Original LocalId must equal scene UUID");
		}

		GameObject* first = PrefabUtility::InstantiatePrefabJson(prefabJson, "ProbePrefab");
		GameObject* second = PrefabUtility::InstantiatePrefabJson(prefabJson, "ProbePrefab");
		Require(first && second, "Prefab instantiation failed");
		Require(first->GetName() == "ProbePrefab" && second->GetName() == "ProbePrefab",
			"New prefab instance roots must use the prefab name");
		// StartEditorの親UUID解決は全オブジェクトがシーンへ入った後に行う。
		scene->UpdateEditor(0.0f);

		GameObject* firstA = FindChild(first, "ChildA");
		GameObject* firstB = FindChild(first, "ChildB");
		GameObject* secondA = FindChild(second, "ChildA");
		GameObject* secondB = FindChild(second, "ChildB");
		Require(firstA && firstB && secondA && secondB, "Generated children were not resolved");
		std::unordered_set<std::string> uuids;
		for (GameObject* object : { root, childA, childB, first, firstA, firstB, second, secondA, secondB })
		{
			uuids.insert(object->GetUUID());
		}
		Require(uuids.size() == 9, "All nine UUIDs must be distinct");
		Require(firstA->GetParent() == first && firstB->GetParent() == first &&
			secondA->GetParent() == second && secondB->GetParent() == second,
			"Each child must belong to its own root");
		Require(firstA->GetComponent<PrefabProbe>()->mTarget.Get() == firstB &&
			secondA->GetComponent<PrefabProbe>()->mTarget.Get() == secondB,
			"Internal references must stay within each instance");
		Require(firstA->GetComponent<PrefabProbe>()->mValue == 2.5f, "Float property was not restored");
		Require(PrefabUtility::FindInstances("ProbePrefab").size() == 3,
			"Original and both copies must be discoverable");
		Require(PrefabUtility::FindInstanceRoot(firstA) == first &&
			PrefabUtility::FindInstanceRoot(secondB) == second,
			"A child must resolve to its own instance root");

		std::array<GameObject*, 3> roots = { root, first, second };
		std::array<std::string, 3> rootIds;
		std::array<std::unordered_map<std::string, std::string>, 3> objectMaps;
		const std::array<float, 3> positions = { 10.0f, 20.0f, 30.0f };
		std::array<Vector3, 3> rootPositions;
		std::array<Quaternion, 3> rootRotations;
		for (size_t index = 0; index < roots.size(); ++index)
		{
			const float offset = static_cast<float>(index);
			Transform* transform = roots[index]->GetTransform();
			rootIds[index] = roots[index]->GetUUID();
			objectMaps[index] = roots[index]->GetComponent<PrefabInstance>()->GetObjectMap();
			transform->SetLocalPosition(positions[index], offset + 1.0f, -offset - 2.0f);
			transform->SetLocalRotation(offset * 7.0f, 15.0f + offset * 10.0f, -offset * 5.0f);
			transform->SetLocalScale(offset + 2.0f, offset + 3.0f, offset + 4.0f);
			rootPositions[index] = transform->GetLocalPosition();
			rootRotations[index] = transform->GetLocalRotation();
			RequireInstanceState(roots[index], 2.5f, positions[index], objectMaps[index]);
		}

		// 配置ごとの姿勢を残しながら、保存元の大きさと子のTransformを更新する。
		const Vector3 prefabRootScale(6.0f, 6.0f, 6.0f);
		root->GetTransform()->SetLocalScale(prefabRootScale);
		const Vector3 prefabChildPosition(1.0f, 2.0f, 3.0f);
		const Vector3 prefabChildScale(2.0f, 3.0f, 4.0f);
		const Vector3 prefabChildEuler(12.0f, 24.0f, 36.0f);
		childA->GetTransform()->SetLocalPosition(prefabChildPosition);
		childA->GetTransform()->SetLocalRotation(prefabChildEuler);
		childA->GetTransform()->SetLocalScale(prefabChildScale);
		const Quaternion prefabChildRotation = childA->GetTransform()->GetLocalRotation();
		FindChild(roots[0], "ChildA")->GetComponent<PrefabProbe>()->mValue = 7.5f;

		// 元からの保存でも、生成済みの二つの対応表を変えずに同じプレハブを再生成する。
		const nlohmann::json revisedJson = PrefabUtility::BuildPrefabJson(root);
		PrefabUtility::LinkToPrefab(root, "ProbePrefab");
		Require(PrefabUtility::UpdateAllInstancesFromJson("ProbePrefab", revisedJson).size() == 3,
			"All three linked roots must update");
		scene->UpdateEditor(0.0f);
		for (size_t index = 0; index < roots.size(); ++index)
		{
			roots[index] = scene->FindGameObjectByUUID(rootIds[index]);
			const std::string expectedRootName = index == 0 ? "PrefabRoot" : "ProbePrefab";
			Require(roots[index]->GetName() == expectedRootName,
				"Prefab updates must preserve each instance root name");
			RequireInstanceState(roots[index], 7.5f, positions[index], objectMaps[index]);
			const Transform* transform = roots[index]->GetTransform();
			const Vector3 actualPosition = transform->GetLocalPosition();
			const Quaternion actualRotation = transform->GetLocalRotation();
			Require(std::fabs(actualPosition.x - rootPositions[index].x) < 0.00001f &&
				std::fabs(actualPosition.y - rootPositions[index].y) < 0.00001f &&
				std::fabs(actualPosition.z - rootPositions[index].z) < 0.00001f,
				"Each instance root must keep its position");
			Require(std::fabs(actualRotation.x - rootRotations[index].x) < 0.00001f &&
				std::fabs(actualRotation.y - rootRotations[index].y) < 0.00001f &&
				std::fabs(actualRotation.z - rootRotations[index].z) < 0.00001f &&
				std::fabs(actualRotation.w - rootRotations[index].w) < 0.00001f,
				"Each instance root must keep its rotation");
			const Vector3 actualScale = transform->GetLocalScale();
			Require(std::fabs(actualScale.x - prefabRootScale.x) < 0.00001f &&
				std::fabs(actualScale.y - prefabRootScale.y) < 0.00001f &&
				std::fabs(actualScale.z - prefabRootScale.z) < 0.00001f,
				"Each instance root must use the prefab scale");
			GameObject* updatedChildA = FindChild(roots[index], "ChildA");
			const Transform* childTransform = updatedChildA->GetTransform();
			const Vector3 actualChildPosition = childTransform->GetLocalPosition();
			const Quaternion actualChildRotation = childTransform->GetLocalRotation();
			const Vector3 actualChildScale = childTransform->GetLocalScale();
			Require(std::fabs(actualChildPosition.x - prefabChildPosition.x) < 0.00001f &&
				std::fabs(actualChildPosition.y - prefabChildPosition.y) < 0.00001f &&
				std::fabs(actualChildPosition.z - prefabChildPosition.z) < 0.00001f &&
				std::fabs(actualChildRotation.x - prefabChildRotation.x) < 0.00001f &&
				std::fabs(actualChildRotation.y - prefabChildRotation.y) < 0.00001f &&
				std::fabs(actualChildRotation.z - prefabChildRotation.z) < 0.00001f &&
				std::fabs(actualChildRotation.w - prefabChildRotation.w) < 0.00001f &&
				std::fabs(actualChildScale.x - prefabChildScale.x) < 0.00001f &&
				std::fabs(actualChildScale.y - prefabChildScale.y) < 0.00001f &&
				std::fabs(actualChildScale.z - prefabChildScale.z) < 0.00001f,
				"Child transforms must use the prefab values");
		}

		GameObject* externalObserver = GameObject::Instantiate("ExternalObserver");
		PrefabProbe* observerProbe = externalObserver->AddComponent<PrefabProbe>();
		scene->UpdateEditor(0.0f);
		observerProbe->mTarget.Set(FindChild(roots[2], "ChildB"));
		const std::string observedUuid = observerProbe->mTarget.GetUUID();
		Require(observerProbe->mTarget.Get() != nullptr, "External reference must resolve before update");

		// インスタンスを保存元にしてもLocalIdを維持し、別インスタンスのUUIDを引き継げるようにする。
		FindChild(roots[1], "ChildA")->GetComponent<PrefabProbe>()->mValue = 11.0f;
		const nlohmann::json instanceJson = PrefabUtility::BuildPrefabJson(roots[1]);
		Require(GetLocalIDs(instanceJson) == originalLocalIds,
			"Resaving an instance must preserve its original LocalIds");
		PrefabUtility::LinkToPrefab(roots[1], "ProbePrefab");
		Require(PrefabUtility::UpdateAllInstancesFromJson("ProbePrefab", instanceJson).size() == 3,
			"A prefab resaved from an instance must update all roots");
		scene->UpdateEditor(0.0f);
		for (size_t index = 0; index < roots.size(); ++index)
		{
			roots[index] = scene->FindGameObjectByUUID(rootIds[index]);
			RequireInstanceState(roots[index], 11.0f, positions[index], objectMaps[index]);
		}
		Require(observerProbe->mTarget.GetUUID() == observedUuid &&
			observerProbe->mTarget.Get() == FindChild(roots[2], "ChildB"),
			"External reference to a reused UUID must resolve to the new child");

		GameObject* manualChild = GameObject::Instantiate("ManualChild");
		manualChild->GetTransform()->SetParent(roots[2]->GetTransform(), false);
		const std::string manualUuid = manualChild->GetUUID();
		scene->UpdateEditor(0.0f);
		Require(PrefabUtility::UpdateInstanceFromJson(roots[2], instanceJson) != nullptr,
			"Single instance update must succeed");
		scene->UpdateEditor(0.0f);
		roots[2] = scene->FindGameObjectByUUID(rootIds[2]);
		RequireInstanceState(roots[2], 11.0f, positions[2], objectMaps[2]);
		Require(scene->FindGameObjectByUUID(manualUuid) == nullptr &&
			FindChild(roots[2], "ManualChild") == nullptr,
			"A manually added child must be removed by replacement");

		GameObject* addedChild = GameObject::Instantiate("AddedChild");
		addedChild->GetTransform()->SetParent(roots[1]->GetTransform(), false);
		PrefabProbe* addedProbe = addedChild->AddComponent<PrefabProbe>();
		addedProbe->mValue = 13.0f;
		addedProbe->mTarget.Set(FindChild(roots[1], "ChildB"));
		scene->UpdateEditor(0.0f);
		const nlohmann::json expandedJson = PrefabUtility::BuildPrefabJson(roots[1]);
		Require(expandedJson["Objects"].size() == 4, "Expanded prefab must include the added child");
		PrefabUtility::LinkToPrefab(roots[1], "ProbePrefab");
		Require(PrefabUtility::UpdateAllInstancesFromJson("ProbePrefab", expandedJson).size() == 3,
			"All instances must receive the new child");
		scene->UpdateEditor(0.0f);
		for (size_t index = 0; index < roots.size(); ++index)
		{
			roots[index] = scene->FindGameObjectByUUID(rootIds[index]);
			GameObject* copiedChild = FindChild(roots[index], "AddedChild");
			Require(copiedChild && copiedChild->GetParent() == roots[index],
				"New prefab child must appear under every instance");
			PrefabProbe* copiedProbe = copiedChild->GetComponent<PrefabProbe>();
			Require(copiedProbe && copiedProbe->mValue == 13.0f &&
				copiedProbe->mTarget.Get() == FindChild(roots[index], "ChildB"),
				"New child must keep its value and internal reference");
		}

		// 入れ子を更新で失わないよう、親子両方のインスタンスとその子が残ることを確認する。
		roots[2]->GetTransform()->SetParent(roots[1]->GetTransform(), false);
		Require(PrefabUtility::UpdateInstanceFromJson(roots[1], expandedJson) == nullptr,
			"An update containing a nested instance must be rejected");
		for (GameObject* nestedRoot : { roots[1], roots[2] })
		{
			Require(!nestedRoot->IsDestroyed(), "Both nested instance roots must survive rejection");
			for (GameObject* child : nestedRoot->GetChildren())
			{
				Require(!child->IsDestroyed(), "Nested instance children must survive rejection");
			}
		}
		scene->UpdateEditor(0.0f);
		Require(scene->FindGameObjectByUUID(rootIds[1]) == roots[1] &&
			scene->FindGameObjectByUUID(rootIds[2]) == roots[2] && roots[2]->GetParent() == roots[1],
			"Rejected update must preserve both instances and their parent relationship");
		roots[2]->GetTransform()->SetParent(nullptr, false);

		GameObject* wrapper = GameObject::Instantiate("Wrapper");
		scene->UpdateEditor(0.0f);
		roots[2]->GetTransform()->SetParent(wrapper->GetTransform(), false);
		Require(!PrefabUtility::CanSaveAsPrefab(wrapper) && PrefabUtility::BuildPrefabJson(wrapper).is_null(),
			"A prefab root nested beneath another root must not be saved");
		roots[2]->GetTransform()->SetParent(nullptr, false);
		GameObject* prefabChild = FindChild(roots[0], "ChildA");
		Require(!PrefabUtility::CanSaveAsPrefab(prefabChild) && PrefabUtility::BuildPrefabJson(prefabChild).is_null(),
			"A child inside a prefab instance must not be saved separately");
		Require(PrefabUtility::CanSaveAsPrefab(wrapper) && !PrefabUtility::BuildPrefabJson(wrapper).is_null(),
			"A normal GameObject hierarchy must be eligible for prefab saving");

		GameObject* destroyParent = GameObject::Instantiate("DestroyParent");
		std::array<GameObject*, 3> destroyChildren;
		for (size_t index = 0; index < destroyChildren.size(); ++index)
		{
			destroyChildren[index] = GameObject::Instantiate("DestroyChild");
			destroyChildren[index]->GetTransform()->SetParent(destroyParent->GetTransform(), false);
		}
		GameObject* destroyGrandchild = GameObject::Instantiate("DestroyGrandchild");
		destroyGrandchild->GetTransform()->SetParent(destroyChildren[0]->GetTransform(), false);
		scene->UpdateEditor(0.0f);
		const std::array<GameObject*, 5> destroyHierarchy = {
			destroyParent, destroyChildren[0], destroyChildren[1], destroyChildren[2], destroyGrandchild
		};
		std::array<std::string, 5> destroyUuids;
		for (size_t index = 0; index < destroyHierarchy.size(); ++index)
		{
			destroyUuids[index] = destroyHierarchy[index]->GetUUID();
		}
		destroyParent->Destroy();
		destroyParent->Destroy();
		for (GameObject* object : destroyHierarchy)
		{
			Require(object->IsDestroyed(), "Destroying a parent must mark every descendant for destruction");
		}
		scene->UpdateEditor(0.0f);
		for (const std::string& uuid : destroyUuids)
		{
			Require(scene->FindGameObjectByUUID(uuid) == nullptr,
				"Destroyed parent and descendants must be removed from the scene");
		}

		GameObject* destroyLeaf = GameObject::Instantiate("DestroyLeaf");
		scene->UpdateEditor(0.0f);
		const std::string destroyLeafUuid = destroyLeaf->GetUUID();
		destroyLeaf->Destroy();
		destroyLeaf->Destroy();
		Require(destroyLeaf->IsDestroyed(), "Destroying a leaf twice must remain safe");
		scene->UpdateEditor(0.0f);
		Require(scene->FindGameObjectByUUID(destroyLeafUuid) == nullptr,
			"A destroyed leaf must be removed from the scene");

		GameObject* outside = GameObject::Instantiate("Outside");
		GameObject* externalRoot = GameObject::Instantiate("ExternalRoot");
		GameObject* externalChild = GameObject::Instantiate("ExternalChild");
		externalChild->GetTransform()->SetParent(externalRoot->GetTransform(), false);
		PrefabProbe* externalProbe = externalChild->AddComponent<PrefabProbe>();
		externalProbe->mTarget.Set(outside);
		externalRoot->GetTransform()->SetParent(outside->GetTransform(), false);
		scene->UpdateEditor(0.0f);
		std::ostringstream warnings;
		std::streambuf* previousBuffer = std::cerr.rdbuf(warnings.rdbuf());
		nlohmann::json externalJson;
		try
		{
			externalJson = PrefabUtility::BuildPrefabJson(externalRoot);
		}
		catch (...)
		{
			std::cerr.rdbuf(previousBuffer);
			throw;
		}
		std::cerr.rdbuf(previousBuffer);
		bool targetCleared = false;
		bool rootDetached = false;
		for (const nlohmann::json& component : externalJson["Objects"][1]["Components"])
		{
			if (component.value("Type", "") == "PrefabProbe")
			{
				targetCleared = component.value("Target", "missing") == "";
			}
		}
		for (const nlohmann::json& component : externalJson["Objects"][0]["Components"])
		{
			if (component.value("Type", "") == "Transform")
			{
				rootDetached = component.value("ParentUUID", "missing") == "";
			}
		}
		Require(targetCleared && rootDetached, "External references and root parent must be cleared");
		Require(warnings.str().find("Target") != std::string::npos &&
			warnings.str().find("ParentUUID") == std::string::npos,
			"Clearing the root parent must not report a false external-reference warning");

		// 不正な型を先に検出し、置換前の階層を破棄しないことを確認する。
		nlohmann::json malformedJson = expandedJson;
		malformedJson["Objects"][1]["Layer"] = "invalid-layer";
		GameObject* unchangedRoot = roots[2];
		GameObject* unchangedA = FindChild(unchangedRoot, "ChildA");
		GameObject* unchangedB = FindChild(unchangedRoot, "ChildB");
		Require(PrefabUtility::UpdateInstanceFromJson(unchangedRoot, malformedJson) == nullptr,
			"Malformed Layer must reject the update");
		Require(!unchangedRoot->IsDestroyed() && !unchangedA->IsDestroyed() &&
			!unchangedB->IsDestroyed(), "Rejected update must not destroy the old hierarchy");
		scene->UpdateEditor(0.0f);
		Require(scene->FindGameObjectByUUID(rootIds[2]) == unchangedRoot &&
			FindChild(unchangedRoot, "ChildA") == unchangedA &&
			FindChild(unchangedRoot, "ChildB") == unchangedB,
			"Rejected update must leave the old hierarchy in the scene");

		// 親のUUIDがプレハブのLocalIdと一致しても、親はインスタンスの外なので付け替えない。
		const std::string parentUuid = roots[0]->GetUUID();
		Require(expandedJson["Objects"][0]["Uuid"] == parentUuid,
			"Test parent UUID must match the prefab root LocalId");
		PrefabInstance* parentInstance = roots[0]->GetComponent<PrefabInstance>();
		Require(parentInstance && roots[0]->RemoveComponent(parentInstance),
			"Collision test parent must be an unlinked object");
		roots[1]->GetTransform()->SetParent(roots[0]->GetTransform(), false);
		const std::string nestedRootUuid = roots[1]->GetUUID();
		Require(PrefabUtility::UpdateInstanceFromJson(roots[1], expandedJson) != nullptr,
			"Instance with a colliding external parent UUID must update");
		scene->UpdateEditor(0.0f);
		roots[1] = scene->FindGameObjectByUUID(nestedRootUuid);
		Require(roots[1] && roots[1]->GetParent() == roots[0],
			"Updated root must retain its external parent despite LocalId collision");
		const nlohmann::json updatedRootJson = roots[1]->SaveGameObject();
		bool parentUuidPreserved = false;
		for (const nlohmann::json& component : updatedRootJson["Components"])
		{
			if (!component.is_object())
			{
				continue;
			}
			if (component.value("Type", "") == "Transform")
			{
				parentUuidPreserved = component.value("ParentUUID", "") == parentUuid;
			}
		}
		Require(parentUuidPreserved, "Updated root ParentUUID must retain the external parent UUID");

		TestPrefabDisplayNames(scene);

		GameObject* deleteSource = GameObject::Instantiate("DeleteProbe");
		scene->UpdateEditor(0.0f);
		const std::string deleteSourceUuid = deleteSource->GetUUID();
		Require(PrefabUtility::SavePrefab(deleteSource, "DeleteProbe") &&
			PrefabUtility::PrefabFileExists("DeleteProbe"),
			"Saving a prefab must make its file discoverable");
		GameObject* deleteCopy = PrefabUtility::InstantiatePrefab("DeleteProbe");
		Require(deleteCopy != nullptr, "Saved prefab must instantiate before deletion");
		scene->UpdateEditor(0.0f);
		const std::string deleteCopyUuid = deleteCopy->GetUUID();
		Require(PrefabUtility::FindInstances("DeleteProbe").size() == 2,
			"Saved source and generated copy must both be linked");
		Require(PrefabUtility::DeletePrefab("DeleteProbe") &&
			!PrefabUtility::PrefabFileExists("DeleteProbe"),
			"Deleting a prefab must remove its file");
		Require(scene->FindGameObjectByUUID(deleteSourceUuid) == deleteSource &&
			scene->FindGameObjectByUUID(deleteCopyUuid) == deleteCopy &&
			!deleteSource->GetComponent<PrefabInstance>() && !deleteCopy->GetComponent<PrefabInstance>(),
			"Deleting a prefab must leave its scene objects and unlink their components");

		GameObject* unlinkRoot = GameObject::Instantiate("UnlinkProbe");
		scene->UpdateEditor(0.0f);
		const std::string unlinkRootUuid = unlinkRoot->GetUUID();
		PrefabUtility::LinkToPrefab(unlinkRoot, "ManualUnlink");
		Require(unlinkRoot->GetComponent<PrefabInstance>() != nullptr,
			"LinkToPrefab must add the instance component before unlinking");
		PrefabUtility::UnlinkFromPrefab(unlinkRoot);
		Require(scene->FindGameObjectByUUID(unlinkRootUuid) == unlinkRoot &&
			!unlinkRoot->GetComponent<PrefabInstance>(),
			"UnlinkFromPrefab must remove only the instance component");

		GameObject* guardedRoot = GameObject::Instantiate("DeleteGuard");
		scene->UpdateEditor(0.0f);
		Require(PrefabUtility::SavePrefab(guardedRoot, "DeleteGuard") &&
			!PrefabUtility::DeletePrefab("../DeleteGuard") && PrefabUtility::PrefabFileExists("DeleteGuard"),
			"Invalid deletion names must not remove a prefab file");

		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsRuntimeSession(), "Play mode must start");
		Require(PrefabUtility::UpdateInstanceFromJson(roots[1], expandedJson) == nullptr &&
			!roots[1]->IsDestroyed(), "Instance updates must be disabled during Play");
		Require(!PrefabUtility::DeletePrefab("DeleteGuard") && PrefabUtility::PrefabFileExists("DeleteGuard"),
			"Prefab deletion must be disabled during Play");
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		Require(PrefabUtility::DeletePrefab("DeleteGuard") && !PrefabUtility::PrefabFileExists("DeleteGuard"),
			"A guarded prefab file must remain deletable after returning to Edit mode");

		TestItemGripPrefabs(*manager.GetCurrentScene(), originalDirectory / "Json" / "Prefabs");

		manager.Uninit();
		std::filesystem::current_path(originalDirectory);
		std::cout << "PrefabTests passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		manager.Uninit();
		std::filesystem::current_path(originalDirectory);
		std::cerr << "PrefabTests failed: " << error.what() << '\n';
		return 1;
	}
}
