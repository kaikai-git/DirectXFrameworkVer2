#include "Component/Environment/DoorBarricade.h"
#include "Component/Environment/DoorBehaviour.h"
#include "Component/GameFlow/GameClearManager.h"
#include "Component/Item/ItemComponent.h"
#include "Component/Player/PlayerInventory.h"
#include "Component/Player/PlayerMover.h"
#include "Component/UI/ActionHintBanner.h"
#include "Component/UI/FadeBehaviour.h"
#include "Asset/AssetRegistry.h"
#include "CapsuleCollider.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "Image.h"
#include "Physics/ITouchReceiver.h"
#include "Physics/KinematicMover.h"
#include "RenderTestSupport.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "Transform.h"
#include "UIText.h"
#include "EngineTestSupport.h"
#include <ScreenGrab.h>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <wincodec.h>
#include "RuntimeTestSupport.h"
#pragma comment(lib, "windowscodecs.lib")

using namespace DirectX::SimpleMath;
using Microsoft::WRL::ComPtr;

namespace
{
	constexpr float FrameTime = 1.0f / 60.0f;
	constexpr float WalkSpeed = 10.0f;					//検証で歩かせる速さ（ワールド単位/秒）
	constexpr const char* EntranceDoorId = "dda8a1e4-5ec3ee84-accdcd27-48c3f655";
	// 玄関の扉は屋内側から見てz=-36.1にあり、屋外は-Z側。ここより外へ出ていれば玄関を抜けている。
	constexpr float EntranceDoorZ = -36.1f;

	/** @brief 検証に使うAlphaSceneのフィクスチャ */
	struct Fixture
	{
		Scene* scene = nullptr;
		GameObject* player = nullptr;
		CapsuleCollider* capsule = nullptr;
		PlayerMover* mover = nullptr;
		DoorBehaviour* door = nullptr;
		DoorBarricade* barricade = nullptr;
		GameClearManager* clear = nullptr;
		FadeBehaviour* fade = nullptr;
		UIText* clearTitle = nullptr;
		ActionHintBanner* returnHint = nullptr;	//タイトルへ戻るキーの操作ガイド
		ItemComponent* crowbar = nullptr;
	};

	/**
	 * @brief プレイヤーを屋外の方向へ1フレーム歩かせ、ドアとクリア判定の更新を進める
	 *
	 * PlayerMoverと同じく、KinematicMoverで当たり判定を解いた位置へ動かし、進もうとして当たった相手へ接触を知らせる。
	 * 入力を使わずに移動だけを再現するため、PlayerMoverの更新そのものは呼ばない。
	 * @param fixture 検証対象のフィクスチャ
	 */
	void WalkOutOneFrame(const Fixture& fixture)
	{
		// クリアが始まるとPlayerMoverは止められるので、本物のゲームと同じくそれ以降は歩かない。
		if (fixture.mover->IsEnabled())
		{
			Transform* transform = fixture.player->GetTransform();
			Matrix startWorld = transform->GetWorldMatrix();
			startWorld.Translation(transform->GetWorldPosition());
			const Vector3 requestedMove(0.0f, 0.0f, -WalkSpeed * FrameTime);
			const Physics::MoveResult result = KinematicMover::Move(*fixture.capsule, startWorld, requestedMove, fixture.player);
			transform->SetWorldPosition(result.position);

			TouchEvent touch{};
			touch.position = result.position;
			touch.source = fixture.player;
			if (result.sweep.isHit)
			{
				ITouchReceiver::Send(result.sweep.hitObject, touch);
			}
		}
		StepRuntime(fixture.door, FrameTime);
		StepRuntime(fixture.clear, FrameTime);
		StepRuntime(fixture.fade, FrameTime);
		StepRuntime(fixture.returnHint, FrameTime);
	}

