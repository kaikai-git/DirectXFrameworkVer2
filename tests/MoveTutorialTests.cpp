#include "Asset/AssetRegistry.h"
#include "Camera/FirstPersonCamera.h"
#include "CapsuleCollider.h"
#include "Component/GameFlow/MoveTutorialTrigger.h"
#include "Component/GameFlow/WakeUpCutscene.h"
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

namespace
{
	constexpr float Epsilon = 0.001f;
	// AlphaSceneに保存されているプレイヤー・起床演出・HUDのCanvasのUUID
	const std::string PlayerUuid = "c616a1c5-ef96c094-79026e06-6422b563";
	const std::string CutsceneUuid = "wakeup-cutscene-0001";
	const std::string HudCanvasUuid = "e174344f-8d9a7b94-21d592cc-aa4a7701";

	bool dashPressed = false;

	bool Near(float a, float b)
	{
		return std::fabs(a - b) <= Epsilon;
	}

	/** @brief 1つの操作の操作ガイドを構成するバナーのUI要素 */
	struct BannerParts
	{
		ActionHintBanner* banner = nullptr;
		Image* band = nullptr;
		Image* key = nullptr;
		UIText* label = nullptr;
	};

	/** @brief 検証に使う操作ガイドのフィクスチャ */
	struct HintFixture
	{
		MoveTutorialTrigger* trigger = nullptr;
		BannerParts walk;
		BannerParts dash;
		PlayerMover* mover = nullptr;
		WakeUpCutscene* cutscene = nullptr;
	};

	/**
	 * @brief 実際のゲームループと同じく、操作ガイドの判定と2つのバナーの表示を1フレーム分進める
	 * @param fixture 更新する操作ガイドのフィクスチャ
	 * @param deltaTime フレームの経過時間
	 */
	void Step(const HintFixture& fixture, float deltaTime)
	{
		StepRuntime(fixture.trigger, deltaTime);
		StepRuntime(fixture.walk.banner, deltaTime);
		StepRuntime(fixture.dash.banner, deltaTime);
	}

	/**
	 * @brief 移動入力とダッシュ入力を与え、プレイヤーの移動状態と移動量を1フレーム分進める
	 * @param mover 操作するPlayerMover
	 * @param forward 前進の入力（0で停止）
	 * @param isDashPressed ダッシュのキーを押しているか
	 */
	void Move(PlayerMover* mover, float forward, bool isDashPressed)
	{
		dashPressed = isDashPressed;
		const DirectX::XMFLOAT2 input{ 0.0f, forward };
		mover->UpdateMoveState(input);
		mover->UpdateMove(input, 0.1f);
		dashPressed = false;
	}

	/**
	 * @brief AlphaSceneのバナーのUI要素をUUIDの接頭辞から取得する
	 * @param scene 読み込み済みのテストシーン
	 * @param prefix バナーのUUIDの接頭辞（walkまたはdash）
	 * @return 取得したバナーのUI要素
	 */
	BannerParts FindBanner(Scene* scene, const std::string& prefix)
	{
		BannerParts parts;
		parts.banner = scene->FindGameObjectByUUID(prefix + "-hint-banner-0001")->GetComponent<ActionHintBanner>();
		parts.band = scene->FindGameObjectByUUID(prefix + "-hint-banner-band-0001")->GetComponent<Image>();
		parts.key = scene->FindGameObjectByUUID(prefix + "-hint-banner-key-0001")->GetComponent<Image>();
		parts.label = scene->FindGameObjectByUUID(prefix + "-hint-banner-label-0001")->GetComponent<UIText>();
		Require(parts.banner && parts.band && parts.key && parts.label, prefix + " hint parts must load from AlphaScene");
		return parts;
	}

