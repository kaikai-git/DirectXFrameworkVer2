#include "Asset/AssetPreloadUtility.h"
#include "Asset/AssetRegistry.h"
#include "Component/Animation/Animator.h"
#include "Component/Common/SkeletalMeshRenderer.h"
#include "GameObject.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "SkeletalMesh.h"
#include "TestSupport.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
#include <wrl/client.h>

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
		const AssetRegistry& assets = AssetRegistry::GetInstance();
		Require(!assets.GetModelMap().empty() && !assets.GetAnimationMap().empty(), "Both asset lists must contain files");
		Assimp::Importer importer;
		for (const auto& [key, path] : assets.GetModelMap())
		{
			const aiScene* scene = importer.ReadFile(path, 0);
			Require(scene && scene->HasMeshes(), "Missing mesh for " + key + " in " + path);
		}
		for (const auto& [key, path] : assets.GetAnimationMap())
		{
			Require(Animator::LoadAnimationClip(key) != nullptr, "Invalid clip for " + key + " in " + path);
		}
	}

	/**
	 * @brief 静的メッシュの材質のうち、指定した画像ファイルを参照するもののテクスチャを返す
	 * @param mesh 調べる静的メッシュ
	 * @param fileName 参照先のファイル名（フォルダを含まない）
	 * @return 見つかったテクスチャ。参照する材質が無ければ nullptr
	 */
	std::shared_ptr<Texture> FindDiffuseTexture(const StaticMesh& mesh, const std::string& fileName)
	{
		const std::vector<std::string>& names = mesh.GetTextureNames();
		const std::vector<std::shared_ptr<Texture::TextureType>>& textures = mesh.GetTextures();
		for (std::size_t i = 0; i < names.size() && i < textures.size(); ++i)
		{
			// 監禁室のモデルは「..\House_Floorplan\textures\」から参照しているため、フォルダを除いて比べる。
			if (textures[i] && std::filesystem::path(names[i]).filename() == fileName)
			{
				return textures[i]->diffuse;
			}
		}
		return nullptr;
	}

	/**
	 * @brief 別々のモデルが同じ画像を共有し、小物と人物が想定した回数で描かれることを確認する
	 * @details
	 * - 家と監禁室のモデルが、書き方の違う参照先からでも同じ画像を1枚だけ共有することを調べる
	 * - 瓶とドアは1回だけ描き、プレイヤーは頭部と胴体で画像を共有することを確認する
	 */
	void TestSharedTextures()
	{
		const AssetRegistry& assets = AssetRegistry::GetInstance();
		const auto loadStaticMesh = [&assets](const std::string& key)
		{
			const std::string file = assets.GetModelPath(key);
			const std::shared_ptr<StaticMesh> mesh = ResourceManager::LoadStaticMesh(file, std::filesystem::path(file).parent_path().generic_string());
			Require(mesh != nullptr, "Missing model: " + key);
			return mesh;
		};

		// 同じ画像を別々に展開すると、モデル数に比例してGPUメモリを消費する。
		// 監禁室のモデルは家のモデルと違う書き方のパスで同じ画像を参照するため、キャッシュのキーをそろえられているかも確かめる。
		const std::shared_ptr<Texture> trim = FindDiffuseTexture(*loadStaticMesh("House_Bedroom"), "House_Trim.png");
		Require(trim != nullptr, "House_Bedroom must use House_Trim.png");
		for (const std::string key : {"House_Kitchen", "GEO_GroundCellLamp"})
		{
			Require(FindDiffuseTexture(*loadStaticMesh(key), "House_Trim.png") == trim, "House_Trim.png must be shared: " + key);
		}

		for (const std::string key : {"GEO_Bottle", "GEO_HouseDoor_Standard"})
		{
			const std::shared_ptr<StaticMesh> mesh = loadStaticMesh(key);
			Require(mesh->GetMaterials().size() == 1 && mesh->GetSubsets().size() == 1, "Single draw: " + key);
			const std::shared_ptr<Texture::TextureType> texture = mesh->GetTextures().at(0);
			Require(texture && texture->diffuse, "Missing diffuse texture: " + key);
		}

		const std::string file = assets.GetModelPath("Captive_Mesh");
		const std::shared_ptr<SkeletalMesh> player = ResourceManager::LoadSkeletalMesh(file, std::filesystem::path(file).parent_path().generic_string());
		Require(player && player->GetSubsets().size() == 2, "The player must retain a separate head");
		const std::vector<Subset>& parts = player->GetSubsets();
		Require((parts[0].materialName == "CaptiveHead") != (parts[1].materialName == "CaptiveHead"), "Shadow-only head");
		const std::vector<std::shared_ptr<Texture::TextureType>>& textures = player->GetTextures();
		Require(textures.size() == 2 && textures[0] && textures[1] && textures[0]->diffuse &&
			textures[0]->diffuse == textures[1]->diffuse, "Player parts must share one texture");
	}

	/**
	 * @brief Warden の全身が1枚のアトラスと1回の描画で表示できることを検証する
	 * @param mesh 配布用の Warden を読み込んだスケルタルメッシュ
	 * @details
	 * - 全身の頂点とインデックスが1つのサブセットに収まり、各頂点が参照されることを調べる
	 * - 代替画像への切り替わりも検出できるよう、実際にバインドしたテクスチャの寸法を確認する
	 */
	void TestWardenAtlas(const SkeletalMesh& mesh)
	{
		using Microsoft::WRL::ComPtr;
		Require(mesh.GetMaterials().size() == 1 && mesh.GetSubsets().size() == 1, "Single Warden material and draw");
		const Subset& subset = mesh.GetSubsets().front();
		Require(subset.materialIdx == 0 && subset.vertexBase == 0 && subset.indexBase == 0 &&
			subset.vertexNum == mesh.GetVertices().size() && subset.indexNum == mesh.GetIndices().size(),
			"One subset must cover the whole model");

		// 各部品の頂点番号を補正し忘れると、後半の部品も先頭の頂点を参照してしまう。
		std::vector<bool> referenced(subset.vertexNum);
		for (unsigned int index : mesh.GetIndices())
		{
			Require(index < subset.vertexNum, "Warden index out of range");
			referenced[index] = true;
		}
		for (bool used : referenced)
		{
			Require(used, "Unreferenced Warden vertex after merging subsets");
		}

		const std::vector<std::shared_ptr<Texture::TextureType>>& textures = mesh.GetTextures();
		Require(textures.size() == 1 && textures.front() && textures.front()->diffuse, "Single Warden texture");
		textures.front()->diffuse->SetGPU();
		ComPtr<ID3D11ShaderResourceView> view;
		Renderer::GetDeviceContext()->PSGetShaderResources(0, 1, view.GetAddressOf());
		Require(view != nullptr, "Warden atlas binding");
		ComPtr<ID3D11Resource> resource;
		view->GetResource(resource.GetAddressOf());
		ComPtr<ID3D11Texture2D> atlas;
		Require(SUCCEEDED(resource.As(&atlas)), "Warden atlas must be a 2D texture");
		D3D11_TEXTURE2D_DESC desc{};
		atlas->GetDesc(&desc);
		Require(desc.Width == 2048 && desc.Height == 2048, "Warden atlas dimensions");
	}

	/**
	 * @brief 種類別のキーの解決、クリップの先読み、スケルタルモデルの失敗原因を確かめる
	 * @param projectDir アセットのあるプロジェクトフォルダ
	 * @details
	 * - 実データのクリップを取得し、モデルとクリップに同名キーを持つテスト用フォルダを用意する
	 * - 旧Modelが無視されることと、配置先ごとのキーの解決と先読みを検証する
	 * - Rendererに失敗するキーを設定して原因が区別されることを確認し、実データの一覧へ戻して Warden のアトラスと描画単位を調べる
	 */
	void TestAssetKinds(const std::filesystem::path& projectDir)
	{
		namespace fs = std::filesystem;
		AssetRegistry& assets = AssetRegistry::GetInstance();
		const std::string clip = assets.GetAnimationPath("Warden_DragWalk_v30");
		const std::string dual = assets.GetAnimationPath("Warden_Cross_Roar_v37");
		Require(!clip.empty() && !dual.empty() && assets.GetModelPath("Warden_Cross_Roar_v37").empty(),
			"The combined FBX in Animation must be available only as a clip");

		const std::filesystem::path fixture = projectDir.parent_path() / "x64/AssetRegistryTests/AssetKinds";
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
		const std::filesystem::path animation = fixture / "Animation/AnimationOnly.fbx";
		const std::filesystem::path sharedAnimation = fixture / "Animation/Shared.fbx";
		const std::filesystem::path dualMesh = fixture / "Mesh/Warden_Cross_Roar_v37.fbx";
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
		SkeletalMeshRenderer* renderer = object.AddComponent<SkeletalMeshRenderer>();
		renderer->SetModel("AnimationOnly");
		Require(renderer->GetModelLoadStatus() == SkeletalModelLoadStatus::KeyNotFound, "A clip-only key is missing from the model list");
		renderer->SetModel("Shared");
		Require(renderer->GetModelLoadStatus() == SkeletalModelLoadStatus::ParseFailed, "The malformed model must fail parsing");
		renderer->SetModel("ClipWithoutMesh");
		Require(renderer->GetModelLoadStatus() == SkeletalModelLoadStatus::NoMesh, "A readable FBX with only animation has no mesh");

		ResourceManager::Clear();
		assets.Init(projectDir / "assets");
		renderer->SetModel("Warden_Mesh");
		Require(renderer->GetModelLoadStatus() == SkeletalModelLoadStatus::Loaded && renderer->GetMesh(),
			"A valid model must clear the previous loading error");
		TestWardenAtlas(*renderer->GetMesh());
	}
}

/**
 * @brief アセットの種類別の解決と、モデルを読み込めない場合の原因を検証する
 * @return 成功なら0、失敗なら1
 * @details
 * - D3Dデバイスとアセット一覧を初期化し、各一覧の全ファイルを読み込み、画像の共有と描画単位を確認する
 * - テスト用フォルダで、種類別の読み込みとエラーの区別を確認する
 */
int main()
{
	try
	{
		const std::filesystem::path projectDir = std::filesystem::current_path();
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		TestRegisteredAssets();
		TestSharedTextures();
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