	/**
	 * @brief 本物のAlphaSceneを読み込み、玄関の正面に立たせたプレイヤーと関係するコンポーネントだけを開始する
	 * @return 検証対象のフィクスチャ
	 */
	Fixture LoadEntrance()
	{
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Fixture fixture;
		fixture.scene = manager.GetCurrentScene();
		Require(fixture.scene != nullptr, "AlphaScene must load");
		// Editの最初の更新で板が作られ、次のフレームの開始時にシーンへ入る。
		fixture.scene->UpdateEditor(0.0f);
		fixture.scene->UpdateEditor(0.0f);

		fixture.player = fixture.scene->FindGameObjectWithTag(Tag::Player);
		Require(fixture.player != nullptr, "Scene must contain the player");
		fixture.capsule = fixture.player->GetComponent<CapsuleCollider>();
		fixture.mover = fixture.player->GetComponent<PlayerMover>();
		PlayerInventory* inventory = fixture.player->GetComponent<PlayerInventory>();
		Require(fixture.capsule && fixture.mover && inventory, "Player must have its body, mover and inventory");

		GameObject* doorObject = fixture.scene->FindGameObjectByUUID(EntranceDoorId);
		Require(doorObject != nullptr, "Scene must contain the entrance door");
		fixture.door = doorObject->GetComponent<DoorBehaviour>();
		fixture.barricade = doorObject->GetComponent<DoorBarricade>();
		Require(fixture.door && fixture.barricade, "Entrance door must be barricaded");

		GameObject* clearObject = fixture.scene->FindGameObjectByUUID("gameclear-manager-0001");
		Require(clearObject != nullptr, "Scene must contain the game clear manager");
		fixture.clear = clearObject->GetComponent<GameClearManager>();
		GameObject* fadeObject = fixture.scene->FindGameObjectByUUID("gameclear-fade-0001");
		GameObject* titleObject = fixture.scene->FindGameObjectByUUID("gameclear-title-0001");
		Require(fadeObject && titleObject, "Scene must contain the clear fade and title");
		fixture.fade = fadeObject->GetComponent<FadeBehaviour>();
		fixture.clearTitle = titleObject->GetComponent<UIText>();
		Require(fixture.clear && fixture.fade && fixture.clearTitle, "Clear UI must have its components");
		GameObject* hintObject = fixture.scene->FindGameObjectByUUID("gameclear-return-hint-0001");
		Require(hintObject != nullptr, "Scene must contain the return hint banner");
		fixture.returnHint = hintObject->GetComponent<ActionHintBanner>();
		Require(fixture.returnHint != nullptr, "Return hint must be an ActionHintBanner");

		for (GameObject* object : fixture.scene->GetRawCurrentSceneGameObjects())
		{
			ItemComponent* item = object->GetComponent<ItemComponent>();
			if (item && item->GetItemID() == "crowbar")
			{
				fixture.crowbar = item;
			}
		}
		Require(fixture.crowbar != nullptr, "Scene must contain the crowbar");

		// 廊下から玄関の正面へ、屋外の方を向いて立たせる。敵などを動かさないよう必要なコンポーネントだけ開始する。
		fixture.player->GetTransform()->SetLocalPosition(-16.6f, 1.7f, -14.0f);
		fixture.player->GetTransform()->SetLocalRotation(0.0f, 180.0f, 0.0f);
		inventory->StartRuntime();
		fixture.barricade->StartRuntime();
		fixture.door->StartRuntime();
		fixture.fade->StartRuntime();
		fixture.returnHint->StartRuntime();
		fixture.clear->StartRuntime();
		return fixture;
	}

