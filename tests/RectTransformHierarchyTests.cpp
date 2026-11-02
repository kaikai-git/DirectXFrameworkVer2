#include "ComponentFactory.h"
#include "GameObject.h"
#include "Prefab/PrefabUtility.h"
#include "SceneManager.h"
#include "UI/RectTransform.h"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

class DrawOrderProbe : public Component
{
	DECLARE_COMPONENT(DrawOrderProbe)
public:
	/**
	 * @brief UI描画時の訪問順を記録する
	 * @param owner 所有するGameObject
	 * @param order 記録先
	 * @param name 識別名
	 */
	DrawOrderProbe(GameObject* owner, std::vector<std::string>* order, std::string name)
		: Component(owner), mOrder(order), mName(std::move(name)) {}
	void DrawUI(Renderer*) override { mOrder->push_back(mName); }
private:
	std::vector<std::string>* mOrder;
	std::string mName;
};

/**
 * @brief 条件が破れた操作を例外で報告する
 * @param condition 成功条件
 * @param message 失敗時の説明
 */
static void Require(bool condition, const char* message)
{
	if (!condition)
	{
		throw std::runtime_error(message);
	}
}

/**
 * @brief 浮動小数点の矩形座標を許容差内で比較する
 * @param actual 実際の値
 * @param expected 期待値
 * @param message 失敗時の説明
 */
static void RequireNear(float actual, float expected, const char* message)
{
	Require(std::fabs(actual - expected) < 0.001f, message);
}

/**
 * @brief 描画とマウス判定で使う画面サイズそれぞれの親中心基準を確認する
 * @param parent 親のRectTransform
 * @param child 子のRectTransform
 * @param width 画面の幅
 * @param height 画面の高さ
 */
static void RequireChildRect(RectTransform* parent, RectTransform* child, float width, float height)
{
	const UIRect parentRect = parent->ResolveRect(width, height);
	const UIRect childRect = child->ResolveRect(width, height);
	const auto& position = child->GetAnchoredPosition();
	const auto& size = child->GetSize();
	const auto& pivot = child->GetPivot();
	RequireNear(childRect.left, parentRect.left + parentRect.width * 0.5f + position.x - size.x * pivot.x,
		"Child X must use parent center");
	RequireNear(childRect.top, parentRect.top + parentRect.height * 0.5f + position.y - size.y * pivot.y,
		"Child Y must use parent center");
}

/**
 * @brief UI親子の座標・描画・保存・破棄・プレハブ復元を実オブジェクトで確認する
 * @return 成功なら0、失敗なら1
 */
