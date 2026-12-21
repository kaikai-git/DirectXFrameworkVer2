#include "Component/GameFlow/WakeUpCutscene.h"
#include "Asset/AssetRegistry.h"
#include "Camera/FirstPersonCamera.h"
#include "CapsuleCollider.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "InputAction.h"
#include "Player/PlayerDetector.h"
#include "Player/PlayerCapture.h"
#include "Player/PlayerInventory.h"
#include "Player/PlayerMover.h"
#include "PostProcess/PostProcess.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "ScreenEffectState.h"
#include "Transform.h"
#include "UI/Image.h"
#include "UI/ItemPickupMarker.h"
#include "UI/RectTransform.h"
#include "UI/UIText.h"
#include "EngineTestSupport.h"
#include <cmath>
#include <cstdint>
#include <d3d11.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <wrl/client.h>
#include "RuntimeTestSupport.h"

using DirectX::SimpleMath::Color;
using DirectX::SimpleMath::Quaternion;
using Microsoft::WRL::ComPtr;

namespace
{
	constexpr float FloorHeight = -5.0f;		//カプセル中心2.5・高さ15の下端
	constexpr float StandingHeight = 12.0f;
	constexpr float FrameTime = 1.0f / 60.0f;

	bool Near(float a, float b, float tolerance = 0.0001f)
	{
		return std::fabs(a - b) <= tolerance;
	}

	/** @brief 回転を区別できる精度で、指定したオイラー角と同じ姿勢か調べる */
	bool HasRotation(Transform* transform, float pitch, float yaw, float roll)
	{
		const Quaternion expected = Quaternion::CreateFromYawPitchRoll(
			DirectX::XMConvertToRadians(yaw),
			DirectX::XMConvertToRadians(pitch),
			DirectX::XMConvertToRadians(roll));
		return std::fabs(transform->GetLocalRotation().Dot(expected)) > 0.9999f;
	}

	/**
	 * @brief 経過時間に対する姿勢・暗転・ぼかしの変化を、実際の評価関数で検証する
	 * @param cutscene 既定値のままの演出Component
	 */
	void TestPoseCurve(const WakeUpCutscene& cutscene)
	{
		const float total = cutscene.GetTotalDuration();
		Require(Near(total, 6.0f), "Default cutscene length must be 6 seconds");

		// 開始時は目を閉じたまま最大のぼかしで、床近くから天井を見上げて首を傾けている。
		const WakeUpCutscene::Pose start = cutscene.EvaluatePose(0.0f, FloorHeight, StandingHeight);
		Require(Near(start.blackoutAlpha, 1.0f) && Near(start.blurStrength, 1.0f), "Start must be black and fully blurred");
		Require(Near(start.cameraHeight, FloorHeight + (StandingHeight - FloorHeight) * 0.08f), "Start height must be near the floor");
		Require(Near(start.pitch, -70.0f) && Near(start.roll, 25.0f), "Start must look up with a tilted head");

		// 暗転を保つ間はぼかしも弱めず、目を開けた瞬間からピントを合わせ始める。
		const WakeUpCutscene::Pose closedEyes = cutscene.EvaluatePose(0.5f, FloorHeight, StandingHeight);
		Require(Near(closedEyes.blackoutAlpha, 1.0f) && Near(closedEyes.blurStrength, 1.0f), "Hold must keep black and full blur");
		const WakeUpCutscene::Pose eyesOpen = cutscene.EvaluatePose(2.2f, FloorHeight, StandingHeight);
		Require(Near(eyesOpen.blackoutAlpha, 0.0f), "Blackout must be gone after hold and fade");
		Require(eyesOpen.blurStrength > 0.3f, "Vision must still be blurry right after opening the eyes");

		// 終了時は通常操作と同じ立ち姿勢・正面・効果なしになる。
		const WakeUpCutscene::Pose end = cutscene.EvaluatePose(total, FloorHeight, StandingHeight);
		Require(Near(end.cameraHeight, StandingHeight) && Near(end.pitch, 0.0f) && Near(end.roll, 0.0f), "End must be the standing pose");
		Require(Near(end.blurStrength, 0.0f) && Near(end.blackoutAlpha, 0.0f), "End must have no screen effects");

		// 1ミリ秒刻みで全区間を調べ、区間の境目や終了直前に姿勢が飛ばないことを確かめる。
		WakeUpCutscene::Pose previous = start;
		bool focusLostAgain = false;
		for (int step = 1; step <= static_cast<int>(total * 1000.0f); ++step)
		{
			const float time = step * 0.001f;
			const WakeUpCutscene::Pose pose = cutscene.EvaluatePose(time, FloorHeight, StandingHeight);
			Require(std::isfinite(pose.cameraHeight) && std::isfinite(pose.pitch) && std::isfinite(pose.roll), "Pose must be finite");
			Require(pose.blurStrength >= 0.0f && pose.blurStrength <= 1.0f, "Blur must stay within 0-1");
			Require(pose.blackoutAlpha >= 0.0f && pose.blackoutAlpha <= 1.0f, "Blackout must stay within 0-1");
			Require(std::fabs(pose.cameraHeight - previous.cameraHeight) < 0.05f, "Height must change continuously");
			Require(std::fabs(pose.pitch - previous.pitch) < 0.2f, "Pitch must change continuously");
			Require(std::fabs(pose.roll - previous.roll) < 0.2f, "Roll must change continuously");
			// 起き上がり始めてからは目線が下がらず、床から立ち姿勢へ一方向に上がる。
			if (time > 2.6f)
			{
				Require(pose.cameraHeight >= previous.cameraHeight - 0.00001f, "Height must not drop while getting up");
			}
			// 目を開けた後にぼかしが一時的に強まる区間があれば、ピントが合いかけて戻る見え方になっている。
			if (time > 0.6f && pose.blurStrength > previous.blurStrength + 0.00001f)
			{
				focusLostAgain = true;
			}
			previous = pose;
		}
		Require(focusLostAgain, "Focus must drift back at least once");
		Require(Near(previous.cameraHeight, StandingHeight, 0.001f) && Near(previous.blurStrength, 0.0f, 0.001f), "Sweep must end at the final pose");
	}

