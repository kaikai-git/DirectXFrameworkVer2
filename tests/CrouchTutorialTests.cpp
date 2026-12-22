#include "Asset/AssetRegistry.h"
#include "Camera/FirstPersonCamera.h"
#include "CapsuleCollider.h"
#include "Component/Environment/VentCoverBehaviour.h"
#include "Component/GameFlow/CrouchTutorialTrigger.h"
#include "Component/UI/ActionHintBanner.h"
#include "ComponentFactory.h"
#include "EngineTestSupport.h"
#include "GameObject.h"
#include "Image.h"
#include "InputAction.h"
#include "Player/PlayerMover.h"
#include "Renderer.h"
#include "Transform.h"
#include "UIText.h"
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include "RuntimeTestSupport.h"

using DirectX::SimpleMath::Vector3;

namespace
{
	constexpr float Epsilon = 0.001f;
	// AlphaSceneに保存されているダクト入口・出口のカバーとプレイヤーのUUID
	const std::string EntranceCoverUuid = "3e784b2b-da29-4945-8bac-66a6c8a29917";
	const std::string ExitCoverUuid = "4ad4d2a3-d7c3-4c86-9c24-ea82bc86157d";
	const std::string PlayerUuid = "c616a1c5-ef96c094-79026e06-6422b563";

	bool squatRequested = false;

	bool Near(float a, float b)
	{
		return std::fabs(a - b) <= Epsilon;
	}

	/** @brief 検証に使う操作ガイドのフィクスチャ */
	struct HintFixture
	{
		ActionHintBanner* banner = nullptr;
		CrouchTutorialTrigger* trigger = nullptr;
		Image* band = nullptr;
		Image* key = nullptr;
		UIText* label = nullptr;
		PlayerMover* mover = nullptr;
		VentCoverBehaviour* cover = nullptr;
	};

	/**
	 * @brief 実際のゲームループと同じく、操作ガイドの判定と表示を1フレーム分進める
	 * @param fixture 更新する操作ガイドのフィクスチャ
	 * @param deltaTime フレームの経過時間
	 */
	void Step(const HintFixture& fixture, float deltaTime)
	{
		StepRuntime(fixture.trigger, deltaTime);
		StepRuntime(fixture.banner, deltaTime);
	}

	/**
	 * @brief しゃがみボタンを1回押し、立ち・しゃがみの遷移を最後まで進める
	 * @param mover 操作するPlayerMover
	 */
	void ToggleSquat(PlayerMover* mover)
	{
		squatRequested = true;
		mover->RequestSquat();
		squatRequested = false;
		mover->UpdateSquat(1.0f);
	}

	/**
	 * @brief カバーを長押しで外しきる
	 * @param cover 外すカバー
	 */
	void RemoveCover(VentCoverBehaviour* cover)
	{
		cover->OnInteracting(nullptr);
		StepRuntime(cover, 10.0f);
		Require(cover->IsRemoved(), "Fixture cover must come off");
	}

	/**
	 * @brief リトライと同じく、操作ガイドとカバーを初期状態からやり直す
	 * @param fixture やり直す操作ガイドのフィクスチャ
	 */
	void Restart(const HintFixture& fixture)
	{
		fixture.cover->StartRuntime();
		fixture.banner->StartRuntime();
		fixture.trigger->StartRuntime();
	}

	/**
	 * @brief 操作ガイドのUI要素が表示されているかと、バナー・文字の不透明度を確認する
	 * @param fixture 確認する操作ガイドのフィクスチャ
	 * @param opacity 期待する不透明度。0ならUI要素がすべて無効になっていること
	 * @param message 失敗時のメッセージ
	 */
	void RequireOpacity(const HintFixture& fixture, float opacity, const std::string& message)
	{
		const bool visible = opacity > 0.0f;
		Require(fixture.band->IsEnabled() == visible && fixture.key->IsEnabled() == visible &&
			fixture.label->IsEnabled() == visible, message + " (visibility)");
		if (visible)
		{
			Require(Near(fixture.band->GetColor().w, opacity) && Near(fixture.key->GetColor().w, opacity) &&
				Near(fixture.label->GetOpacity(), opacity), message + " (opacity)");
		}
	}

