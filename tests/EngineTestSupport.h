#pragma once

#include "SceneManager.h"
#include "TestSupport.h"

#include <filesystem>

/**
 * @brief 本番シーンの敵や演出を起動しないよう、シーンJSONの無い場所で空のシーンを開く
 * @param projectDir テスト実行時の作業フォルダー。シーンを開いた後に戻す
 * @param fixtureDir シーンJSONの無いフォルダー。無ければ作成する
 * @param sceneName 開くシーン
 * @return 開いたシーン
 */
inline Scene* OpenEmptyScene(
	const std::filesystem::path& projectDir,
	const std::filesystem::path& fixtureDir,
	SceneName sceneName)
{
	SceneManager& manager = SceneManager::GetInstance();
	std::filesystem::create_directories(fixtureDir);
	std::filesystem::current_path(fixtureDir);
	manager.RequestChangeScene(sceneName);
	manager.ApplyPendingChanges();
	std::filesystem::current_path(projectDir);
	Scene* scene = manager.GetCurrentScene();
	Require(scene != nullptr, "Fixture scene missing");
	return scene;
}
