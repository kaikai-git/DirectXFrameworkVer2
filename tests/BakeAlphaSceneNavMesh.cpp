#include "Component/NavMesh/NavMeshSurface.h"
#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "EngineTestSupport.h"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>

/**
 * @brief AlphaSceneのNavMeshを、エディターのBuildボタンと同じ手順で焼き直して保存する
 *
 * ドアを開け閉めできるよう、ドアの板を除いて戸口を別の区分で焼いたNavMeshに作り直すために使う。
 * 保存先はシーンのNavMeshSurfaceに設定されたファイルで、NPCTestSceneも同じファイルを使う。
 * @return 焼き直して保存できた場合は0、それ以外は1
 */
int main()
{
	const auto projectDir = std::filesystem::current_path();
	auto& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");

		// エディターでBuildを押すときと同じく、Edit中のシーンから焼く。屋根はPlay開始時にだけ有効になるため、焼き込まれない。
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		// 生成待ちのGameObjectを配置し、親子関係を復元してワールド行列を確定させてから形状を集める。
		scene->StartEditor();
		scene->UpdateEditor(0.0f);

		NavMeshSurface* surface = nullptr;
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			if (NavMeshSurface* found = object->GetComponent<NavMeshSurface>())
			{
				surface = found;
				break;
			}
		}
		Require(surface != nullptr, "AlphaScene must have a NavMeshSurface");
		Require(surface->Build(), "NavMesh must build and save");

		manager.Uninit();
		std::cout << "PASS: AlphaScene NavMesh rebuilt with doorway areas\n";
		std::cout.flush();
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