	/**
	 * @brief AlphaSceneの操作ガイドの設定が、入口側のカバーとHUDのCanvasを指していることを確認し、操作ガイドのUI要素を読み込む
	 * @param scene 読み込み先のテストシーン
	 * @param projectDir プロジェクトのフォルダー
	 */
	void LoadSceneHint(Scene* scene, const std::filesystem::path& projectDir)
	{
		std::ifstream file(projectDir / "Json/AlphaScene.json");
		nlohmann::json data;
		file >> data;

		int triggerCount = 0;
		for (const nlohmann::json& object : data.at("Objects"))
		{
			const std::string name = object.value("Name", "");
			if (!name.starts_with("ActionHint") && name != "CrouchTutorial")
			{
				continue;
			}
			for (const nlohmann::json& component : object.at("Components"))
			{
				if (component.value("Type", "") == "CrouchTutorialTrigger")
				{
					++triggerCount;
					// 出口側はダクトの中からしゃがんだまま外すため、入口側だけで表示する。
					Require(component.value("VentCoverObject", "") == EntranceCoverUuid, "Tutorial must watch the duct entrance cover");
					Require(component.value("VentCoverObject", "") != ExitCoverUuid, "Tutorial must not watch the duct exit cover");
					Require(component.value("GamepadIconKey", "") == "prompt_pad_r3", "Pad icon must show the right stick press");
					Require(component.value("KeyboardIconKey", "") == "prompt_key_c", "Keyboard icon must show the C key");
				}
				// ゲームオーバーや起床演出で照準などと一緒に隠れるよう、HUDのCanvasの下に置く。
				if (component.value("Type", "") == "RectTransform" && (name == "ActionHintBanner" || name == "CrouchTutorial"))
				{
					Require(component.value("ParentUUID", "") == "e174344f-8d9a7b94-21d592cc-aa4a7701", name + " must belong to the HUD canvas");
				}
			}
			scene->LoadGameObjectFromJson(object);
		}
		Require(triggerCount == 1, "AlphaScene must have exactly one crouch tutorial");
	}

	/**
	 * @brief カバーが外れてから操作ガイドが出て、しゃがむと消え、同じプレイ中は再び出ないことを確認する
	 * @param fixture 検証する操作ガイドのフィクスチャ
	 */
	void TestCrouchHidesHint(const HintFixture& fixture)
	{
		// Play開始時は配置確認の表示を隠す。
		RequireOpacity(fixture, 0.0f, "Play start must hide the hint");
		Require(!fixture.banner->IsShowing(), "Banner must start hidden");

		// カバーが付いている間は出さない。
		Step(fixture, 5.0f);
		Require(!fixture.banner->IsShowing(), "Hint must wait for the cover");

		// 外れたことを検出してから0.5秒待って出す。
		RemoveCover(fixture.cover);
		Step(fixture, 0.0f);
		Step(fixture, 0.4f);
		Require(!fixture.banner->IsShowing(), "Hint must wait for the show delay");
		Step(fixture, 0.2f);
		Require(fixture.banner->IsShowing(), "Hint must appear after the show delay");
		// 同じフレームでフェードインが0.2秒分（0.25秒中）進む。
		RequireOpacity(fixture, 0.8f, "Hint must fade in");
		Require(fixture.label->GetText() == reinterpret_cast<const char*>(u8"しゃがむ"), "Hint label mismatch");
		// テストではInputSystemを初期化しないため、既定のゲームパッドの画像になる。
		Require(InputSystem::GetActiveDevice() == DeviceType::GamePad, "Test expects the default gamepad device");
		Require(fixture.key->SaveComponent().at("ImagePass") == "prompt_pad_r3", "Pad icon must be shown while using the gamepad");
		Step(fixture, 0.1f);
		RequireOpacity(fixture, 1.0f, "Hint must finish fading in");

		// UI操作中は表示したキーが効かないため見た目だけ隠し、戻れば再び見せる。
		InputAction::ChangeActionMap(ActionMap::UI);
		Step(fixture, 0.0f);
		RequireOpacity(fixture, 0.0f, "Hint must hide during UI input");
		Require(fixture.banner->IsShowing(), "Hiding for UI input must keep the hint state");
		InputAction::ChangeActionMap(ActionMap::Player);
		Step(fixture, 0.0f);
		RequireOpacity(fixture, 1.0f, "Hint must come back with player input");

		// しゃがみきってから0.5秒は表示を残し、その後フェードアウトする。
		ToggleSquat(fixture.mover);
		Require(Near(fixture.mover->GetCrouchAmount(), 1.0f), "Player must be fully crouched");
		Step(fixture, 0.0f);
		Step(fixture, 0.3f);
		RequireOpacity(fixture, 1.0f, "Hint must stay briefly after crouching");
		Step(fixture, 0.3f);
		Require(fixture.banner->IsShowing(), "Hint must fade out instead of vanishing");
		RequireOpacity(fixture, 0.25f, "Hint must fade out after crouching");
		Step(fixture, 0.2f);
		Require(!fixture.banner->IsShowing(), "Hint must finish fading out");
		RequireOpacity(fixture, 0.0f, "Faded hint must disable its parts");

		// 操作ガイドを終えた後は、立ち上がっても同じプレイ中は出さない。
		ToggleSquat(fixture.mover);
		Require(Near(fixture.mover->GetCrouchAmount(), 0.0f), "Player must stand up again");
		Step(fixture, 20.0f);
		Require(!fixture.banner->IsShowing(), "Hint must not come back in the same play");
	}