	/**
	 * @brief 本番のパス順でクリア画面を1フレーム描き、文字と操作ガイドの配置を目で確かめるための画像へ保存する
	 * @param scene 描画するシーン
	 * @param player 視点に使うプレイヤー
	 * @param outputPath 保存先
	 */
	void CaptureClearScreen(Scene* scene, GameObject* player, const std::filesystem::path& outputPath)
	{
		constexpr UINT Width = 1280;
		constexpr UINT Height = 720;
		HWND window = CreateWindowExW(0, L"STATIC", L"Game clear test", WS_OVERLAPPEDWINDOW, 0, 0, Width, Height,
			nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");

		const Vector3 eye = player->GetTransform()->GetWorldPosition();
		Matrix view = DirectX::XMMatrixLookAtLH(eye, eye + Vector3(0.0f, 0.0f, -1.0f), Vector3::UnitY);
		Matrix projection = DirectX::XMMatrixPerspectiveFovLH(
			DirectX::XMConvertToRadians(60.0f), static_cast<float>(Width) / Height, 0.1f, 1000.0f);
		RenderScenePasses(renderer, scene, view, projection);
		renderer.ApplyPostProcess(true);
		renderer.BeginUIPass();
		scene->DrawUI(&renderer);
		const ComPtr<ID3D11Texture2D> target = GetBoundTarget();
		Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), target.Get(),
			GUID_ContainerFormatPng, outputPath.c_str())), "Save image");
		DestroyWindow(window);
	}

	/**
	 * @brief 板が残っている間は外へ出られず、全部外すとドアを押して外へ出られ、暗転してクリア表示とタイトルへ戻るキーの操作ガイドが出ることを確かめる
	 * @param outputDir 確認用の画像を保存するフォルダー
	 */
	void TestExitThroughEntrance(const std::filesystem::path& outputDir)
	{
		const Fixture fixture = LoadEntrance();
		Require(!fixture.clearTitle->IsEnabled(), "Clear title must start hidden");
		Require(!fixture.returnHint->IsShowing(), "Return hint must start hidden");
		Require(fixture.door->IsLocked(), "Entrance door must start locked");

		// 板が付いている間は、扉に体を押し当てても開かず、屋外へは出られない。
		for (int frame = 0; frame < 180; ++frame)
		{
			WalkOutOneFrame(fixture);
		}
		const float blockedZ = fixture.player->GetTransform()->GetWorldPosition().z;
		std::cout << "blocked at z=" << blockedZ << '\n';
		Require(blockedZ > EntranceDoorZ, "Player must not get outside while the door is barricaded");
		Require(fixture.mover->IsEnabled() && !fixture.clearTitle->IsEnabled(), "Game must not clear before the door opens");

		// 本物のバールを拾って手に持ち、板をすべて外す。
		fixture.crowbar->OnInteracted(fixture.player);
		Require(fixture.crowbar->IsHeld(), "Crowbar must be in hand");
		for (int frame = 0; frame < 60 * 30 && !fixture.barricade->IsCleared(); ++frame)
		{
			fixture.barricade->OnInteracting(fixture.player);
			StepRuntime(fixture.barricade, FrameTime);
		}
		Require(fixture.barricade->IsCleared() && !fixture.door->IsLocked(), "All planks must come off and unlock the door");

		// 板が外れると、扉を押し開けて外へ出られる。外のクリア判定に触れると、操作が止まり暗転が始まる。
		int framesToClear = 0;
		while (fixture.mover->IsEnabled() && framesToClear < 60 * 20)
		{
			WalkOutOneFrame(fixture);
			++framesToClear;
		}
		const Vector3 clearPosition = fixture.player->GetTransform()->GetWorldPosition();
		std::cout << "clear started after " << framesToClear * FrameTime << "s at z=" << clearPosition.z
			<< " door angle=" << fixture.door->GetOpenAngle() << '\n';
		Require(!fixture.mover->IsEnabled(), "Reaching the outside must start the game clear");
		// クリア判定の箱はシーンで大きさを調整するため、何歩目で触れるかは決め打ちしない。
		// 板が付いている間に止められた位置より先へ進み、扉を押し開けてからクリアになっていればよい。
		Require(clearPosition.z < blockedZ && fixture.door->GetOpenAngle() != 0.0f,
			"Game must clear only after the player pushes the freed door open and walks past it");
		Require(!fixture.clearTitle->IsEnabled(), "Clear title must wait until the screen is black");
		Require(!fixture.returnHint->IsShowing(), "Return hint must wait until the screen is black");

		// 暗転し終えると、クリアの文字と、タイトルへ戻るために押すキーの操作ガイドが出る。
		for (int frame = 0; frame < 90; ++frame)
		{
			WalkOutOneFrame(fixture);
		}
		Require(fixture.clearTitle->IsEnabled(), "Clear title must appear after the fade out");
		Require(fixture.clearTitle->GetText() == "GameClear", "Clear title must show the clear text");
		Require(fixture.returnHint->IsShowing(), "Return hint must appear with the clear title");

		// 操作ガイドのバナーにはキー画像と操作名が出る。テストではInputSystemを初期化しないため、既定のゲームパッドの画像になる。
		GameObject* keyIconObject = fixture.scene->FindGameObjectByUUID("gameclear-return-hint-key-0001");
		GameObject* labelObject = fixture.scene->FindGameObjectByUUID("gameclear-return-hint-label-0001");
		Require(keyIconObject && labelObject, "Return hint must keep its key icon and label");
		Image* keyIcon = keyIconObject->GetComponent<Image>();
		UIText* label = labelObject->GetComponent<UIText>();
		Require(keyIcon && keyIcon->IsEnabled() && keyIcon->GetColor().w > 0.99f, "Key icon must be fully shown");
		Require(label && label->IsEnabled() && label->GetText() == reinterpret_cast<const char*>(u8"タイトルに戻る"),
			"Return hint must tell the player it goes back to the title");

		CaptureClearScreen(fixture.scene, fixture.player, outputDir / "game_clear.png");
	}
}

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
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");

		const std::filesystem::path outputDir = projectDir.parent_path() / "x64/EntranceExitClearTests";
		std::filesystem::create_directories(outputDir);
		TestExitThroughEntrance(outputDir);

		manager.Uninit();
		std::cout << "PASS: barricaded entrance blocks the exit, prying every plank unlocks it, pushing out reaches the clear trigger, fade out then clear title and return key hint\n";
		// _Exitは出力をバッファへ残したまま終わるため、結果を書き出してから終える。
		std::cout.flush();
		// AlphaSceneを読み込んだまま静的オブジェクトの破棄へ進むと終了しないため、ここで終える。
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
