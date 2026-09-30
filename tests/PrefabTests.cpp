#include "Prefab/PrefabUtility.h"
#include "ComponentFactory.h"
#include "GameObjectReference.h"
#include "SceneManager.h"
#include "Transform.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <unordered_set>

class PrefabProbe : public Component
{
	DECLARE_COMPONENT(PrefabProbe)
public:
	GameObjectReference target;
	float value = 0.0f;

	/**
	 * @brief UUID参照と値のProperty保存・復元をプレハブ経由で検証できるよう登録する
	 * @param owner 所有するGameObject
	 */
	explicit PrefabProbe(GameObject* owner) : Component(owner)
	{
		RegisterGameObjectProperty("Target", "Target", target);
		RegisterFloatProperty("Value", "Value", value);
	}
};

/**
 * @brief テストの条件が満たされない場合に失敗を報告する
 * @param condition 成功条件
 * @param message 失敗時の説明
 */
static void Require(bool condition, const char* message)
{
	if (!condition) throw std::runtime_error(message);
}

/**
 * @brief 生成後の同名の子を各インスタンスのルートから探す
 * @param root インスタンスのルート
 * @param name 子の名前
 * @return 見つかった子。無ければnullptr
 */
static GameObject* FindChild(GameObject* root, const std::string& name)
{
	for (GameObject* child : root->GetChildren())
		if (child->GetName() == name) return child;
	return nullptr;
}

/**
 * @brief ファイルを作らず、プレハブJSONのUUID・階層・参照の付け替えを検証する
 * @return 成功なら0、失敗なら1
 */
int main()
{
	SceneManager& manager = SceneManager::GetInstance();
	const auto originalDirectory = std::filesystem::current_path();
	try
	{
		ComponentFactory::RegisterComponents();
		REGISTER_COMPONENT(PrefabProbe)
		// 既存シーンを読まない空のSceneで、保存ファイルを作らずJSON版だけを試す。
		const auto fixture = originalDirectory.parent_path() / "x64" / "PrefabTests" / "fixture";
		std::filesystem::create_directories(fixture);
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(TITLE);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "Scene was not created");

		GameObject* root = GameObject::Instantiate("PrefabRoot");
		GameObject* childA = GameObject::Instantiate("ChildA");
		GameObject* childB = GameObject::Instantiate("ChildB");
		childA->GetTransform()->SetParent(root->GetTransform(), false);
		childB->GetTransform()->SetParent(root->GetTransform(), false);
		PrefabProbe* originalProbe = childA->AddComponent<PrefabProbe>();
		originalProbe->target.Set(childB);
		originalProbe->value = 2.5f;
		scene->UpdateEditor(0.0f);

		const auto prefabJson = PrefabUtility::BuildPrefabJson(root);
		Require(prefabJson["Objects"].size() == 3, "Prefab must contain the root and two children");
		GameObject* first = PrefabUtility::InstantiatePrefabJson(prefabJson);
		GameObject* second = PrefabUtility::InstantiatePrefabJson(prefabJson);
		Require(first && second, "Prefab instantiation failed");
		// StartEditorの親UUID解決は全オブジェクトがシーンへ入った後に行う。
		scene->UpdateEditor(0.0f);

		GameObject* firstA = FindChild(first, "ChildA");
		GameObject* firstB = FindChild(first, "ChildB");
		GameObject* secondA = FindChild(second, "ChildA");
		GameObject* secondB = FindChild(second, "ChildB");
		Require(firstA && firstB && secondA && secondB, "Generated children were not resolved");
		std::unordered_set<std::string> uuids;
		for (GameObject* object : { root, childA, childB, first, firstA, firstB, second, secondA, secondB })
			uuids.insert(object->GetUUID());
		Require(uuids.size() == 9, "All nine UUIDs must be distinct");
		Require(firstA->GetParent() == first && firstB->GetParent() == first &&
			secondA->GetParent() == second && secondB->GetParent() == second,
			"Each child must belong to its own root");
		Require(firstA->GetComponent<PrefabProbe>()->target.Get() == firstB &&
			secondA->GetComponent<PrefabProbe>()->target.Get() == secondB,
			"Internal references must stay within each instance");
		Require(firstA->GetComponent<PrefabProbe>()->value == 2.5f, "Float property was not restored");

		GameObject* outside = GameObject::Instantiate("Outside");
		scene->UpdateEditor(0.0f);
		originalProbe->target.Set(outside);
		const auto externalJson = PrefabUtility::BuildPrefabJson(root);
		bool cleared = false;
		for (const auto& component : externalJson["Objects"][1]["Components"])
			if (component.value("Type", "") == "PrefabProbe") cleared = component.value("Target", "missing") == "";
		Require(cleared, "External target UUID must be cleared");

		root->GetTransform()->SetParent(outside->GetTransform(), false);
		const auto nestedJson = PrefabUtility::BuildPrefabJson(root);
		bool rootDetached = false;
		for (const auto& component : nestedJson["Objects"][0]["Components"])
			if (component.value("Type", "") == "Transform") rootDetached = component.value("ParentUUID", "missing") == "";
		Require(rootDetached, "Prefab root must not retain its scene parent");

		manager.Shutdown();
		std::filesystem::current_path(originalDirectory);
		std::cout << "PrefabTests passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		manager.Shutdown();
		std::filesystem::current_path(originalDirectory);
		std::cerr << "PrefabTests failed: " << error.what() << '\n';
		return 1;
	}
}
