#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "SoundManager.h"
#include "UI/RectTransform.h"
#include "UI/UIText.h"
#include "EngineTestSupport.h"
#include "RenderTestSupport.h"
#include <ScreenGrab.h>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>
#include <vector>
#include <wincodec.h>
#include "RuntimeTestSupport.h"

namespace
{
	/**
	 * @brief 日本語・補助文字の境界、一定間隔の文字送り、フレームレート非依存、原文保持を確認する
	 * @param text 検証する実際のUIText
	 */
	void TestPlayback(UIText& text)
	{
		text.LoadComponent({{"TypewriterSoundEnabled", false}});
		const std::string original = "あA😀、い";
		text.SetText(original);
		Require(!text.IsTyping() && text.GetDisplayedText() == original, "Normal SetText must show the full text");
		text.StartTypewriter(0.125f);
		Require(text.IsTyping() && text.GetDisplayedText().empty(), "Typewriter must start empty");
		StepRuntime(text, 0.0625f);
		Require(text.GetDisplayedText().empty(), "First character must wait for its interval");
		StepRuntime(text, 0.0625f);
		Require(text.GetDisplayedText() == "あ", "Japanese character must not be split");
		Require(text.GetText() == original && text.SaveComponent()["Text"] == original, "Typing must preserve the serialized full text");
		text.SetText(original);
		Require(text.IsTyping(), "Setting unchanged text must preserve playback");
		StepRuntime(text, 0.25f);
		Require(text.GetDisplayedText() == "あA😀", "A slow frame must reveal multiple complete characters");
		StepRuntime(text, 0.125f);
		Require(text.GetDisplayedText() == "あA😀、", "Punctuation must advance like any other character");
		StepRuntime(text, 0.125f);
		Require(!text.IsTyping() && text.GetDisplayedText() == original, "Typing must finish with the full text");

		// 2進数で正確に表せる刻みを使い、時間の丸め誤差ではなく更新回数への依存を調べる。
		text.StartTypewriter(0.125f);
		StepRuntime(text, 0.4375f);
		const std::string slowFrame = text.GetDisplayedText();
		Require(slowFrame == "あA😀", "A slow frame must keep the leftover time below one interval");
		text.StartTypewriter(0.125f);
		for (int frame = 0; frame < 7; ++frame) StepRuntime(text, 0.0625f);
		Require(text.GetDisplayedText() == slowFrame, "Frame partitioning must not change visible characters");
		text.UpdateEditor(10.0f);
		text.StartRuntime();
		Require(text.GetDisplayedText() == slowFrame, "Pause or delayed initialization must not advance or restart typing");
		StepRuntime(text, -1.0f);
		StepRuntime(text, std::numeric_limits<float>::quiet_NaN());
		Require(text.GetDisplayedText() == slowFrame, "Invalid time must not advance playback");
		text.CompleteTypewriter();
		Require(!text.IsTyping() && text.GetDisplayedText() == original, "Complete must reveal the remainder immediately");
		text.StartTypewriter();
		text.SetText("変更後");
		Require(!text.IsTyping() && text.GetDisplayedText() == "変更後", "Replacing the text must cancel the previous playback");
		text.StartTypewriter(0.0f);
		Require(!text.IsTyping() && text.GetDisplayedText() == "変更後", "Zero interval must show the full text");
		text.StartTypewriter(std::numeric_limits<float>::quiet_NaN());
		Require(!text.IsTyping(), "Invalid interval must not start playback");
		text.SetText("");
		text.StartTypewriter();
		Require(!text.IsTyping(), "Empty text must finish immediately");
		text.SetText(std::string("\xe3\x81", 2));
		text.StartTypewriter();
		Require(!text.IsTyping(), "Malformed UTF-8 must not enter playback");
	}