	/**
	 * @brief AlphaSceneの歩き・走りの操作ガイドがHUDの下にあり、起床演出と2つのバナーを指していることを確認して読み込む
	 * @param scene 読み込み先のテストシーン
	 * @param projectDir プロジェクトのフォルダー
	 */
	void LoadSceneHint(Scene* scene, const std::filesystem::path& projectDir)
	{
		std::ifstream file(projectDir / "Json/AlphaScene.json");
		nlohmann::json data;
		file >> data;

		int triggerCount = 0;
		float walkY = 0.0f;
		float dashY = 0.0f;
		for (const nlohmann::json& object : data.at("Objects"))
		{
			const std::string name = object.value("Name", "");
			if (!name.starts_with("WalkHint") && !name.starts_with("DashHint") && name != "MoveTutorial")
			{
				continue;
			}
			for (const nlohmann::json& component : object.at("Components"))
			{
				const std::string type = component.value("Type", "");
				if (type == "MoveTutorialTrigger")
				{
					++triggerCount;
					Require(component.value("CutsceneObject", "") == CutsceneUuid, "Tutorial must wait for the wake up cutscene");
					Require(component.value("WalkBannerObject", "") == "walk-hint-banner-0001"
						&& component.value("DashBannerObject", "") == "dash-hint-banner-0001", "Tutorial must use both banners");
					Require(Near(component.value("DisplayTime", 0.0f), 8.0f), "Hints must be shown for 8 seconds");
					Require(component.value("WalkKeyboardIconKey", "") == "prompt_key_wasd"
						&& component.value("WalkGamepadIconKey", "") == "prompt_pad_ls", "Walk icons must show WASD and the left stick");
					Require(component.value("DashKeyboardIconKey", "") == "prompt_key_shift"
						&& component.value("DashGamepadIconKey", "") == "prompt_pad_l3", "Dash icons must show Shift and the left stick press");
				}
				// ゲームオーバーや起床演出で照準などと一緒に隠れるよう、HUDのCanvasの下に置く。
				if (type == "RectTransform" && (name == "WalkHintBanner" || name == "DashHintBanner" || name == "MoveTutorial"))
				{
					Require(component.value("ParentUUID", "") == HudCanvasUuid, name + " must belong to the HUD canvas");
					if (name == "WalkHintBanner") walkY = component.at("AnchoredPosition").value("y", 0.0f);
					if (name == "DashHintBanner") dashY = component.at("AnchoredPosition").value("y", 0.0f);
				}
			}
			scene->LoadGameObjectFromJson(object);
		}
		Require(triggerCount == 1, "AlphaScene must have exactly one move tutorial");
		// 同時に表示しても読めるよう、2つのバナー（高さ56）は重ならない間隔で縦に並べる。
		Require(std::fabs(walkY - dashY) >= 56.0f, "Walk and dash banners must not overlap");
	}

	/**
	 * @brief 操作を止めている間は操作ガイドを出さず、操作が返ったフレームで歩きと走りを同時に出すことを確認する
	 * @param fixture 検証する操作ガイドのフィクスチャ
	 */
	void TestShowsBothAfterControlReturns(const HintFixture& fixture)
	{
		Require(fixture.cutscene->IsControlLocked(), "Fixture cutscene must stop control first");
		Step(fixture, 1.0f);
		Step(fixture, 1.0f);
		Require(!fixture.walk.banner->IsShowing() && !fixture.dash.banner->IsShowing(), "Hints must wait while control is stopped");

		// テストの起床演出には独白が無いため、起き上がりの終了と同時に操作が返る。
		while (fixture.cutscene->IsControlLocked()) StepRuntime(fixture.cutscene, 0.1f);
		Require(fixture.mover->IsEnabled() && InputAction::GetCurrentActionMap() == ActionMap::Player, "Fixture cutscene must return control");

		Step(fixture, 0.1f);
		Require(fixture.walk.banner->IsShowing() && fixture.dash.banner->IsShowing(), "Both hints must appear together when control returns");
		Require(fixture.walk.label->GetText() == reinterpret_cast<const char*>(u8"歩く")
			&& fixture.dash.label->GetText() == reinterpret_cast<const char*>(u8"走る"), "Hint labels mismatch");
		// テストではInputSystemを初期化しないため、既定のゲームパッドの画像になる。
		Require(fixture.walk.key->SaveComponent().at("ImagePass") == "prompt_pad_ls"
			&& fixture.dash.key->SaveComponent().at("ImagePass") == "prompt_pad_l3", "Pad icons must be shown while using the gamepad");
		// 同じフレームでフェードインが0.1秒分（0.25秒中）進み、2つとも同じ濃さになる。
		Require(Near(fixture.walk.label->GetOpacity(), 0.4f) && Near(fixture.dash.label->GetOpacity(), 0.4f), "Both hints must fade in together");
	}

	/**
	 * @brief 歩いても走っても操作ガイドは消えず、表示時間（8秒）が過ぎた時に両方が同時に消えることを確認する
	 * @param fixture 検証する操作ガイドのフィクスチャ
	 */
	void TestHidesBothOnlyByTime(const HintFixture& fixture)
	{
		// 歩きと走りを両方行っても、どちらの操作ガイドも時間が来るまでは残す。
		Move(fixture.mover, 1.0f, false);
		Require(fixture.mover->GetResolvedMove().LengthSquared() > 0.0f && !fixture.mover->IsDashing(), "Fixture player must walk");
		Step(fixture, 1.0f);
		Move(fixture.mover, 1.0f, true);
		Require(fixture.mover->IsDashing(), "Fixture player must run");
		Step(fixture, 2.0f);
		Move(fixture.mover, 0.0f, false);
		Step(fixture, 4.5f);
		Require(fixture.walk.banner->IsShowing() && fixture.dash.banner->IsShowing(), "Walking and running must not hide the hints");
		Require(Near(fixture.walk.label->GetOpacity(), 1.0f) && Near(fixture.dash.label->GetOpacity(), 1.0f), "Hints must stay fully visible before 8 seconds");

		// 表示から8秒を超えたフレームで両方のフェードアウトが始まり、同じ濃さのまま消えていく。
		Step(fixture, 0.4f);
		Step(fixture, 0.2f);
		Require(fixture.walk.label->GetOpacity() > 0.0f && fixture.walk.label->GetOpacity() < 1.0f && Near(fixture.walk.label->GetOpacity(), fixture.dash.label->GetOpacity()),
			"Both hints must fade out together after 8 seconds");
		Step(fixture, 0.5f);
		Require(!fixture.walk.banner->IsShowing() && !fixture.dash.banner->IsShowing(), "Hints must disappear after the display time");
		Require(!fixture.walk.band->IsEnabled() && !fixture.dash.band->IsEnabled(), "Hidden hints must disable their parts");

		// 操作ガイドを終えた後は、同じプレイ中は出さない。
		Step(fixture, 20.0f);
		Require(!fixture.walk.banner->IsShowing() && !fixture.dash.banner->IsShowing(), "Hints must not come back in the same play");
	}

