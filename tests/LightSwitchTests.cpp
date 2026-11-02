#include "Component/Gimmick/LightCircuit.h"
#include "Component/Gimmick/LightSwitch.h"
#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "LightComponent.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "Transform.h"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

using DirectX::SimpleMath::Quaternion;
using DirectX::SimpleMath::Vector3;

/** @brief 条件不成立時にテストを中断し、失敗した操作を報告する */
static void Require(bool condition, const char* message)
{
	if (!condition)
	{
		throw std::runtime_error(message);
	}
}

/** @brief 複数スイッチ・複数ライトの回路で、切り替え・見た目・保存・無効時の扱いを検証する */
int main()
{
	const auto projectDir = std::filesystem::current_path();
	auto& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		// 本番シーンの敵や演出を起動しないよう、シーンJSONの無い場所で空のシーンを開く。
		const auto fixture = projectDir.parent_path() / "x64/LightSwitchTests/fixture";
		std::filesystem::create_directories(fixture);
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(SceneName::Title);
		manager.ApplyPendingChanges();
		std::filesystem::current_path(projectDir);
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "Fixture scene missing");

		// プレハブと同じく、ボタンを子に持つ壁スイッチを作る。
		auto makeSwitch = [](const std::string& name, GameObject*& outButton)
		{
			GameObject* switchObject = GameObject::Instantiate(name);
			outButton = GameObject::Instantiate(name + "Button");
			outButton->GetTransform()->SetParent(switchObject->GetTransform(), false);
			auto* lightSwitch = switchObject->AddComponent<LightSwitch>();
			lightSwitch->LoadComponent({{"ButtonObject", outButton->GetUUID()}});
			return lightSwitch;
		};
		GameObject* buttonA = nullptr;
		GameObject* buttonB = nullptr;
		GameObject* buttonLone = nullptr;
		LightSwitch* switchA = makeSwitch("SwitchA", buttonA);
		LightSwitch* switchB = makeSwitch("SwitchB", buttonB);
		LightSwitch* loneSwitch = makeSwitch("LoneSwitch", buttonLone);

		// ランプのプレハブと同じく、光源を子に持つランプと、光源を直接持つライトを用意する。
		GameObject* lamp = GameObject::Instantiate("Lamp");
		GameObject* bulb = GameObject::Instantiate("BulbLight");
		bulb->GetTransform()->SetParent(lamp->GetTransform(), false);
		auto* bulbLight = bulb->AddComponent<LightComponent>();
		GameObject* plain = GameObject::Instantiate("PlainLight");
		auto* plainLight = plain->AddComponent<LightComponent>();
		GameObject* other = GameObject::Instantiate("OtherLight");
		auto* otherLight = other->AddComponent<LightComponent>();

		// 2つのスイッチで2つのライトを操作する回路。存在しない参照も混ぜて安全性を確かめる。
		GameObject* circuitObject = GameObject::Instantiate("KitchenCircuit");
		auto* circuit = circuitObject->AddComponent<LightCircuit>();
		circuit->LoadComponent({
			{"IsOn", false},
			{"Switches", nlohmann::json::array({ switchA->GetOwner()->GetUUID(), switchB->GetOwner()->GetUUID() })},
			{"Lights", nlohmann::json::array({ lamp->GetUUID(), plain->GetUUID(), "missing-light" })}});

		// ボタンの期待する姿勢を、同じ変換で求めて比べる。
		GameObject* reference = GameObject::Instantiate("RotationReference");
		auto expectedRotation = [reference](const Vector3& euler)
		{
			reference->GetTransform()->SetLocalRotation(euler);
			return reference->GetTransform()->GetLocalRotation();
		};
		auto hasRotation = [](GameObject* button, const Quaternion& expected)
		{
			return std::fabs(button->GetTransform()->GetLocalRotation().Dot(expected)) > 0.9999f;
		};
		const Quaternion onRotation = expectedRotation(Vector3(-10.0f, 0.0f, 0.0f));
		const Quaternion offRotation = expectedRotation(Vector3(10.0f, 0.0f, 0.0f));

		scene->StartEditor();
		Require(!bulbLight->IsEnabled() && !plainLight->IsEnabled(), "Edit start must apply the saved off state, including child lights");
		Require(otherLight->IsEnabled(), "Lights outside the circuit must not change");
		Require(hasRotation(buttonA, offRotation) && hasRotation(buttonB, offRotation), "Buttons must show the off state");

		scene->StartRuntime();
		switchA->OnInteracted();
		Require(circuit->IsOn() && bulbLight->IsEnabled() && plainLight->IsEnabled(), "Switch A must turn the circuit on");
		Require(hasRotation(buttonA, onRotation) && hasRotation(buttonB, onRotation), "Every switch in the circuit must show the on state");
		switchB->OnInteracted();
		Require(!circuit->IsOn() && !bulbLight->IsEnabled() && !plainLight->IsEnabled(), "Switch B must turn the same circuit off");

		// PlayerDetectorと同じ呼び出し口でも切り替わる。
		static_cast<IInteracted*>(switchA)->OnInteracted(nullptr);
		Require(circuit->IsOn(), "Interactor overload must toggle the circuit");

		// 1つのスイッチが複数の回路に入っている場合は、すべての回路を切り替える。
		GameObject* hallObject = GameObject::Instantiate("HallCircuit");
		auto* hallCircuit = hallObject->AddComponent<LightCircuit>();
		hallCircuit->LoadComponent({
			{"Switches", nlohmann::json::array({ switchA->GetOwner()->GetUUID() })},
			{"Lights", nlohmann::json::array({ other->GetUUID() })}});
		scene->StartEditor();
		Require(!otherLight->IsEnabled(), "Hall circuit must start off");
		switchA->OnInteracted();
		Require(!circuit->IsOn() && hallCircuit->IsOn() && otherLight->IsEnabled(), "Switch must toggle every circuit that contains it");

		// 無効なスイッチと無効な回路は反応しない。
		switchA->SetEnabled(false);
		switchA->OnInteracted();
		Require(!circuit->IsOn() && hallCircuit->IsOn(), "Disabled switch must not toggle");
		switchA->SetEnabled(true);
		circuit->SetEnabled(false);
		switchB->OnInteracted();
		Require(!circuit->IsOn(), "Disabled circuit must not toggle");
		circuit->SetEnabled(true);

		// どの回路にも入っていないスイッチを押しても、何も変わらない。
		loneSwitch->OnInteracted();
		Require(!circuit->IsOn() && hallCircuit->IsOn(), "Unregistered switch must not change circuits");

		// 参照リストは、存在しない参照も含めてUUIDのまま保存・復元できる。
		const nlohmann::json saved = circuit->SaveComponent();
		Require(saved.at("Switches").size() == 2 && saved.at("Lights").size() == 3 &&
			saved.at("Lights")[2] == "missing-light", "Reference lists must be saved as UUID arrays");
		GameObject* restoredObject = GameObject::Instantiate("RestoredCircuit");
		auto* restored = restoredObject->AddComponent<LightCircuit>();
		restored->LoadComponent(saved);
		Require(restored->ContainsSwitch(switchA->GetOwner()) && restored->ContainsSwitch(switchB->GetOwner()) &&
			!restored->ContainsSwitch(loneSwitch->GetOwner()), "Restored circuit must keep its switches");
		restored->SetEnabled(false);

		// Edit・Pause中にInspectorで初期状態を変えると、その場でライトへ反映される。
		circuit->LoadComponent({{"IsOn", true}});
		circuit->UpdateEditor(0.0f);
		Require(bulbLight->IsEnabled() && plainLight->IsEnabled() && hasRotation(buttonA, onRotation), "Inspector change must apply immediately");

		// 複合プレハブと同じく、回路の子にランプとスイッチを置くだけで、参照リスト無しに紐付く。
		GameObject* compositeRoot = GameObject::Instantiate("LightAndSwitch");
		auto* compositeCircuit = compositeRoot->AddComponent<LightCircuit>();
		GameObject* compositeLamp = GameObject::Instantiate("CompositeLamp");
		compositeLamp->GetTransform()->SetParent(compositeRoot->GetTransform(), false);
		GameObject* compositeBulb = GameObject::Instantiate("CompositeBulb");
		compositeBulb->GetTransform()->SetParent(compositeLamp->GetTransform(), false);
		auto* compositeLight = compositeBulb->AddComponent<LightComponent>();
		GameObject* compositeButton = nullptr;
		LightSwitch* compositeSwitch = makeSwitch("CompositeSwitch", compositeButton);
		compositeSwitch->GetOwner()->GetTransform()->SetParent(compositeRoot->GetTransform(), false);
		scene->StartEditor();
		Require(!compositeLight->IsEnabled() && hasRotation(compositeButton, offRotation), "Child lights and switches must follow the circuit start state");
		Require(compositeCircuit->ContainsSwitch(compositeSwitch->GetOwner()), "Child switch must belong to the parent circuit");
		const bool kitchenWasOn = circuit->IsOn();
		compositeSwitch->OnInteracted();
		Require(compositeCircuit->IsOn() && compositeLight->IsEnabled() && hasRotation(compositeButton, onRotation), "Child switch must toggle its parent circuit");
		Require(circuit->IsOn() == kitchenWasOn, "Child switch must not toggle other circuits");
		// 子の自動登録を切ると、親子関係だけでは紐付かない。
		compositeCircuit->LoadComponent({{"CollectChildren", false}});
		Require(!compositeCircuit->ContainsSwitch(compositeSwitch->GetOwner()), "Disabled child collection must ignore child switches");
		compositeCircuit->LoadComponent({{"CollectChildren", true}});

		// シーン読み込み直後と同じく、回路より後に開始されるランプの子が親子関係を後から解決する場合でも、
		// Play開始後の最初の更新で初期状態が反映される。
		GameObject* lateCircuitObject = GameObject::Instantiate("LateCircuit");
		auto* lateCircuit = lateCircuitObject->AddComponent<LightCircuit>();
		scene->LoadGameObjectFromJson({
			{"Name", "LateLamp"}, {"Uuid", "late-lamp-0001"},
			{"Components", nlohmann::json::array({ {{"Type", "Transform"}, {"ParentUUID", ""}} })}});
		GameObject* lateBulb = scene->LoadGameObjectFromJson({
			{"Name", "LateBulb"}, {"Uuid", "late-bulb-0001"},
			{"Components", nlohmann::json::array({
				{{"Type", "Transform"}, {"ParentUUID", "late-lamp-0001"}},
				{{"Type", "LightComponent"}} })}});
		lateCircuit->LoadComponent({{"IsOn", false}, {"Lights", nlohmann::json::array({ "late-lamp-0001" })}});
		auto* lateLight = lateBulb->GetComponent<LightComponent>();
		Require(lateLight && lateLight->IsEnabled(), "Late light must start enabled before the circuit applies");
		scene->StartRuntime();
		lateCircuit->UpdateRuntime(0.0f);
		Require(!lateLight->IsEnabled(), "First runtime update must apply the initial state to lights resolved after the circuit started");

		manager.Uninit();
		std::cout << "PASS: edit start state, child lights, two switches, button visuals, interactor overload, "
			"multiple circuits, disabled switch/circuit, unregistered switch, save/load, inspector change, child collection, late hierarchy\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
