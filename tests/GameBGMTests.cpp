#include "Asset/AssetRegistry.h"
#include "SoundDataBase.h"
#include "TestSupport.h"
#include "XAudio2Backend.h"
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>

namespace
{
	/**
	 * @brief AlphaSceneにゲーム中のBGMを流すGameManagerが1つだけ置かれていることを確認する
	 * @param projectDir プロジェクトのフォルダー
	 */
	void TestAlphaSceneHasGameManager(const std::filesystem::path& projectDir)
	{
		std::ifstream file(projectDir / "Json/AlphaScene.json");
		nlohmann::json data;
		file >> data;

		int managerCount = 0;
		for (const nlohmann::json& object : data.at("Objects"))
		{
			for (const nlohmann::json& component : object.at("Components"))
			{
				if (component.value("Type", "") != "GameManager")
				{
					continue;
				}
				++managerCount;
				Require(object.value("Active", false) && component.value("Enable", false), "GameManager must be active to start the BGM");
				// 起床演出の暗転中に急に鳴り出さないよう、無音から立ち上げる。
				Require(component.value("BGMFadeInDuration", 0.0f) > 0.0f, "Game BGM must fade in");
			}
		}
		// 複数あるとPlay開始時に同じ曲の再生要求が重なるため、1つだけ置く。
		Require(managerCount == 1, "AlphaScene must have exactly one GameManager");
	}

	/**
	 * @brief BGM_Gameを含むすべてのBGM・SEを読み込めて、ゲーム中のBGMを再生できることを確認する
	 *
	 * 初期化はBGMを1曲でも読み込めないと途中で打ち切られ、SEも含めてすべての音が鳴らなくなる。
	 * BGM_Gameは24bit・96kHzのWAVで、Media Foundationで16bitへ変換して読み込む経路を通るため、実際のファイルで確かめる。
	 */
	void TestGameBGMLoads()
	{
		XAudio2Backend backend;
		const HRESULT hr = backend.Init();
		Require(SUCCEEDED(hr), "Sound initialization must load every BGM including BGM_Game (HRESULT " + std::to_string(static_cast<long>(hr)) + ")");
		backend.PlayBGM(BGMLabel::Game);
		// 環境音として足音や物音を聞き取れるよう、フェードしきった状態でもほかの曲の半分の音量で鳴らす。
		backend.SetBGMVoiceVolume(BGMLabel::Game, 1.0f);
		Require(std::fabs(backend.GetBGMVoiceVolume(BGMLabel::Game) - 0.5f) < 0.001f, "Game BGM must play at half volume");
		backend.SetBGMVoiceVolume(BGMLabel::Game, 0.5f);
		Require(std::fabs(backend.GetBGMVoiceVolume(BGMLabel::Game) - 0.25f) < 0.001f, "Fades must scale the halved volume");
		// ほかの曲の音量は変えない。
		backend.PlayBGM(BGMLabel::TitleA);
		backend.SetBGMVoiceVolume(BGMLabel::TitleA, 1.0f);
		Require(std::fabs(backend.GetBGMVoiceVolume(BGMLabel::TitleA) - 1.0f) < 0.001f, "Other BGM must keep full volume");
		backend.StopBGM(BGMLabel::TitleA);
		backend.Update();
		backend.StopBGM(BGMLabel::Game);
		backend.Uninit();
	}
}

/**
 * @brief ゲーム中のBGMの読み込みとAlphaSceneへの配置を検証する
 * @return すべて成功した場合は0、それ以外は1
 */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	try
	{
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		Require(!AssetRegistry::GetInstance().GetSoundPath("BGM_Game").empty(), "BGM_Game must be registered");
		// 音声の初期化はBGMに続けてSEも読み込むため、ゲームの起動時と同じくSEの定義を先に読み込んでおく。
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");

		TestAlphaSceneHasGameManager(projectDir);
		TestGameBGMLoads();

		std::cout << "PASS: AlphaScene GameManager, BGM_Game load and playback, half volume\n";
		std::cout.flush();
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		std::_Exit(1);
	}
}