	/**
	 * @brief 指定音源が文字送りの間だけ鳴り、全文表示・差し替え・破棄で止まることを実際のXAudio2で確認する
	 * @param text 打鍵音を鳴らすUIText
	 */
	void TestSound(UIText& text)
	{
		const SoundData& definition = SoundDataBase::GetInstance().GetDefinition(SELabel::TypeWrite);
		Require(definition.assetKey == "SE_TypeWrite" && definition.loop && !definition.affectsGameplay,
			"Typewriter must use the looping presentation sound");
		Require(!AssetRegistry::GetInstance().GetSoundPath("SE_TypeWrite").empty(), "MP3 asset must be registered");
		SoundManager& sound = SoundManager::GetInstance();
		GameObject* owner = text.GetOwner();
		text.LoadComponent({{"TypewriterSoundEnabled", true}});
		text.SetText("あ、いうえお");
		Require(!sound.IsSEPlaying(SELabel::TypeWrite, owner), "Sound must not play before typing starts");
		text.StartTypewriter(0.125f);
		Require(sound.IsSEPlaying(SELabel::TypeWrite, owner), "Starting must play the MP3");
		StepRuntime(text, 0.25f);
		Require(sound.IsSEPlaying(SELabel::TypeWrite, owner), "Sound must keep playing through punctuation");
		text.CompleteTypewriter();
		Require(!sound.IsSEPlaying(SELabel::TypeWrite, owner), "Completing must stop the looping sound");
		text.StartTypewriter(0.125f);
		StepRuntime(text, 0.125f);
		StepRuntime(text, 2.0f);
		Require(!text.IsTyping() && !sound.IsSEPlaying(SELabel::TypeWrite, owner), "Natural completion must stop the sound");
		text.StartTypewriter(0.125f);
		StepRuntime(text, 0.125f);
		text.SetText("差し替え");
		Require(!sound.IsSEPlaying(SELabel::TypeWrite, owner), "Replacing the text must stop the sound");

		// 別のUITextの音は止めず、破棄した表示先のVoiceだけを確実に解放する。
		GameObject* temporary = GameObject::Instantiate("TemporaryText", GameObjectSpace::UI);
		UIText* temporaryText = temporary->AddComponent<UIText>();
		temporaryText->SetText("破棄の確認");
		temporaryText->StartTypewriter(0.125f);
		StepRuntime(temporaryText, 0.125f);
		text.StartTypewriter(0.125f);
		StepRuntime(text, 0.125f);
		Require(sound.IsSEPlaying(SELabel::TypeWrite, temporary), "Temporary text must play its own voice");
		temporary->RemoveComponent(temporaryText);
		Require(!sound.IsSEPlaying(SELabel::TypeWrite, temporary) && sound.IsSEPlaying(SELabel::TypeWrite, owner),
			"Destroying a UIText must stop only its own sound");
		text.CompleteTypewriter();
	}

	/**
	 * @brief 実際のUI描画結果を画像とピクセル列へ取り出し、文字送りが描画にも反映されることを調べる
	 * @param renderer 描画先
	 * @param text 描画するUIText
	 * @param path 確認用PNGの保存先
	 * @return 描画されたピクセル列
	 */
	std::vector<std::uint8_t> CaptureText(Renderer& renderer, UIText& text, const std::filesystem::path& path)
	{
		renderer.BeginScenePass();
		renderer.ApplyPostProcess(false);
		renderer.BeginUIPass();
		text.DrawUI(&renderer);
		const Microsoft::WRL::ComPtr<ID3D11Texture2D> target = GetBoundTarget();
		Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), target.Get(),
			GUID_ContainerFormatPng, path.c_str())), "Capture text rendering");
		std::vector<std::uint8_t> pixels;
		ForEachReadbackRow(target.Get(), [&](UINT, const std::uint8_t* row)
			{
				pixels.insert(pixels.end(), row, row + renderer.GetWidth() * 4);
			});
		return pixels;
	}
}

/**
 * @brief UITextの文字送り・原文保持・打鍵音・実描画を検証する
 * @return 成功なら0、失敗なら1
 */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	const std::filesystem::path outputDir = projectDir.parent_path() / "x64/UITextTypewriterTests";
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");
		Scene* scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::DebugScene);
		GameObject* object = GameObject::Instantiate("TypewriterText", GameObjectSpace::UI);
		UIText* text = object->AddComponent<UIText>();
		object->GetRectTransform()->SetSize({800.0f, 52.0f});
		object->GetRectTransform()->SetAnchoredPosition({0.0f, 250.0f});
		scene->StartRuntime();
		TestPlayback(*text);
		TestSound(*text);

		HWND window = CreateWindowExW(0, L"STATIC", L"Typewriter test", WS_OVERLAPPEDWINDOW,
			0, 0, 1280, 720, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden render window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(1280, 720, window)), "UI renderer");
		text->LoadComponent({{"TypewriterSoundEnabled", false}});
		text->SetText("ここはどこだ、はやくここから脱出しなければ");
		text->StartTypewriter();
		const std::vector<uint8_t> empty = CaptureText(renderer, *text, outputDir / "empty.png");
		StepRuntime(text, 0.5f);
		const std::vector<uint8_t> partial = CaptureText(renderer, *text, outputDir / "partial.png");
		text->CompleteTypewriter();
		const std::vector<uint8_t> full = CaptureText(renderer, *text, outputDir / "full.png");
		Require(empty != partial && partial != full, "UI must render only the revealed text");
		renderer.UninitWindow();
		DestroyWindow(window);
		manager.Uninit();
		std::cout << "PASS: UTF-8 boundaries, frame timing, original text, MP3 playback/cleanup, UI rendering\n";
		std::cout.flush();
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		manager.Uninit();
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		std::_Exit(1);
	}
}
