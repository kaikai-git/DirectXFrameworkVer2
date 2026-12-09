#include "Player/PlayerDamageVignette.h"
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
#include "ScreenEffectState.h"
#include "SoundDataBase.h"
#include "SoundManager.h"
#include "EngineTestSupport.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <d3d11.h>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#include <wrl/client.h>
#include "RuntimeTestSupport.h"

using DirectX::SimpleMath::Vector3;
using Microsoft::WRL::ComPtr;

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
	 * @brief 実際のPostProcessとシェーダーで単色の画面を描き、被ダメージのビネットの色付きをGPUから読み戻して確かめる
	 *
	 * 定数バッファの配置がHLSLとずれていたり、補間結果が単色に切り詰められていたりすると、
	 * 画面端が赤くならないことを数値で検出する。
	 */
	void TestDamageVignetteRendering()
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

		auto render = [&](float intensity, bool applyEffects, float radius = 0.55f)
		{
			ScreenEffectState::DamageVignette vignette;
			vignette.color = Vector3(0.55f, 0.0f, 0.0f);
			vignette.intensity = intensity;
			vignette.radius = radius;
			vignette.smoothness = 0.8f;
			ScreenEffectState::SetDamageVignette(vignette);

			context->OMSetRenderTargets(1, targetView.GetAddressOf(), nullptr);
			const D3D11_VIEWPORT viewport{ 0.0f, 0.0f, static_cast<float>(Width), static_cast<float>(Height), 0.0f, 1.0f };
			context->RSSetViewports(1, &viewport);
			postProcess.Draw(sourceView.Get(), applyEffects);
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

		const auto none = render(0.0f, true);
		const auto light = render(0.4f, true);
		const auto heavy = render(1.2f, true);
		const auto sceneView = render(1.2f, false);
		// 死亡時に広がりきった状態。色が付き始める位置が境界の幅より外側の負の値になる。
		const auto deathSpread = render(1.2f, true, -(0.8f + 0.05f));
		Require(ScreenEffectState::GetDamageVignette().radius < 0.0f, "Negative radius must reach the shader");
		ScreenEffectState::ClearDamageVignette();

		constexpr UINT CenterX = Width / 2;
		constexpr UINT CenterY = Height / 2;
		constexpr UINT CornerX = 4;
		constexpr UINT CornerY = 4;
		constexpr UINT SideX = 4;

		const Pixel noneCorner = average(none, CornerX, CornerY);
		Require(std::abs(noneCorner.r - noneCorner.g) < 12 && noneCorner.g > 100, "No damage must keep the corner gray");

		const Pixel heavyCorner = average(heavy, CornerX, CornerY);
		std::cout << "heavy corner rgb=" << heavyCorner.r << "," << heavyCorner.g << "," << heavyCorner.b << '\n';
		Require(heavyCorner.r > 110 && heavyCorner.g < 30 && heavyCorner.b < 30, "Heavy damage must paint the corner red");

		const Pixel heavySide = average(heavy, SideX, CenterY);
		std::cout << "heavy side rgb=" << heavySide.r << "," << heavySide.g << "," << heavySide.b << '\n';
		Require(heavySide.r > heavySide.g + 50, "Heavy damage must tint the screen side red");

		const Pixel heavyCenter = average(heavy, CenterX, CenterY);
		const Pixel noneCenter = average(none, CenterX, CenterY);
		Require(std::abs(heavyCenter.g - noneCenter.g) < 8 && std::abs(heavyCenter.r - noneCenter.r) < 8, "Damage vignette must leave the center clear");

		const Pixel lightCorner = average(light, CornerX, CornerY);
		std::cout << "light corner rgb=" << lightCorner.r << "," << lightCorner.g << "," << lightCorner.b << '\n';
		Require(lightCorner.r > lightCorner.g + 30, "Light damage must already tint the corner red");
		Require(lightCorner.g > heavyCorner.g + 30, "More damage must make the corner redder");

		// SceneViewは編集の確認用なので、演出の赤みを載せない。
		const Pixel sceneViewCorner = average(sceneView, CornerX, CornerY);
		Require(std::abs(sceneViewCorner.r - sceneViewCorner.g) < 12, "Scene view must not show the damage vignette");

		// 広がりきると画面中央まで指定色になる。
		const Pixel spreadCenter = average(deathSpread, CenterX, CenterY);
		std::cout << "death spread center rgb=" << spreadCenter.r << "," << spreadCenter.g << "," << spreadCenter.b << '\n';
		Require(spreadCenter.r > 110 && spreadCenter.g < 20 && spreadCenter.b < 20, "Death spread must paint the screen center red");
	}

	/**
	 * @brief 死亡から倒れ込み・赤みの広がり・ゲームオーバーメニュー表示までが順番に進み、BGMがメニューより前に消えることを検証する
	 *
	 * 各段階の長さは既定値（倒れ込み0.8秒、広がり1.5秒、メニューまでの待ち0.6秒、BGMのフェードアウト2秒）を使う。
	 */
	void TestDeathSequence()
	{
		GameObject* player = GameObject::Instantiate("DeathPlayer");
		auto* health = player->AddComponent<PlayerHealth>();
		auto* damageVignette = player->AddComponent<PlayerDamageVignette>();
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

		// 他のテストのプレイヤーと共有の画面効果を奪い合わないよう、対象のComponentだけを更新する。
		// BGMの音量はゲームループと同じくSoundManagerの更新で進むため、一緒に進める。
		auto step = [&](float seconds)
		{
			const int frames = static_cast<int>(std::lround(seconds / FrameTime));
			for (int i = 0; i < frames; ++i)
			{
				StepRuntime(camera, FrameTime);
				StepRuntime(damageVignette, FrameTime);
				StepRuntime(manager, FrameTime);
				// 矢印は全Componentの更新後の選択状態に合わせるため、ゲームループと同じく更新の後に描画処理を呼ぶ。
				manager->DrawUI(nullptr);
				sound.Update(FrameTime);
			}
		};
		auto radius = [] { return ScreenEffectState::GetDamageVignette().radius; };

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

		// 倒れ込みの間は赤みを広げず、メニューも出さない。
		step(0.7f - 2.0f * FrameTime);
		Require(camera->IsDeathCameraPlaying(), "Fall must still be playing");
		Require(radius() > 0.5f && !damageVignette->IsDeathSpreadFinished(), "Red must not spread during the fall");
		Require(!titleText->IsEnabled(), "Menu must stay hidden during the fall");
		// 2秒で無音にする一定の速さで下がるため、死亡から約0.7秒では3分の2ほど残っている。
		Require(sound.IsBGMPlaying(BGMLabel::Game) && bgmVolume() > 0.55f && bgmVolume() < 0.75f, "BGM must fade gradually during the fall");

		// 倒れ込みが終わると赤みが中央へ広がり始める。
		step(0.8f);
		Require(!camera->IsDeathCameraPlaying(), "Fall must finish");
		std::cout << "mid spread radius=" << radius() << '\n';
		Require(radius() < 0.4f && radius() > -0.85f, "Red must be spreading toward the center");
		Require(!titleText->IsEnabled(), "Menu must stay hidden while red spreads");

		// 広がりきった後もメニューまでの待ち時間の間は出さない。
		step(1.0f);
		Require(damageVignette->IsDeathSpreadFinished(), "Spread must finish");
		Require(Near(radius(), -0.85f) && ScreenEffectState::GetDamageVignette().intensity >= 1.0f, "Red must cover the center after the spread");
		Require(!titleText->IsEnabled(), "Menu must wait after the spread");
		Require(!arrowImage->IsEnabled(), "Selection arrow must stay hidden until the menu appears");
		// メニューが出るより前に無音になり、BGMの再生も止まっている。
		Require(!sound.IsBGMPlaying(BGMLabel::Game) && Near(bgmVolume(), 0.0f), "BGM must be stopped before the menu appears");

		step(0.6f);
		Require(titleText->IsEnabled() && retryButton->IsInteractable(), "Menu must appear after the spread");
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

	/** @brief 失った体力に応じた強さ、鼓動、被弾時の上乗せ、回復時の減衰、開始時の解除を検証する */
	void TestComponent(const std::filesystem::path& projectDir)
	{
		Scene* scene = OpenEmptyScene(projectDir, projectDir.parent_path() / "x64/DamageVignetteTests/fixture", SceneName::DebugScene);
		Require(ComponentFactory::CreateComponent("PlayerDamageVignette", GameObject::Instantiate("FactoryCheck")) != nullptr,
			"PlayerDamageVignette must be registered in the factory");

		GameObject* player = GameObject::Instantiate("Player");
		auto* health = player->AddComponent<PlayerHealth>();
		auto* damageVignette = player->AddComponent<PlayerDamageVignette>();

		// シーンデータで最大体力を既定の3から変えたプレイヤー。
		GameObject* loadedPlayer = GameObject::Instantiate("LoadedPlayer");
		auto* loadedHealth = loadedPlayer->AddComponent<PlayerHealth>();
		loadedHealth->LoadComponent({ {"MaxHealth", 5} });
		auto* loadedVignette = loadedPlayer->AddComponent<PlayerDamageVignette>();
		scene->StartRuntime();

		auto intensity = [] { return ScreenEffectState::GetDamageVignette().intensity; };

		// 最大体力を変えても開始時は満タンになり、体力が減っていると誤って赤みを出さない。
		Require(loadedHealth->GetCurrentHealth() == 5, "Loaded max health must fill the health at start");
		StepRuntime(loadedVignette, FrameTime);
		Require(Near(intensity(), 0.0f), "Full health after loading must not show the vignette");

		/** @brief 一定時間進めた間の強さと範囲の振れ幅、鼓動の強い山の数 */
		struct Samples
		{
			float minIntensity = (std::numeric_limits<float>::max)();
			float maxIntensity = 0.0f;
			float minRadius = (std::numeric_limits<float>::max)();
			int strongBeats = 0;
		};

		// 鼓動の1拍目の山だけを数えるため、2拍目の山(1拍目の0.6倍)より高いしきい値を使う。
		auto run = [&](float seconds, float steady = 0.0f, float beatAmplitude = 0.0f)
		{
			Samples samples;
			bool wasAbove = false;
			const int frames = static_cast<int>(std::lround(seconds / FrameTime));
			for (int i = 0; i < frames; ++i)
			{
				StepRuntime(damageVignette, FrameTime);
				const float value = intensity();
				samples.minIntensity = (std::min)(samples.minIntensity, value);
				samples.maxIntensity = (std::max)(samples.maxIntensity, value);
				samples.minRadius = (std::min)(samples.minRadius, ScreenEffectState::GetDamageVignette().radius);
				const bool isAbove = beatAmplitude > 0.0f && value > steady + beatAmplitude * 0.8f;
				if (isAbove && !wasAbove) ++samples.strongBeats;
				wasAbove = isAbove;
			}
			return samples;
		};

		// 拍の間では常時の赤みまで戻り、山では既定の振れ幅(0.4×被ダメージ割合)近くまで強まる。
		auto requireHeartbeat = [&](const Samples& samples, float steady, float amplitude, const char* label)
		{
			std::cout << label << ": min=" << samples.minIntensity << " max=" << samples.maxIntensity
				<< " minRadius=" << samples.minRadius << " beats=" << samples.strongBeats << '\n';
			Require(Near(samples.minIntensity, steady, 0.001f), std::string(label) + ": troughs must return to the steady level");
			Require(samples.maxIntensity > steady + amplitude * 0.85f, std::string(label) + ": heartbeat must pulse the intensity");
			Require(samples.maxIntensity < steady + amplitude + 0.001f, std::string(label) + ": heartbeat must not exceed its amplitude");
		};

		run(0.5f);
		Require(Near(intensity(), 0.0f), "Full health must not show the vignette");

		// 1回目の被弾直後は、常時の赤み(1/3×1.2=0.4)より強く光る。
		health->TakeDamage();
		StepRuntime(damageVignette, FrameTime);
		std::cout << "first hit frame intensity=" << intensity() << '\n';
		Require(intensity() > 0.5f, "A hit must flash stronger than the steady level");
		run(2.0f);
		const Samples oneLost = run(4.0f, 0.4f, 0.4f / 3.0f);
		requireHeartbeat(oneLost, 0.4f, 0.4f / 3.0f, "One lost health");
		Require(oneLost.minRadius < 0.55f - 0.08f / 3.0f * 0.85f, "Heartbeat must pull the colored edge inward");
		const Vector3 color = ScreenEffectState::GetDamageVignette().color;
		Require(Near(color.x, 0.55f) && Near(color.y, 0.0f) && Near(color.z, 0.0f), "Default color must be red");

		health->TakeDamage();
		run(2.0f);
		const Samples twoLost = run(4.0f, 0.8f, 0.8f / 3.0f);
		requireHeartbeat(twoLost, 0.8f, 0.8f / 3.0f, "Two lost health");
		Require(twoLost.strongBeats > oneLost.strongBeats, "Heartbeat must speed up as health drops");

		// 回復では上乗せせず、赤みが薄れていくだけにする。鼓動の山は回復前の振れ幅までに収まる。
		Require(health->Heal(1), "Heal must succeed");
		const Samples healing = run(2.0f);
		Require(healing.maxIntensity <= 0.8f + 0.8f / 3.0f + 0.001f, "Healing must not flash");
		requireHeartbeat(run(4.0f), 0.4f, 0.4f / 3.0f, "After heal");

		// 死亡後は鼓動が止まり、最大の赤みのまま動かなくなる。
		health->TakeDamage();
		health->TakeDamage();
		Require(health->IsDead(), "Player must be dead");
		run(2.0f);
		const Samples dead = run(2.0f);
		Require(Near(dead.minIntensity, 1.2f) && Near(dead.maxIntensity, 1.2f), "Death must stop the heartbeat at the max intensity");

		// 体力が減った状態から再開した場合は、0から増えていく演出や被弾の上乗せを出さずに現在の強さから始める。
		damageVignette->StartRuntime();
		Require(Near(intensity(), 0.0f), "StartRuntime must clear the previous effect");
		StepRuntime(damageVignette, FrameTime);
		Require(Near(intensity(), 1.2f), "Restart must begin at the current damage level without a flash");
	}
}

/** @brief 被ダメージのビネットの描画と、体力に応じた強さの変化を検証する */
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
		TestDamageVignetteRendering();
		TestComponent(projectDir);
		TestDeathSequence();

		// シーンが破棄されても、保存されない赤みが次のシーンへ残らない。
		manager.Uninit();
		Require(Near(ScreenEffectState::GetDamageVignette().intensity, 0.0f), "Destroying the component must clear the vignette");

		std::cout << "PASS: damage vignette rendering, scene view exclusion, loaded max health, health-based intensity, heartbeat pulse and rate, hit flash, heal fade, restart, death fall -> spread -> menu, HUD hiding, death BGM fade out, destroy cleanup\n";
		std::cout.flush();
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
