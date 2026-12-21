#include "Asset/AssetRegistry.h"
#include "Camera/FirstPersonCamera.h"
#include "Component/GameFlow/GameOverManager.h"
#include "Component/UI/UIText.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "Player/PlayerHealth.h"
#include "Transform.h"
#include "UI/Button.h"
#include "UI/Image.h"
#include "UI/ItemPickupMarker.h"
#include "UI/RectTransform.h"
#include "PostProcess/PostProcess.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "SoundManager.h"
#include "EngineTestSupport.h"
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <d3d11.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <wrl/client.h>
#include "RuntimeTestSupport.h"

using Microsoft::WRL::ComPtr;

/** @brief 被弾時の画面色と死亡後のメニュー表示を検証する */
namespace
{
	constexpr float FrameTime = 1.0f / 60.0f;

	bool Near(float a, float b, float tolerance = 0.0001f)
	{
		return std::fabs(a - b) <= tolerance;
	}

	/** @brief 読み戻した1ピクセルのRGB */
	struct Pixel
	{
		int r = 0;
		int g = 0;
		int b = 0;
	};

	/**
	 * @brief 被弾や体力の変化で画面が赤くならないことを検証する
	 * @details
	 * - 単色のテクスチャをポストプロセスに通し、描画結果をGPUから読み戻す
	 * - 被弾直後、瀕死時、回復時、死亡時の画面の隅と端と中央を満タン時の色と比較する
	 */
	void TestDamageRendering()
	{
		ID3D11Device* device = Renderer::GetDevice();
		ID3D11DeviceContext* context = Renderer::GetDeviceContext();
		constexpr UINT Width = 256;
		constexpr UINT Height = 144;

		// 一様な灰色にし、VHSの歪みや色収差で参照位置がずれても元の色が変わらないようにする。
		std::vector<std::uint32_t> pixels(Width * Height, 0xFF808080u);

		D3D11_TEXTURE2D_DESC desc{};
		desc.Width = Width;
		desc.Height = Height;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		const D3D11_SUBRESOURCE_DATA initialData{ pixels.data(), Width * 4, 0 };
		ComPtr<ID3D11Texture2D> source;
		ComPtr<ID3D11ShaderResourceView> sourceView;
		Require(SUCCEEDED(device->CreateTexture2D(&desc, &initialData, &source)), "Source texture creation failed");
		Require(SUCCEEDED(device->CreateShaderResourceView(source.Get(), nullptr, &sourceView)), "Source view creation failed");

		desc.BindFlags = D3D11_BIND_RENDER_TARGET;
		ComPtr<ID3D11Texture2D> target;
		ComPtr<ID3D11RenderTargetView> targetView;
		Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &target)), "Target texture creation failed");
		Require(SUCCEEDED(device->CreateRenderTargetView(target.Get(), nullptr, &targetView)), "Target view creation failed");

		desc.BindFlags = 0;
		desc.Usage = D3D11_USAGE_STAGING;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		ComPtr<ID3D11Texture2D> readback;
		Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &readback)), "Readback texture creation failed");

		// 実行時と同じくHLSLをその場でコンパイルさせ、シェーダーの記述ミスもここで検出する。
		PostProcess postProcess;
		Require(postProcess.Init(), "PostProcess shader must compile at runtime");

		auto render = [&]()
		{
			context->OMSetRenderTargets(1, targetView.GetAddressOf(), nullptr);
			const D3D11_VIEWPORT viewport{ 0.0f, 0.0f, static_cast<float>(Width), static_cast<float>(Height), 0.0f, 1.0f };
			context->RSSetViewports(1, &viewport);
			postProcess.Draw(sourceView.Get(), true);
			context->CopyResource(readback.Get(), target.Get());

			std::vector<Pixel> image(Width * Height);
			D3D11_MAPPED_SUBRESOURCE mapped{};
			Require(SUCCEEDED(context->Map(readback.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "Readback map failed");
			for (UINT y = 0; y < Height; ++y)
			{
				const auto* row = static_cast<const std::uint8_t*>(mapped.pData) + y * mapped.RowPitch;
				for (UINT x = 0; x < Width; ++x)
				{
					image[y * Width + x] = Pixel{ row[x * 4], row[x * 4 + 1], row[x * 4 + 2] };
				}
			}
			context->Unmap(readback.Get(), 0);
			return image;
		};

		// VHSのノイズで1ピクセルごとに値が揺れるため、周囲の平均で比べる。
		auto average = [&](const std::vector<Pixel>& image, UINT centerX, UINT centerY)
		{
			constexpr UINT Half = 3;
			Pixel sum;
			int count = 0;
			for (UINT y = centerY - Half; y <= centerY + Half; ++y)
			{
				for (UINT x = centerX - Half; x <= centerX + Half; ++x)
				{
					sum.r += image[y * Width + x].r;
					sum.g += image[y * Width + x].g;
					sum.b += image[y * Width + x].b;
					++count;
				}
			}
			return Pixel{ sum.r / count, sum.g / count, sum.b / count };
		};

		GameObject player;
		auto* health = player.AddComponent<PlayerHealth>();
		health->LoadComponent({ {"MaxHealth", 5} });
		health->StartRuntime();
		Require(health->GetCurrentHealth() == 5, "最大体力の設定を反映する");
		const auto baseline = render();
		Require(average(baseline, 4, 4).g > 100, "比較元の灰色の画面が描画される");
		auto checkColor = [&]()
		{
			StepRuntime(health, FrameTime);
			const auto current = render();
			auto checkRegion = [&](UINT x, UINT y)
			{
				const Pixel before = average(baseline, x, y);
				const Pixel after = average(current, x, y);
				// フレームごとに変わるVHSのノイズ分だけ、各チャンネルの差を許容する。
				Require(std::abs(before.r - after.r) < 10 && std::abs(before.g - after.g) < 10 &&
					std::abs(before.b - after.b) < 10, "体力が変化しても画面の色を維持する");
			};
			checkRegion(4, 4);
			checkRegion(4, Height / 2);
			checkRegion(Width / 2, Height / 2);
		};

		health->TakeDamage();
		checkColor();
		while (health->GetCurrentHealth() > 1) health->TakeDamage();
		checkColor();
		Require(health->Heal(1), "瀕死時に回復できる");
		checkColor();
		health->TakeDamage();
		health->TakeDamage();
		Require(health->IsDead(), "体力が尽きると死亡する");
		checkColor();
	}

	/**
	 * @brief 通常の死亡時に倒れ込みからメニュー表示まで進むことを検証する
	 * @details
	 * - プレイヤーとゲームオーバー画面を生成してBGMを再生する
	 * - 死亡時のHUD非表示とBGMのフェードアウト、倒れ込み後のメニュー表示を確認する
	 * - 選択したボタンに矢印が追従することを確認する
	 */
	void TestDeathSequence()
	{
		GameObject* player = GameObject::Instantiate("DeathPlayer");
		auto* health = player->AddComponent<PlayerHealth>();
		GameObject* cameraObject = GameObject::Instantiate("DeathCamera");
		cameraObject->GetTransform()->SetParent(player->GetTransform(), false);
		auto* camera = cameraObject->AddComponent<FirstPersonCamera>();
		auto* marker = player->AddComponent<ItemPickupMarker>();
		GameObject* hud = GameObject::Instantiate("Hud", GameObjectSpace::UI);

		GameObject* title = GameObject::Instantiate("GameOverTitle", GameObjectSpace::UI);
		auto* titleText = title->AddComponent<UIText>();
		GameObject* retry = GameObject::Instantiate("RetryButton", GameObjectSpace::UI);
		retry->AddComponent<Image>()->SetImage("default");
		retry->AddComponent<UIText>();
		auto* retryButton = retry->AddComponent<Button>();
		GameObject* toTitle = GameObject::Instantiate("TitleButton", GameObjectSpace::UI);
		toTitle->AddComponent<Image>()->SetImage("default");
		toTitle->AddComponent<UIText>();
		auto* toTitleButton = toTitle->AddComponent<Button>();
		// タイトル画面と同じく、選択中の項目は左に出る矢印で示す。ボタンはAlphaSceneと同じ大きさと間隔で縦に並べる。
		retry->GetRectTransform()->SetSize({ 340.0f, 68.0f });
		retry->GetRectTransform()->SetAnchoredPosition({ 0.0f, 35.0f });
		toTitle->GetRectTransform()->SetSize({ 340.0f, 68.0f });
		toTitle->GetRectTransform()->SetAnchoredPosition({ 0.0f, 115.0f });
		GameObject* arrow = GameObject::Instantiate("GameOverSelectionArrow", GameObjectSpace::UI);
		arrow->GetRectTransform()->SetSize({ 48.0f, 48.0f });
		auto* arrowImage = arrow->AddComponent<Image>();
		arrowImage->SetImage("default");

		GameObject* managerObject = GameObject::Instantiate("GameOver", GameObjectSpace::UI);
		auto* manager = managerObject->AddComponent<GameOverManager>();
		manager->LoadComponent({
			{"PlayerObject", player->GetUUID()},
			{"GameOverTitleObject", title->GetUUID()},
			{"RetryButtonObject", retry->GetUUID()},
			{"TitleButtonObject", toTitle->GetUUID()},
			{"SelectionArrowObject", arrow->GetUUID()},
			{"HudObject", hud->GetUUID()}});

		// 開始済みのシーンへ後から生成したGameObjectは保留されているため、
		// シーンの開始処理で配置と親子関係の復元を済ませてから各Componentを開始させる。
		SceneManager::GetInstance().GetCurrentScene()->StartRuntime();
		Require(!titleText->IsEnabled() && !retryButton->IsInteractable(), "Menu must start hidden");
		Require(!arrowImage->IsEnabled(), "Selection arrow must start hidden");

		// ゲーム中のBGMが流れている状態から死亡させる。
		SoundManager& sound = SoundManager::GetInstance();
		sound.SwitchBGM(BGMLabel::Game);
		auto bgmVolume = [&] { return sound.GetBGMVolume(BGMLabel::Game); };
		Require(sound.IsBGMPlaying(BGMLabel::Game) && Near(bgmVolume(), 1.0f), "Game BGM must play before death");

		// BGMの音量はゲームループと同じくSoundManagerの更新で進むため、一緒に進める。
		auto step = [&](float seconds)
		{
			const int frames = static_cast<int>(std::lround(seconds / FrameTime));
			for (int i = 0; i < frames; ++i)
			{
				StepRuntime(camera, FrameTime);
				StepRuntime(manager, FrameTime);
				// 矢印は全Componentの更新後の選択状態に合わせるため、ゲームループと同じく更新の後に描画処理を呼ぶ。
				manager->DrawUI(nullptr);
				sound.Update(FrameTime);
			}
		};

		// 生存中はHUDも取得マーカーも隠さず、BGMも下げない。
		step(0.1f);
		Require(hud->IsActive() && marker->IsEnabled(), "HUD must stay visible while alive");
		Require(sound.IsBGMPlaying(BGMLabel::Game) && Near(bgmVolume(), 1.0f), "BGM must keep its volume while alive");

		while (!health->IsDead())
		{
			health->TakeDamage();
		}
		Require(camera->IsDeathCameraPlaying(), "Death must start the fall");

		// 死亡を検知した時点でHUDと取得マーカーを隠し、BGMを下げ始める。
		step(FrameTime);
		Require(!hud->IsActive() && !marker->IsEnabled(), "Death must hide the HUD and the pickup marker");
		Require(sound.IsBGMPlaying(BGMLabel::Game) && bgmVolume() < 1.0f && bgmVolume() > 0.9f, "Death must start fading the BGM");

		// 起床演出の打ち切りのように他の処理がHUDを表示し直しても、次の更新で隠し直す。
		hud->SetActive(true);
		marker->SetEnabled(true);
		step(FrameTime);
		Require(!hud->IsActive() && !marker->IsEnabled(), "HUD restored by another component must be hidden again");

		// 倒れ込みの間はメニューを表示しない。
		step(0.7f - 2.0f * FrameTime);
		Require(camera->IsDeathCameraPlaying(), "Fall must still be playing");
		Require(!titleText->IsEnabled(), "Menu must stay hidden during the fall");
		// 2秒で無音にする一定の速さで下がるため、死亡から約0.7秒では3分の2ほど残っている。
		Require(sound.IsBGMPlaying(BGMLabel::Game) && bgmVolume() > 0.55f && bgmVolume() < 0.75f, "BGM must fade gradually during the fall");

		step(0.2f);
		Require(!camera->IsDeathCameraPlaying(), "倒れ込みが終了する");
		Require(!titleText->IsEnabled() && !arrowImage->IsEnabled(), "倒れ込み直後はメニューを表示しない");

		step(0.6f);
		Require(titleText->IsEnabled() && retryButton->IsInteractable(), "倒れ込み後の待ち時間が過ぎるとメニューを表示する");
		step(0.6f);
		Require(!sound.IsBGMPlaying(BGMLabel::Game) && Near(bgmVolume(), 0.0f), "死亡から2秒でBGMが停止する");
		Require(!hud->IsActive() && !marker->IsEnabled(), "HUD must stay hidden behind the menu");

		// メニューが出るとリトライが選ばれ、矢印はその左へ、ボタンの上下中央にそろえて出る。
		// 340幅のボタンの左端は-170で、そこから隙間16だけ離す。下端は35-34=1で、高さの差20の半分を足す。
		const auto arrowPosition = [&] { return arrow->GetRectTransform()->GetAnchoredPosition(); };
		Require(arrowImage->IsEnabled(), "Selection arrow must appear with the menu");
		Require(Near(arrowPosition().x, -186.0f) && Near(arrowPosition().y, 11.0f), "Selection arrow must point at the retry button");

		// マウスでもう一方を選ぶと、矢印も次の描画でそちらへ移る。
		toTitleButton->SetSelected(true);
		manager->DrawUI(nullptr);
		Require(Near(arrowPosition().x, -186.0f) && Near(arrowPosition().y, 91.0f), "Selection arrow must follow the selected button");
	}
}

/**
 * @brief 被弾時の描画と通常の死亡演出を検証する
 * @return 成功時は0、検証に失敗した場合は1
 * @details
 * - 描画とアセットを初期化し、被弾前後の画面色を比較する
 * - 空のシーンで死亡時のカメラ、UI、BGMを検証する
 */
int main()
{
	const auto projectDir = std::filesystem::current_path();
	auto& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		// 被弾音などで音声が初期化される前に、ゲームの起動時と同じくSEの定義を読み込んでおく。
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");
		TestDamageRendering();
		OpenEmptyScene(projectDir, projectDir.parent_path() / "x64/DamageVignetteTests/fixture", SceneName::DebugScene);
		TestDeathSequence();

		manager.Uninit();
		std::cout << "PASS: damage without tint, death fall, menu, HUD and BGM fade" << std::endl;
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		manager.Uninit();
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		std::_Exit(1);
	}
}
