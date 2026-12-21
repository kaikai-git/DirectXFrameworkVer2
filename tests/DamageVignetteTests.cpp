#include "Asset/AssetRegistry.h"
#include "Camera/FirstPersonCamera.h"
#include "Component/GameFlow/GameOverManager.h"
#include "Component/UI/UIText.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "Player/PlayerCapture.h"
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
	 * @brief 掴まれたときに画面が赤くならないことを検証する
	 * @details
	 * - 単色のテクスチャをポストプロセスに通し、描画結果をGPUから読み戻す
	 * - 掴まれる前後で画面の隅と端と中央の色を比較する
	 */
	void TestCaptureRendering()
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
				const unsigned char* row = static_cast<const std::uint8_t*>(mapped.pData) + y * mapped.RowPitch;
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
		PlayerCapture* capture = player.AddComponent<PlayerCapture>();
		capture->StartRuntime();
		Require(!capture->IsCaptured(), "プレイ開始時は掴まれていない");
		const std::vector<Pixel> baseline = render();
		Require(average(baseline, 4, 4).g > 100, "比較元の灰色の画面が描画される");
		GameObject captor;
		capture->OnCaptured(captor);
		Require(capture->IsCaptured(), "掴まれた状態を保持する");
		const std::vector<Pixel> current = render();
		auto checkRegion = [&](UINT x, UINT y)
		{
			const Pixel before = average(baseline, x, y);
			const Pixel after = average(current, x, y);
			// フレームごとに変わるVHSのノイズ分だけ、各チャンネルの差を許容する。
			Require(std::abs(before.r - after.r) < 10 && std::abs(before.g - after.g) < 10 &&
				std::abs(before.b - after.b) < 10, "掴まれても画面の色を維持する");
		};
		checkRegion(4, 4);
		checkRegion(4, Height / 2);
		checkRegion(Width / 2, Height / 2);
	}

	/**
	 * @brief カメラ演出が未設定でも掴まれた後にゲームオーバー画面が開くことを検証する
	 * @details
	 * - プレイヤーとゲームオーバー画面を生成してBGMを再生する
	 * - 死亡時のHUD非表示とBGMのフェードアウト、待ち時間後のメニュー表示を確認する
	 * - 選択したボタンに矢印が追従することを確認する
	 */
	void TestDeathSequence()
	{
		GameObject* player = GameObject::Instantiate("DeathPlayer");
		PlayerCapture* capture = player->AddComponent<PlayerCapture>();
		GameObject* cameraObject = GameObject::Instantiate("PlayerCamera");
		cameraObject->GetTransform()->SetParent(player->GetTransform(), false);
		FirstPersonCamera* camera = cameraObject->AddComponent<FirstPersonCamera>();
		ItemPickupMarker* marker = player->AddComponent<ItemPickupMarker>();
		GameObject* hud = GameObject::Instantiate("Hud", GameObjectSpace::UI);

		GameObject* title = GameObject::Instantiate("GameOverTitle", GameObjectSpace::UI);
		UIText* titleText = title->AddComponent<UIText>();
		GameObject* retry = GameObject::Instantiate("RetryButton", GameObjectSpace::UI);
		retry->AddComponent<Image>()->SetImage("default");
		retry->AddComponent<UIText>();
		Button* retryButton = retry->AddComponent<Button>();
		GameObject* toTitle = GameObject::Instantiate("TitleButton", GameObjectSpace::UI);
		toTitle->AddComponent<Image>()->SetImage("default");
		toTitle->AddComponent<UIText>();
		Button* toTitleButton = toTitle->AddComponent<Button>();
		// タイトル画面と同じく、選択中の項目は左に出る矢印で示す。ボタンはAlphaSceneと同じ大きさと間隔で縦に並べる。
		retry->GetRectTransform()->SetSize({ 340.0f, 68.0f });
		retry->GetRectTransform()->SetAnchoredPosition({ 0.0f, 35.0f });
		toTitle->GetRectTransform()->SetSize({ 340.0f, 68.0f });
		toTitle->GetRectTransform()->SetAnchoredPosition({ 0.0f, 115.0f });
		GameObject* arrow = GameObject::Instantiate("GameOverSelectionArrow", GameObjectSpace::UI);
		arrow->GetRectTransform()->SetSize({ 48.0f, 48.0f });
		Image* arrowImage = arrow->AddComponent<Image>();
		arrowImage->SetImage("default");

		GameObject* managerObject = GameObject::Instantiate("GameOver", GameObjectSpace::UI);
		GameOverManager* manager = managerObject->AddComponent<GameOverManager>();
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

		capture->OnCaptured(*GameObject::Instantiate("Captor"));
		Require(capture->IsCaptured() && !camera->IsEnabled(), "掴まれた瞬間に死亡し視点操作を停止する");

		// 死亡を検知した時点でHUDと取得マーカーを隠し、BGMを下げ始める。
		step(FrameTime);
		Require(!hud->IsActive() && !marker->IsEnabled(), "Death must hide the HUD and the pickup marker");
		Require(sound.IsBGMPlaying(BGMLabel::Game) && bgmVolume() < 1.0f && bgmVolume() > 0.9f, "Death must start fading the BGM");

		// 起床演出の打ち切りのように他の処理がHUDを表示し直しても、次の更新で隠し直す。
		hud->SetActive(true);
		marker->SetEnabled(true);
		step(FrameTime);
		Require(!hud->IsActive() && !marker->IsEnabled(), "HUD restored by another component must be hidden again");

		step(0.5f - 2.0f * FrameTime);
		Require(!titleText->IsEnabled() && !arrowImage->IsEnabled(), "メニュー表示までの待ち時間を守る");
		step(0.2f);
		Require(titleText->IsEnabled() && retryButton->IsInteractable(), "カメラ演出が未設定でもメニューを表示する");
		// BGMのフェードアウトは2秒間なので、掴まれてから0.7秒では音量が約65%残る。
		Require(sound.IsBGMPlaying(BGMLabel::Game) && bgmVolume() > 0.55f && bgmVolume() < 0.75f, "BGMの音量が徐々に下がる");
		step(1.4f);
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
 * @brief 掴まれたときの描画と掴まれた後のゲームオーバー画面を検証する
 * @return 成功時は0、検証に失敗した場合は1
 * @details
 * - 描画とアセットを初期化し、掴まれる前後の画面色を比較する
 * - 空のシーンで死亡時のカメラ、UI、BGMを検証する
 */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		// 演出音などで音声が初期化される前に、ゲームの起動時と同じくSEの定義を読み込んでおく。
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");
		TestCaptureRendering();
		OpenEmptyScene(projectDir, projectDir.parent_path() / "x64/DamageVignetteTests/fixture", SceneName::DebugScene);
		TestDeathSequence();

		manager.Uninit();
		std::cout << "PASS: capture without tint, menu, HUD and BGM fade" << std::endl;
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