	/**
	 * @brief リトライ後にも操作ガイドが出て、しゃがまなくても最大表示時間で消えることを確認する
	 * @param fixture 検証する操作ガイドのフィクスチャ
	 */
	void TestTimeoutAfterRetry(const HintFixture& fixture)
	{
		Restart(fixture);
		RemoveCover(fixture.cover);
		Step(fixture, 0.0f);
		Step(fixture, 0.6f);
		Require(fixture.banner->IsShowing(), "Hint must appear again after retry");

		// 最大表示時間（12秒）の手前では残り、超えるとフェードアウトして消える。
		Step(fixture, 11.5f);
		Require(fixture.banner->IsShowing(), "Hint must stay before the time limit");
		Step(fixture, 0.6f);
		Require(!fixture.banner->IsShowing(), "Hint must disappear after the time limit");
		RequireOpacity(fixture, 0.0f, "Timed out hint must disable its parts");
	}

	/**
	 * @brief カバーが外れた時点ですでにしゃがんでいれば、操作ガイドを出さないことを確認する
	 * @param fixture 検証する操作ガイドのフィクスチャ
	 */
	void TestAlreadyCrouched(const HintFixture& fixture)
	{
		Restart(fixture);
		ToggleSquat(fixture.mover);
		Require(Near(fixture.mover->GetCrouchAmount(), 1.0f), "Player must be crouched before removal");
		RemoveCover(fixture.cover);
		Step(fixture, 0.0f);
		Step(fixture, 0.6f);
		Require(!fixture.banner->IsShowing(), "Crouching player must not get the hint");
		Step(fixture, 20.0f);
		Require(!fixture.banner->IsShowing(), "Skipped hint must stay hidden");
		RequireOpacity(fixture, 0.0f, "Skipped hint must keep its parts disabled");
	}
}

// OS入力だけを置き換え、しゃがみの入力をテストから直接与える。
ActionMap InputAction::sCurrentActionMap = ActionMap::Player;
bool InputAction::sIsEnabled = true;
void InputAction::Init(InputSystem*) {}
void InputAction::Bind(Action, const Binding&) {}
void InputAction::ChangeActionMap(ActionMap actionMap) { sCurrentActionMap = actionMap; }
bool InputAction::Triggered(Action action) { return sIsEnabled && action == Action::Squat && squatRequested; }
bool InputAction::Pressed(Action) { return false; }
bool InputAction::Released(Action) { return false; }
float InputAction::GetAxis(Action) { return 0.0f; }
DirectX::XMFLOAT2 InputAction::GetVector2(Action) { return { 0.0f, 0.0f }; }