	/**
	 * @brief リトライ後にも操作ガイドが出て、再び表示時間で両方消えることを確認する
	 * @param fixture 検証する操作ガイドのフィクスチャ
	 */
	void TestShowsAgainAfterRetry(const HintFixture& fixture)
	{
		fixture.walk.banner->StartRuntime();
		fixture.dash.banner->StartRuntime();
		fixture.trigger->StartRuntime();
		Step(fixture, 0.5f);
		Require(fixture.walk.banner->IsShowing() && fixture.dash.banner->IsShowing(), "Hints must appear again after retry");

		Step(fixture, 7.5f);
		Require(fixture.walk.banner->IsShowing() && fixture.dash.banner->IsShowing(), "Hints must stay before the display time");
		Step(fixture, 0.6f);
		Step(fixture, 0.5f);
		Require(!fixture.walk.banner->IsShowing() && !fixture.dash.banner->IsShowing(), "Hints must disappear after the display time");
	}
}

// OS入力だけを置き換え、ダッシュの入力をテストから直接与える。
ActionMap InputAction::sCurrentActionMap = ActionMap::Player;
bool InputAction::sIsEnabled = true;
void InputAction::Init(InputSystem*) {}
void InputAction::Bind(Action, const Binding&) {}
void InputAction::ChangeActionMap(ActionMap actionMap) { sCurrentActionMap = actionMap; }
bool InputAction::Triggered(Action) { return false; }
bool InputAction::Pressed(Action action) { return sIsEnabled && action == Action::Dash && dashPressed; }
bool InputAction::Released(Action) { return false; }
float InputAction::GetAxis(Action) { return 0.0f; }
DirectX::XMFLOAT2 InputAction::GetVector2(Action) { return { 0.0f, 0.0f }; }

/**
 * @brief 起床演出の後に出す歩き・走りの操作の操作ガイドを、AlphaSceneの設定で検証する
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
		for (const char* sprite : { "prompt_key_wasd", "prompt_key_shift", "prompt_pad_ls", "prompt_pad_l3", "hint_band" })
		{
			Require(!AssetRegistry::GetInstance().GetSpritePath(sprite).empty(), std::string(sprite) + " sprite must be registered");
		}
		Scene* scene = OpenEmptyScene(projectDir, projectDir.parent_path() / "x64/MoveTutorialTests/fixture", SceneName::DebugScene);

		LoadSceneHint(scene, projectDir);

		// AlphaSceneと同じUUIDのプレイヤーと起床演出を置き、操作ガイドの参照先として解決させる。
		GameObject* player = GameObject::Instantiate("Player");
		player->LoadGameObject({ {"Name", "Player"}, {"Tag", 1}, {"Uuid", PlayerUuid} });
		player->AddComponent<CapsuleCollider>()->LoadComponent({
			{"Center", {{"x", 0.0f}, {"y", 2.5f}, {"z", 0.0f}}}, {"Height", 15.0f}, {"Radius", 2.0f} });
		GameObject* cameraObject = GameObject::Instantiate("Camera");
		cameraObject->GetTransform()->SetParent(player->GetTransform(), false);
		cameraObject->AddComponent<FirstPersonCamera>();
		PlayerMover* mover = player->AddComponent<PlayerMover>();
		mover->LoadComponent({ {"PlayerCamera", cameraObject->GetUUID()} });

		GameObject* cutsceneObject = GameObject::Instantiate("WakeUpCutscene");
		cutsceneObject->LoadGameObject({ {"Name", "WakeUpCutscene"}, {"Uuid", CutsceneUuid} });
		WakeUpCutscene* cutscene = cutsceneObject->AddComponent<WakeUpCutscene>();
		cutscene->LoadComponent({ {"PlayerObject", PlayerUuid} });

		scene->StartEditor();
		HintFixture fixture;
		fixture.trigger = scene->FindGameObjectByUUID("move-tutorial-trigger-0001")->GetComponent<MoveTutorialTrigger>();
		fixture.walk = FindBanner(scene, "walk");
		fixture.dash = FindBanner(scene, "dash");
		fixture.mover = mover;
		fixture.cutscene = cutscene;
		Require(fixture.trigger != nullptr, "Move tutorial must load from AlphaScene");

		scene->StartRuntime();

		TestShowsBothAfterControlReturns(fixture);
		TestHidesBothOnlyByTime(fixture);
		TestShowsAgainAfterRetry(fixture);

		manager.Uninit();
		std::cout << "PASS: AlphaScene setup, wait for control, simultaneous show, time-only simultaneous hide, retry\n";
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