int main()
{
	auto& manager = SceneManager::GetInstance();
	const auto projectDir = std::filesystem::current_path();
	try
	{
		ComponentFactory::RegisterComponents();
		// 本番シーンに依存しない空の作業ディレクトリでTitleSceneを生成する。
		const auto fixture = projectDir.parent_path() / "x64/RectTransformHierarchyTests/fixture";
		std::filesystem::create_directories(fixture);
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(SceneName::Title);
		manager.ApplyPendingChanges();
		std::filesystem::current_path(projectDir);
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "Scene was not created");

		GameObject* childObject = GameObject::Instantiate("Child", GameObjectSpace::UI);
		GameObject* parentObject = GameObject::Instantiate("Parent", GameObjectSpace::UI);
		GameObject* otherObject = GameObject::Instantiate("Other", GameObjectSpace::UI);
		auto* child = childObject->GetRectTransform();
		auto* parent = parentObject->GetRectTransform();
		auto* other = otherObject->GetRectTransform();
		child->SetAnchoredPosition({ 10.0f, -5.0f });
		child->SetSize({ 40.0f, 20.0f });
		child->SetPivot({ 0.25f, 0.5f });
		const UIRect rootRect = child->ResolveRect(1280.0f, 720.0f);
		RequireNear(rootRect.left, 640.0f, "Root X changed");
		RequireNear(rootRect.top, 345.0f, "Root Y changed");
		parent->SetAnchoredPosition({ 100.0f, 50.0f });
		parent->SetSize({ 200.0f, 100.0f });
		parent->SetPivot({ 0.0f, 1.0f });
		child->SetParent(parent, false);
		RequireNear(parent->ResolveRect(1280.0f, 720.0f).left, 740.0f, "Parent X changed");
		RequireNear(parent->ResolveRect(1280.0f, 720.0f).top, 310.0f, "Parent Y changed");
		RequireNear(child->ResolveRect(1280.0f, 720.0f).left, 840.0f, "Child X calculation changed");
		RequireNear(child->ResolveRect(1280.0f, 720.0f).top, 345.0f, "Child Y calculation changed");
		Require(child->GetAnchoredPosition().x == 10.0f && childObject->GetParent() == parentObject,
			"Local position or UI parent changed on false reparent");
		Require(parentObject->GetChildren().size() == 1 && parentObject->GetChildren()[0] == childObject,
			"UI children not exposed to hierarchy");
		RequireChildRect(parent, child, 1280.0f, 720.0f);
		RequireChildRect(parent, child, 1000.0f, 500.0f);
		const UIRect beforeResize = child->ResolveRect(1280.0f, 720.0f);
		parent->SetSize({ 300.0f, 140.0f });
		parent->SetPivot({ 1.0f, 0.0f });
		parent->SetAnchoredPosition({ 120.0f, 80.0f });
		RequireChildRect(parent, child, 1280.0f, 720.0f);
		RequireChildRect(parent, child, 1000.0f, 500.0f);
		Require(child->ResolveRect(1280.0f, 720.0f).left != beforeResize.left,
			"Child must follow parent changes");

		other->SetAnchoredPosition({ -130.0f, 25.0f });
		const UIRect beforeReparent = child->ResolveRect(1280.0f, 720.0f);
		child->SetParent(other, true);
		RequireNear(child->ResolveRect(1280.0f, 720.0f).left, beforeReparent.left,
			"True reparent changed screen X");
		RequireNear(child->ResolveRect(1280.0f, 720.0f).top, beforeReparent.top,
			"True reparent changed screen Y");
		RequireNear(child->ResolveRect(1000.0f, 500.0f).left, beforeReparent.left - 140.0f,
			"Screen-size-independent reparent failed");
		child->SetParent(nullptr, true);
		RequireNear(child->ResolveRect(1280.0f, 720.0f).left, beforeReparent.left,
			"Detaching parent changed screen X");
		const auto beforeFalsePosition = child->GetAnchoredPosition();
		child->SetParent(parent, false);
		Require(child->GetAnchoredPosition() == beforeFalsePosition,
			"False reparent changed AnchoredPosition");
		const auto localPosition = child->GetAnchoredPosition();
		child->SetParent(child, true);
		parent->SetParent(child, true);
		Require(child->GetParent() == parent && parent->GetParent() == nullptr,
			"Self or descendant cycle was accepted");
		Require(child->GetAnchoredPosition() == localPosition, "Rejected cycle changed local position");

		std::vector<std::string> drawOrder;
		childObject->AddComponent<DrawOrderProbe>(&drawOrder, "child");
		parentObject->AddComponent<DrawOrderProbe>(&drawOrder, "parent");
		scene->UpdateEditor(0.0f);
		scene->DrawUI(nullptr);
		Require(drawOrder == std::vector<std::string>({ "parent", "child" }),
			"UI must draw parent before earlier-created child");
		drawOrder.clear();
		parentObject->SetActive(false);
		Require(!childObject->IsActive(), "Inactive parent must disable child");
		scene->DrawUI(nullptr);
		Require(drawOrder.empty(), "Inactive UI branch was drawn");
		parentObject->SetActive(true);
		GameObject* hiddenBranch = GameObject::Instantiate("NonUILayer", GameObjectSpace::UI);
		GameObject* hiddenChild = GameObject::Instantiate("HiddenChild", GameObjectSpace::UI);
		hiddenBranch->SetLayer(Layer::GameObject);
		hiddenChild->GetRectTransform()->SetParent(hiddenBranch->GetRectTransform(), false);
		hiddenChild->AddComponent<DrawOrderProbe>(&drawOrder, "hidden");
		scene->UpdateEditor(0.0f);
		drawOrder.clear();
		scene->DrawUI(nullptr);
		Require(drawOrder == std::vector<std::string>({ "parent", "child" }),
			"Non-UI parent branch must not draw its UI child");

		const auto savedParent = parentObject->SaveGameObject();
		const auto savedChild = childObject->SaveGameObject();
		const UIRect savedRect = child->ResolveRect(1280.0f, 720.0f);
		const auto prefabJson = PrefabUtility::BuildPrefabJson(parentObject);
		Require(prefabJson["Objects"].size() == 2, "UI prefab must include child");
		std::filesystem::current_path(fixture);
		Require(PrefabUtility::SavePrefab(parentObject, "UIHierarchyProbe"), "UI prefab save failed");
		GameObject* prefabRoot = PrefabUtility::InstantiatePrefab("UIHierarchyProbe");
		std::filesystem::current_path(projectDir);
		Require(prefabRoot != nullptr, "UI prefab instantiation failed");
		scene->UpdateEditor(0.0f);
		Require(prefabRoot->GetChildren().size() == 1 &&
			prefabRoot->GetChildren()[0]->GetParent() == prefabRoot,
			"UI prefab parent was not restored");
		RequireNear(prefabRoot->GetChildren()[0]->GetRectTransform()->ResolveRect(1280.0f, 720.0f).left,
			savedRect.left, "UI prefab position changed");

		GameObject* destroyParent = GameObject::Instantiate("DestroyParent", GameObjectSpace::UI);
		GameObject* destroyChild = GameObject::Instantiate("DestroyChild", GameObjectSpace::UI);
		destroyChild->GetRectTransform()->SetParent(destroyParent->GetRectTransform(), false);
		destroyChild->Destroy();
		Require(destroyParent->GetChildren().empty(), "Destroyed child remained in parent list");
		GameObject* nextChild = GameObject::Instantiate("NextChild", GameObjectSpace::UI);
		nextChild->GetRectTransform()->SetParent(destroyParent->GetRectTransform(), false);
		destroyParent->Destroy();
		Require(nextChild->IsDestroyed(), "Destroying parent must destroy child");

		// 新しいシーンでUUIDを解決し、同一シーン中の元オブジェクトへ誤接続しないことも確認する。
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(SceneName::Title);
		manager.ApplyPendingChanges();
		std::filesystem::current_path(projectDir);
		scene = manager.GetCurrentScene();
		scene->LoadSceneFromJson({ { "Objects", nlohmann::json::array({ savedChild, savedParent }) } });
		scene->UpdateEditor(0.0f);
		GameObject* loadedChild = scene->FindGameObjectByUUID(savedChild.at("Uuid").get<std::string>());
		GameObject* loadedParent = scene->FindGameObjectByUUID(savedParent.at("Uuid").get<std::string>());
		Require(loadedChild && loadedParent && loadedChild->GetParent() == loadedParent,
			"Saved UI parent was not restored");
		RequireNear(loadedChild->GetRectTransform()->ResolveRect(1280.0f, 720.0f).left,
			savedRect.left, "Loaded UI position changed");
		auto oldJson = savedChild;
		for (auto& component : oldJson["Components"])
		{
			if (component.value("Type", "") == "RectTransform")
			{
				component.erase("ParentUUID");
			}
		}
		oldJson["Uuid"] = GameObject::GenerateUUID();
		GameObject* legacy = scene->LoadGameObjectFromJson(oldJson);
		scene->UpdateEditor(0.0f);
		Require(legacy->GetParent() == nullptr, "Old JSON without ParentUUID must remain root");
		GameObject* missingParent = GameObject::Instantiate("MissingParent", GameObjectSpace::UI);
		missingParent->GetRectTransform()->LoadComponent({ { "ParentUUID", "missing-ui-parent" } });
		scene->UpdateEditor(0.0f);
		Require(missingParent->GetParent() == nullptr &&
			missingParent->GetRectTransform()->SaveComponent().at("ParentUUID") == "missing-ui-parent",
			"Unresolved parent UUID must be retained");
		manager.Uninit();
		std::cout << "PASS: UI rect hierarchy, draw order, lifecycle, serialization and prefab\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		manager.Uninit();
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