	/**
	 * @brief 実際のPostProcessとシェーダーでチェッカー模様を描き、視界ぼかしのかかり方をGPUから読み戻して確かめる
	 *
	 * ゲーム画面を目視しなくても、ぼかしの有無と「中央から先にクリアになる」性質を数値で検証する。
	 */
	void TestVisionBlurRendering()
	{
		ID3D11Device* device = Renderer::GetDevice();
		ID3D11DeviceContext* context = Renderer::GetDeviceContext();
		constexpr UINT Width = 256;
		constexpr UINT Height = 144;
		constexpr UINT CellSize = 8;

		// 白黒の境界が細かく並ぶ模様にし、ぼかしの強さが明暗の振れ幅として現れるようにする。
		std::vector<std::uint32_t> pixels(Width * Height);
		for (UINT y = 0; y < Height; ++y)
		{
			for (UINT x = 0; x < Width; ++x)
			{
				pixels[y * Width + x] = ((x / CellSize + y / CellSize) % 2) ? 0xFFFFFFFFu : 0xFF000000u;
			}
		}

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

		auto render = [&](float strength)
		{
			// 半径は1080p換算で渡すため、小さな検証用画像でも実ピクセルで14ピクセルになるよう換算する。
			ScreenEffectState::SetVisionBlur(strength, 14.0f * 1080.0f / Height);
			context->OMSetRenderTargets(1, targetView.GetAddressOf(), nullptr);
			const D3D11_VIEWPORT viewport{ 0.0f, 0.0f, static_cast<float>(Width), static_cast<float>(Height), 0.0f, 1.0f };
			context->RSSetViewports(1, &viewport);
			postProcess.Draw(sourceView.Get(), true);
			context->CopyResource(readback.Get(), target.Get());

			// VHSの色収差は赤と青だけを左右へずらすため、ずれない緑の値で明るさを比べる。
			std::vector<float> green(Width * Height);
			D3D11_MAPPED_SUBRESOURCE mapped{};
			Require(SUCCEEDED(context->Map(readback.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "Readback map failed");
			for (UINT y = 0; y < Height; ++y)
			{
				const unsigned char* row = static_cast<const std::uint8_t*>(mapped.pData) + y * mapped.RowPitch;
				for (UINT x = 0; x < Width; ++x)
				{
					green[y * Width + x] = row[x * 4 + 1] / 255.0f;
				}
			}
			context->Unmap(readback.Get(), 0);
			return green;
		};

		// 指定範囲の明るさの標準偏差を、模様がどれだけくっきり残っているかの指標にする。
		auto contrast = [&](const std::vector<float>& image, UINT centerX, UINT centerY)
		{
			constexpr UINT Half = 16;
			float sum = 0.0f;
			float squaredSum = 0.0f;
			float count = 0.0f;
			for (UINT y = centerY - Half; y < centerY + Half; ++y)
			{
				for (UINT x = centerX - Half; x < centerX + Half; ++x)
				{
					const float value = image[y * Width + x];
					sum += value;
					squaredSum += value * value;
					count += 1.0f;
				}
			}
			const float mean = sum / count;
			return std::sqrt((std::max)(squaredSum / count - mean * mean, 0.0f));
		};

		const std::vector<float> sharp = render(0.0f);
		const std::vector<float> blurred = render(1.0f);
		const std::vector<float> focusing = render(0.5f);
		ScreenEffectState::ClearVisionBlur();

		constexpr UINT CenterX = Width / 2;
		constexpr UINT CenterY = Height / 2;
		constexpr UINT CornerX = 24;
		constexpr UINT CornerY = 24;
		Require(contrast(sharp, CenterX, CenterY) > 0.4f && contrast(sharp, CornerX, CornerY) > 0.4f, "No blur must keep the pattern sharp");
		Require(contrast(blurred, CenterX, CenterY) < contrast(sharp, CenterX, CenterY) * 0.3f, "Full blur must soften the center");
		Require(contrast(blurred, CornerX, CornerY) < contrast(sharp, CornerX, CornerY) * 0.3f, "Full blur must soften the corner");
		Require(contrast(focusing, CenterX, CenterY) > contrast(focusing, CornerX, CornerY) * 1.5f, "Center must come into focus before the corner");
	}
}

/** @brief 起床演出の姿勢カーブ、操作の停止と復帰、死亡時の打ち切り、無効化、破棄時のぼかし解除を検証する */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		TestVisionBlurRendering();
		Scene* scene = OpenEmptyScene(projectDir, projectDir.parent_path() / "x64/WakeUpCutsceneTests/fixture", SceneName::DebugScene);

		Require(ComponentFactory::CreateComponent("WakeUpCutscene", GameObject::Instantiate("FactoryCheck")) != nullptr,
			"WakeUpCutscene must be registered in the factory");

		// AlphaSceneと同じ寸法のプレイヤーと、その子の一人称カメラを作る。
		GameObject* player = GameObject::Instantiate("Player");
		player->GetTransform()->SetLocalRotation(0.0f, 40.0f, 0.0f);
		player->AddComponent<CapsuleCollider>()->LoadComponent({
			{"Center", {{"x", 0.0f}, {"y", 2.5f}, {"z", 0.0f}}}, {"Height", 15.0f}, {"Radius", 2.0f}});
		GameObject* cameraObject = GameObject::Instantiate("Camera");
		cameraObject->GetTransform()->SetParent(player->GetTransform(), false);
		// 演出前の視点角度へ戻らないことを確かめるため、保存されている見上げ角を持たせる。
		cameraObject->GetTransform()->SetLocalRotation(-30.0f, 0.0f, 0.0f);
		FirstPersonCamera* camera = cameraObject->AddComponent<FirstPersonCamera>();
		PlayerMover* mover = player->AddComponent<PlayerMover>();
		mover->LoadComponent({{"PlayerCamera", cameraObject->GetUUID()}, {"standingHeight", StandingHeight}});
		PlayerDetector* detector = player->AddComponent<PlayerDetector>();
		PlayerInventory* inventory = player->AddComponent<PlayerInventory>();
		PlayerCapture* capture = player->AddComponent<PlayerCapture>();
		ItemPickupMarker* marker = player->AddComponent<ItemPickupMarker>();

		GameObject* hud = GameObject::Instantiate("Hud", GameObjectSpace::UI);
		GameObject* messageObject = GameObject::Instantiate("WakeUpMessage", GameObjectSpace::UI);
		messageObject->GetRectTransform()->SetParent(hud->GetRectTransform(), false);
		UIText* messageText = messageObject->AddComponent<UIText>();
		messageText->LoadComponent({{"Text", "配置確認用の文章"}, {"TypewriterSoundEnabled", false}});
		// 独白の裏の帯。不透明のまま保存されていても、独白を出すまでは消えていることを確かめる。
		GameObject* messageBandObject = GameObject::Instantiate("WakeUpMessageBand", GameObjectSpace::UI);
		messageBandObject->GetRectTransform()->SetParent(hud->GetRectTransform(), false);
		Image* messageBand = messageBandObject->AddComponent<Image>();
		messageBand->SetImage("default");
		messageBand->SetColor(Color(1.0f, 1.0f, 1.0f, 1.0f));
		GameObject* blackout = GameObject::Instantiate("Blackout", GameObjectSpace::UI);
		Image* blackoutImage = blackout->AddComponent<Image>();
		blackoutImage->SetImage("default");
		blackoutImage->SetColor(Color(0.0f, 0.0f, 0.0f, 0.0f));

		// カメラ参照は空にし、プレイヤーの子のFirstPersonCameraを自動で使うことも確かめる。
		const nlohmann::json references = {
			{"PlayerObject", player->GetUUID()},
			{"BlackoutObject", blackout->GetUUID()},
			{"HudObject", hud->GetUUID()},
			{"MessageTextObject", messageObject->GetUUID()},
			{"MessageBackgroundObject", messageBandObject->GetUUID()}};
		GameObject* cutsceneObject = GameObject::Instantiate("WakeUp");
		WakeUpCutscene* cutscene = cutsceneObject->AddComponent<WakeUpCutscene>();
		cutscene->LoadComponent(references);
		TestPoseCurve(*cutscene);

		// Play開始で、操作とHUDを止めて倒れた姿勢・暗転・最大のぼかしから始まる。
		scene->StartRuntime();
		Transform* cameraTransform = cameraObject->GetTransform();
		Require(cutscene->IsPlaying(), "Cutscene must start with the runtime");
		Require(!mover->IsEnabled() && !camera->IsEnabled() && !marker->IsEnabled(), "Player control and world markers must stop");
		Require(!hud->IsActive() && InputAction::GetCurrentActionMap() == ActionMap::Player, "HUD hides while the Player map keeps the pause shortcut available");
		Require(!detector->IsEnabled() && !inventory->IsEnabled(), "Interaction and item use must be stopped");
		Require(!messageText->IsEnabled() && !messageText->IsTyping(), "Message must hide during the cutscene");
		Require(!messageBand->IsEnabled() && Near(messageBand->GetColor().w, 0.0f), "Message band must hide during the cutscene");
		Require(Near(ScreenEffectState::GetVisionBlurStrength(), 1.0f) && Near(blackoutImage->GetColor().w, 1.0f), "Start must be black and blurred");
		Require(Near(cameraTransform->GetLocalPosition().y, FloorHeight + (StandingHeight - FloorHeight) * 0.08f), "Camera must start near the floor");
		Require(HasRotation(cameraTransform, -70.0f, 0.0f, 25.0f), "Camera must start looking up with a tilted head");

		// 60fpsで約6秒進めると起き上がりが終わる。独白が残っているため、HUDだけを戻して操作は止めたままにする。
		int frames = 0;
		while (cutscene->IsPlaying() && frames < 1000)
		{
			StepRuntime(cutscene, FrameTime);
			++frames;
		}
		Require(frames >= 359 && frames <= 361, "Cutscene must take about 6 seconds");
		Require(hud->IsActive() && marker->IsEnabled(), "HUD and markers must return for the message");
		Require(cutscene->IsControlLocked() && !mover->IsEnabled() && !camera->IsEnabled()
			&& InputAction::GetCurrentActionMap() == ActionMap::Player, "Control must stay stopped until the message ends");
		Require(!detector->IsEnabled() && !inventory->IsEnabled(), "Interaction and item use must stay stopped during the message");
		Require(Near(ScreenEffectState::GetVisionBlurStrength(), 0.0f) && Near(blackoutImage->GetColor().w, 0.0f), "Effects must be cleared");
		Require(Near(cameraTransform->GetLocalPosition().y, StandingHeight), "Camera must end at the standing height");
		Require(HasRotation(cameraTransform, 0.0f, 0.0f, 0.0f), "Camera must end facing forward");

		// 起き上がった後に一度だけ文字送りし、全文が出てから保持・フェードを始める。
		Require(!messageText->IsEnabled(), "Message must wait after standing up");
		StepRuntime(cutscene, 0.3f);
		Require(messageText->IsEnabled() && messageText->IsTyping() && messageText->GetDisplayedText().empty(),
			"Message must start empty after its delay");
		Require(messageBand->IsEnabled() && Near(messageBand->GetColor().w, 1.0f), "Message band must appear with the first character");
		Require(messageText->GetText() == "ここはどこだ、はやくここから脱出しなければ", "Opening message must match the requested text");
		for (int frame = 0; frame < 300 && messageText->IsTyping(); ++frame)
		{
			StepRuntime(messageText, FrameTime);
			StepRuntime(cutscene, FrameTime);
		}
		Require(!messageText->IsTyping() && messageText->GetDisplayedText() == messageText->GetText(), "Message must reach the full text");
		Require(cutscene->IsControlLocked() && !mover->IsEnabled(), "Full text alone must not return control");
		StepRuntime(cutscene, 2.5f);
		Require(Near(messageText->GetOpacity(), 1.0f), "Full text must remain readable during the hold");
		StepRuntime(cutscene, 0.5f);
		StepRuntime(cutscene, 0.25f);
		Require(Near(messageText->GetOpacity(), 0.5f), "Message must fade after the hold");
		Require(Near(messageBand->GetColor().w, 0.5f), "Message band must fade together with the text");
		Require(cutscene->IsControlLocked() && !mover->IsEnabled() && !camera->IsEnabled(), "Control must stay stopped while the message fades");

		// 文章が完全に消えた時点で、プレイヤー操作を有効にする。
		StepRuntime(cutscene, 0.25f);
		Require(!messageText->IsEnabled() && Near(messageText->GetOpacity(), 0.0f), "Message must disappear after fading");
		Require(!messageBand->IsEnabled() && Near(messageBand->GetColor().w, 0.0f), "Message band must disappear with the text");
		Require(!cutscene->IsControlLocked() && mover->IsEnabled() && camera->IsEnabled()
			&& InputAction::GetCurrentActionMap() == ActionMap::Player, "Control must return when the message is gone");
		Require(detector->IsEnabled() && inventory->IsEnabled(), "Interaction and item use must resume after the message");

		// 視点操作の基準角が演出後の姿勢へ同期されていれば、操作再開の最初の更新でも視点が飛ばない。
		StepRuntime(camera, FrameTime);
		Require(HasRotation(cameraTransform, 0.0f, 0.0f, 0.0f), "First look update must not snap back to the old pitch");
		Require(HasRotation(player->GetTransform(), 0.0f, 40.0f, 0.0f), "Player yaw must be kept");

		StepRuntime(cutscene, 10.0f);
		Require(!messageText->IsEnabled(), "Completed message must not replay on its own");

		// 再再生した演出でも文章を出し直せ、再生途中からやり直しても古い文字を残さない。
		cutscene->StartRuntime();
		while (cutscene->IsPlaying()) StepRuntime(cutscene, 0.1f);
		StepRuntime(cutscene, 0.3f);
		StepRuntime(messageText, 0.06f);
		Require(messageText->IsTyping() && !messageText->GetDisplayedText().empty(), "Replay must start the message again");
		cutscene->StartRuntime();
		Require(!messageText->IsEnabled() && !messageText->IsTyping(), "Restart must cancel the previous message");
		while (cutscene->IsPlaying()) StepRuntime(cutscene, 0.1f);
		// 操作を止めている途中からやり直しても、最後には操作を返す。
		for (int frame = 0; frame < 2000 && cutscene->IsControlLocked(); ++frame)
		{
			StepRuntime(messageText, FrameTime);
			StepRuntime(cutscene, FrameTime);
		}
		Require(!cutscene->IsControlLocked() && mover->IsEnabled() && camera->IsEnabled(), "Restarted cutscene must still return control");
		Require(detector->IsEnabled() && inventory->IsEnabled(), "Restarted cutscene must restore interaction and item use");

		// 文章の表示先が無い場合は待つものが無いため、起き上がりの終了と同時に操作を返す。
		mover->SetEnabled(false);
		inventory->SetEnabled(false);
		WakeUpCutscene* silent = GameObject::Instantiate("SilentWakeUp")->AddComponent<WakeUpCutscene>();
		silent->LoadComponent({{"PlayerObject", player->GetUUID()}, {"BlackoutObject", blackout->GetUUID()}, {"HudObject", hud->GetUUID()}});
		silent->StartRuntime();
		Require(silent->IsControlLocked() && !mover->IsEnabled(), "Cutscene without a message must still stop control");
		while (silent->IsPlaying()) StepRuntime(silent, 0.1f);
		Require(!silent->IsControlLocked() && mover->IsEnabled() && camera->IsEnabled()
			&& InputAction::GetCurrentActionMap() == ActionMap::Player, "Cutscene without a message must return control at once");
		Require(detector->IsEnabled() && inventory->IsEnabled(), "Ending the cutscene must enable interaction and item use");

		// Enableを外した演出は再生せず、保存時に不透明だった暗転用の画像も透明にする。
		blackoutImage->SetColor(Color(0.0f, 0.0f, 0.0f, 1.0f));
		WakeUpCutscene* skipped = GameObject::Instantiate("SkippedWakeUp")->AddComponent<WakeUpCutscene>();
		skipped->LoadComponent(references);
		skipped->SetEnabled(false);
		skipped->StartRuntime();
		Require(!skipped->IsPlaying() && mover->IsEnabled() && Near(blackoutImage->GetColor().w, 0.0f), "Disabled cutscene must not play");
		StepRuntime(skipped, 10.0f);
		Require(!messageText->IsEnabled(), "Disabled cutscene must not show the opening message");

		// 起床中に掴まれた場合は、起床の画面効果を消して視点操作を止めたままにする。
		WakeUpCutscene* interrupted = GameObject::Instantiate("InterruptedWakeUp")->AddComponent<WakeUpCutscene>();
		interrupted->LoadComponent(references);
		interrupted->StartRuntime();
		Require(interrupted->IsPlaying() && !camera->IsEnabled(), "Second cutscene must start");
		capture->OnCaptured(*GameObject::Instantiate("Captor"));
		StepRuntime(interrupted, FrameTime);
		Require(!interrupted->IsPlaying() && !camera->IsEnabled() && !mover->IsEnabled(), "Death must abort and leave movement stopped");
		Require(!detector->IsEnabled() && !inventory->IsEnabled(), "Death must keep interaction and item use stopped");
		Require(Near(ScreenEffectState::GetVisionBlurStrength(), 0.0f) && Near(blackoutImage->GetColor().w, 0.0f), "Death must clear effects");
		Require(hud->IsActive() && marker->IsEnabled(), "Death must restore the HUD");
		StepRuntime(interrupted, 10.0f);
		Require(!messageText->IsEnabled() && !messageText->IsTyping(), "Death abort must not show the message");
		Require(!interrupted->IsControlLocked() && !mover->IsEnabled(), "Death abort must release the lock without returning movement");

		// 演出の途中でシーンが破棄されても、保存されないぼかしが次のシーンへ残らない。
		WakeUpCutscene* destroyed = GameObject::Instantiate("DestroyedWakeUp")->AddComponent<WakeUpCutscene>();
		destroyed->LoadComponent({{"CameraObject", cameraObject->GetUUID()}});
		destroyed->StartRuntime();
		Require(destroyed->IsPlaying() && ScreenEffectState::GetVisionBlurStrength() > 0.0f, "Third cutscene must blur the view");
		manager.Uninit();
		Require(Near(ScreenEffectState::GetVisionBlurStrength(), 0.0f), "Destroying a playing cutscene must clear the blur");

		std::cout << "PASS: blur rendering, pose curve, control stop until message end, look sync, opening message, hold/fade, replay, no-message return, disabled skip, death abort, destroy cleanup\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