/**
 * @brief ダクト入口のカバーを外した後のしゃがみ操作の操作ガイドを、AlphaSceneの設定で検証する
 * @return すべて成功した場合は0、それ以外は1
 */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		for (const char* sprite : { "prompt_key_c", "prompt_pad_r3", "hint_band" })
		{
			Require(!AssetRegistry::GetInstance().GetSpritePath(sprite).empty(), std::string(sprite) + " sprite must be registered");
		}
		Scene* scene = OpenEmptyScene(projectDir, projectDir.parent_path() / "x64/CrouchTutorialTests/fixture", SceneName::DebugScene);

		LoadSceneHint(scene, projectDir);

		// AlphaSceneと同じUUIDのプレイヤーと入口のカバーを置き、操作ガイドの参照先として解決させる。
		GameObject* player = GameObject::Instantiate("Player");
		player->LoadGameObject({ {"Name", "Player"}, {"Tag", 1}, {"Uuid", PlayerUuid} });
		player->AddComponent<CapsuleCollider>()->LoadComponent({
			{"Center", {{"x", 0.0f}, {"y", 2.5f}, {"z", 0.0f}}}, {"Height", 15.0f}, {"Radius", 2.0f} });
		GameObject* cameraObject = GameObject::Instantiate("Camera");
		cameraObject->GetTransform()->SetParent(player->GetTransform(), false);
		cameraObject->AddComponent<FirstPersonCamera>();
		PlayerMover* mover = player->AddComponent<PlayerMover>();
		mover->LoadComponent({ {"PlayerCamera", cameraObject->GetUUID()} });

		GameObject* coverObject = GameObject::Instantiate("ContainmentDuctEntranceLouver");
		coverObject->LoadGameObject({ {"Name", "ContainmentDuctEntranceLouver"}, {"Uuid", EntranceCoverUuid} });
		coverObject->GetTransform()->SetLocalPosition(Vector3(100.0f, 0.0f, 0.0f));
		VentCoverBehaviour* cover = coverObject->AddComponent<VentCoverBehaviour>();
		cover->LoadComponent({ {"RemoveDuration", 0.5f} });

		scene->StartEditor();
		HintFixture fixture;
		fixture.banner = scene->FindGameObjectByUUID("action-hint-banner-0001")->GetComponent<ActionHintBanner>();
		fixture.trigger = scene->FindGameObjectByUUID("crouch-tutorial-trigger-0001")->GetComponent<CrouchTutorialTrigger>();
		fixture.band = scene->FindGameObjectByUUID("action-hint-banner-band-0001")->GetComponent<Image>();
		fixture.key = scene->FindGameObjectByUUID("action-hint-banner-key-0001")->GetComponent<Image>();
		fixture.label = scene->FindGameObjectByUUID("action-hint-banner-label-0001")->GetComponent<UIText>();
		fixture.mover = mover;
		fixture.cover = cover;
		Require(fixture.banner && fixture.trigger && fixture.band && fixture.key && fixture.label, "Hint parts must load from AlphaScene");
		// Edit中は配置を確認できるよう、UI要素を表示したままにする。
		Require(fixture.band->IsEnabled() && fixture.key->IsEnabled() && fixture.label->IsEnabled(), "Edit preview must stay visible");

		InputAction::ChangeActionMap(ActionMap::Player);
		scene->StartRuntime();

		TestCrouchHidesHint(fixture);
		TestTimeoutAfterRetry(fixture);
		TestAlreadyCrouched(fixture);

		manager.Uninit();
		std::cout << "PASS: AlphaScene setup, show delay, fade, UI input hiding, crouch hide, retry, timeout, already crouched\n";
		std::cout.flush();
		// シーンを残したまま静的オブジェクトの破棄へ進むとプロセスが終了しない場合があるため、ここで終える。
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		std::_Exit(1);
	}
}
