#include "Asset/AssetPreloadUtility.h"
#include "Asset/AssetRegistry.h"
#include "Component/Animation/Animator.h"
#include "Component/Common/SkeletalMeshRenderer.h"
#include "GameObject.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "TestSupport.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <filesystem>
#include <fstream>
#include <iostream>

/** @brief モデルとクリップの一覧と実際の読み込みを検証する処理をまとめる */
namespace
{
	/**
	 * @brief Inspectorの各一覧で選べる実ファイルが、対応する種類のデータを持つことを確かめる
	 * @details
	 * - モデル一覧の全ファイルをAssimpで解析し、メッシュの有無を調べる
	 * - クリップ一覧の全キーをAnimatorから読み込み、再生できるデータか確かめる
	 */
	void TestRegisteredAssets()
	{
		const auto& assets = AssetRegistry::GetInstance();
		Require(!assets.GetModelMap().empty() && !assets.GetAnimationMap().empty(), "Both asset lists must contain files");
		Assimp::Importer importer;
		for (const auto& [key, path] : assets.GetModelMap())
		{
			const auto* scene = importer.ReadFile(path, 0);
			Require(scene && scene->HasMeshes(), "Missing mesh for " + key + " in " + path);
		}
		for (const auto& [key, path] : assets.GetAnimationMap())
		{
			Require(Animator::LoadAnimationClip(key) != nullptr, "Invalid clip for " + key + " in " + path);
		}
	}

	/**
	 * @brief 種類別のキーの解決、クリップの先読み、スケルタルモデルの失敗原因を確かめる
	 * @param projectDir アセットのあるプロジェクトフォルダ
	 * @details
	 * - 実データのクリップを取得し、モデルとクリップに同名キーを持つテスト用フォルダを用意する
	 * - 旧Modelが無視されることと、配置先ごとのキーの解決と先読みを検証する
	 * - Rendererに失敗するキーを設定して原因が区別されることを確認し、実データの一覧へ戻す
	 */
	void TestAssetKinds(const std::filesystem::path& projectDir)
	{
		namespace fs = std::filesystem;
		auto& assets = AssetRegistry::GetInstance();
		const auto clip = assets.GetAnimationPath("Warden_DragWalk_v30");
		const auto dual = assets.GetAnimationPath("Warden_Cross_Roar_v37");
		Require(!clip.empty() && !dual.empty() && assets.GetModelPath("Warden_Cross_Roar_v37").empty(),
			"The combined FBX in Animation must be available only as a clip");

		const auto fixture = projectDir.parent_path() / "x64/AssetRegistryTests/AssetKinds";
		for (const char* folder : {"Mesh", "Animation", "Model", "Image", "Sound"})
		{
			fs::create_directories(fixture / folder);
		}
		for (const char* path : {"Mesh/ModelOnly.OBJ", "Mesh/Shared.fbx", "Model/Legacy.x",
			"Animation/StaticReference.obj"})
		{
			std::ofstream file(fixture / path);
			file << "invalid test model";
			Require(file.good(), std::string("Write fixture: ") + path);
		}
		const auto animation = fixture / "Animation/AnimationOnly.fbx";
		const auto sharedAnimation = fixture / "Animation/Shared.fbx";
		const auto dualMesh = fixture / "Mesh/Warden_Cross_Roar_v37.fbx";
		fs::copy_file(clip, animation, fs::copy_options::overwrite_existing);
		fs::copy_file(clip, sharedAnimation, fs::copy_options::overwrite_existing);
		fs::copy_file(clip, fixture / "Mesh/ClipWithoutMesh.fbx", fs::copy_options::overwrite_existing);
		fs::copy_file(dual, dualMesh, fs::copy_options::overwrite_existing);

		assets.Init(fixture);
		Require(assets.GetModelMap().contains("ModelOnly") && !assets.GetAnimationMap().contains("ModelOnly"),
			"Only the model list may contain a Mesh asset");
		Require(assets.GetAnimationMap().contains("AnimationOnly") && !assets.GetModelMap().contains("AnimationOnly"),
			"Only the clip list may contain an Animation asset");
		Require(!assets.GetAnimationMap().contains("StaticReference"), "OBJ files in the animation folder must be ignored");
		Require(assets.GetModelPath("Legacy").empty() && assets.GetAnimationPath("Legacy").empty(),
			"Neither list may scan the old Model directory");
		Require(assets.GetModelPath("Shared") == (fixture / "Mesh/Shared.fbx").generic_string() &&
			assets.GetAnimationPath("Shared") == sharedAnimation.generic_string(), "Each list must resolve its own file for a shared key");
		Require(assets.GetModelPath("Warden_Cross_Roar_v37") == dualMesh.generic_string() &&
			assets.GetAnimationPath("Warden_Cross_Roar_v37").empty(), "A Mesh FBX must resolve only as a model even if it contains animation");

		AssetPreloadUtility::PreloadAnimation("AnimationOnly");
		// ファイルを消してもAnimatorから再生できれば、先読みが同じクリップのパスを使ったことが分かる。
		Require(fs::remove(animation), "Remove the preloaded clip fixture");
		Require(Animator::LoadAnimationClip("AnimationOnly") != nullptr, "The clip-only key must play from the preload cache");
		Require(Animator::LoadAnimationClip("Shared") != nullptr, "Playback must use the clip when its key also has a model");

		GameObject object;
		auto* renderer = object.AddComponent<SkeletalMeshRenderer>();
		renderer->SetModel("AnimationOnly");
		Require(renderer->GetModelLoadStatus() == SkeletalModelLoadStatus::KeyNotFound, "A clip-only key is missing from the model list");
		renderer->SetModel("Shared");
		Require(renderer->GetModelLoadStatus() == SkeletalModelLoadStatus::ParseFailed, "The malformed model must fail parsing");
		renderer->SetModel("ClipWithoutMesh");
		Require(renderer->GetModelLoadStatus() == SkeletalModelLoadStatus::NoMesh, "A readable FBX with only animation has no mesh");

		ResourceManager::Clear();
		assets.Init(projectDir / "assets");
		renderer->SetModel("Warden_Mesh_v30");
		Require(renderer->GetModelLoadStatus() == SkeletalModelLoadStatus::Loaded && renderer->GetMesh(),
			"A valid model must clear the previous loading error");
	}
}

/**
 * @brief アセットの種類別の解決と、モデルを読み込めない場合の原因を検証する
 * @return 成功なら0、失敗なら1
 * @details
 * - D3Dデバイスとアセット一覧を初期化し、各一覧の全ファイルを読み込む
 * - テスト用フォルダで、種類別の読み込みとエラーの区別を確認する
 */
int main()
{
	try
	{
		const auto projectDir = std::filesystem::current_path();
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		TestRegisteredAssets();
		TestAssetKinds(projectDir);
		std::cout << "PASS: separate asset lists, ignored legacy folder, dual-use FBX, preloading and model load errors\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
