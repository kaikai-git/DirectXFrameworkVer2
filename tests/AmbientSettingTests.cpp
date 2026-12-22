#include "ComponentFactory.h"
#include "SceneManager.h"
#include "SoundManager.h"
#include "SoundDataBase.h"
#include "Asset/AssetRegistry.h"
#include "Light/LightManager.h"
#include "TestSupport.h"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace
{
	/**
	 * @brief LightManagerが現在のディレクトリから読む相対パスへ、テスト用の設定ファイルを書き出す
	 * @param settings 書き出す設定
	 */
	void WriteLightSettings(const nlohmann::json& settings)
	{
		const std::filesystem::path path = "assets/Data/Lighting/LightSettings.json";
		std::filesystem::create_directories(path.parent_path());
		std::ofstream file(path);
		file << settings.dump(4);
	}

	/**
	 * @brief GPUへ送る環境光が期待値と一致するか判定する
	 * @param color 期待する色
	 * @param intensity 期待する強さ
	 * @return 一致する場合true
	 */
	bool IsRenderedAmbient(const DirectX::SimpleMath::Vector3& color, float intensity)
	{
		const LightConstantBuffer buffer = LightManager::GetInstance().BuildLightBuffer(nullptr, 0, 0);
		// JSONを経由しても誤差が出ないよう、テスト値は2の累乗の分数だけを使っているため完全一致で比較する。
		return buffer.ambientColor == color && buffer.ambientIntensity == intensity;
	}
}

/**
 * @brief 実際のSceneManagerでPlay・Pause・Stopを行い、環境光が編集用とゲーム用で切り替わることを検証する
 * @return すべて成功した場合は0、失敗した場合は1
 */
int main()
{
	using DirectX::SimpleMath::Vector3;
	SceneManager& manager = SceneManager::GetInstance();
	LightManager& lights = LightManager::GetInstance();
	const std::filesystem::path projectDirectory = std::filesystem::current_path();
	try
	{
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init((projectDirectory / "assets").string());
		SoundDataBase::GetInstance().Init();
		SoundManager::GetInstance().SetMasterVolume(0.0f);

		// 本番の設定ファイルを書き換えないよう、専用ディレクトリで設定ファイルと空のSceneを用意する。
		const std::filesystem::path fixture = projectDirectory.parent_path() / "x64" / "AmbientSettingTests" / "fixture";
		std::filesystem::remove_all(fixture);
		std::filesystem::create_directories(fixture);
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(SceneName::Title);
		manager.ApplyPendingChanges();
		Require(manager.IsEditMode(), "Test must start in Edit");

		const Vector3 editorColor(0.25f, 0.5f, 0.75f);
		const float editorIntensity = 2.0f;

		// ゲーム用のキーが無い既存の設定ファイルでは、Play開始で明るさが変わってはならない。
		WriteLightSettings({
			{ "Version", 1 },
			{ "AmbientColor", { editorColor.x, editorColor.y, editorColor.z } },
			{ "AmbientIntensity", editorIntensity } });
		lights.LoadLightSetting();
		Require(IsRenderedAmbient(editorColor, editorIntensity), "Legacy file must load into the editor ambient");
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsSimulationRunning(), "Play must start");
		Require(IsRenderedAmbient(editorColor, editorIntensity), "Legacy file must use the same ambient in Play");
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();

		const Vector3 gameColor(0.125f, 0.0625f, 0.5f);
		const float gameIntensity = 0.5f;
		WriteLightSettings({
			{ "Version", 1 },
			{ "AmbientColor", { editorColor.x, editorColor.y, editorColor.z } },
			{ "AmbientIntensity", editorIntensity },
			{ "GameAmbientColor", { gameColor.x, gameColor.y, gameColor.z } },
			{ "GameAmbientIntensity", gameIntensity } });
		lights.LoadLightSetting();
		Require(IsRenderedAmbient(editorColor, editorIntensity), "Edit must render the editor ambient");

		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		Require(IsRenderedAmbient(gameColor, gameIntensity), "Play start must switch to the game ambient");

		// Pause中もゲームの見た目のまま止まり、編集用へ戻ってはならない。
		manager.RequestPausePlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsPaused(), "Pause must apply");
		Require(IsRenderedAmbient(gameColor, gameIntensity), "Pause must keep the game ambient");

		// Play中に保存しても、描画中のゲーム用の値で編集用のキーを上書きしてはならない。
		lights.SaveLightSetting();
		std::ifstream savedFile("assets/Data/Lighting/LightSettings.json");
		const nlohmann::json saved = nlohmann::json::parse(savedFile);
		Require(saved.at("AmbientColor") == nlohmann::json({ editorColor.x, editorColor.y, editorColor.z }) &&
			saved.at("AmbientIntensity") == editorIntensity, "Saving in Play must keep the editor ambient keys");
		Require(saved.at("GameAmbientColor") == nlohmann::json({ gameColor.x, gameColor.y, gameColor.z }) &&
			saved.at("GameAmbientIntensity") == gameIntensity, "Saving must write the game ambient keys");

		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsEditMode(), "Stop must return to Edit");
		Require(IsRenderedAmbient(editorColor, editorIntensity), "Stop must return to the editor ambient");

		// 負の強さは画面を不自然に暗くするため、読み込み時に0へ丸める。
		WriteLightSettings({
			{ "AmbientColor", { editorColor.x, editorColor.y, editorColor.z } },
			{ "AmbientIntensity", editorIntensity },
			{ "GameAmbientIntensity", -3.0f } });
		lights.LoadLightSetting();
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		Require(IsRenderedAmbient(editorColor, 0.0f), "Missing game color must fall back and negative intensity must clamp");
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();

		manager.Uninit();
		std::filesystem::current_path(projectDirectory);
		std::cout << "PASS: legacy fallback, Play/Pause/Stop ambient switching, save in Play, intensity clamp\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		manager.Uninit();
		std::filesystem::current_path(projectDirectory);
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
