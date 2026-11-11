#include "ScenePreloader.h"

#include "Asset/AssetRegistry.h"
#include "ResourceManager.h"
#include "Shader.h"

#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <utility>

namespace
{
	// シェーダーにはファイルサイズの基準が無いため、1組のコンパイルを同程度の時間がかかるモデルのサイズに換算する。
	constexpr std::uintmax_t ShaderWeight = 1024 * 1024;

	struct ShaderPaths
	{
		const char* vertexShader;
		const char* pixelShader;
		InputElementType inputElementType;
	};

	// シーンの生成時や開始時に作られるシェーダー。UI用の基本シェーダーはロード画面の生成時にコンパイル済み。
	// 漏れがあっても暗転中のシーン生成でコンパイルされるだけで、画面には影響しない。
	constexpr ShaderPaths PreloadShaders[] =
	{
		{ "Shader/ModelVertexShader.hlsl", "Shader/ModelPixelShader.hlsl", InputElementType::Model },
		{ "Shader/ModelVertexShader.hlsl", "Shader/WindowGlassPixelShader.hlsl", InputElementType::Model },
		{ "Shader/ModelVertexShader.hlsl", "Shader/TelevisionPixelShader.hlsl", InputElementType::Model },
		{ "Shader/VertexShader.hlsl", "Shader/FlamePixelShader.hlsl", InputElementType::Sprite },
		{ "Shader/VertexShader.hlsl", "Shader/DebugLinePixelShader.hlsl", InputElementType::Model },
		{ "Shader/UI/UIVertexShader.hlsl", "Shader/UI/UIRadialFillPixelShader.hlsl", InputElementType::Sprite },
	};

	// モデルを読み込むComponentと、保存データでモデルを指すキーの対応。
	struct ModelReference
	{
		const char* componentType;
		const char* jsonKey;
		bool isSkeletal;
	};

	constexpr ModelReference ModelReferences[] =
	{
		{ "MeshRenderer", "ModelPass", false },
		{ "SkeletalMeshRenderer", "ModelPass", true },
		{ "CurtainRenderer", "ModelKey", false },
	};
}

ScenePreloader::~ScenePreloader()
{
	Cancel();
}

void ScenePreloader::Begin(const std::string& sceneJsonPath)
{
	Cancel();

	mProgress = 0.0f;
	mIsFinished = false;
	mWorker = std::jthread(
		[this, sceneJsonPath](std::stop_token stopToken)
		{
			Run(stopToken, sceneJsonPath);
		});
}

void ScenePreloader::Cancel()
{
	if (mWorker.joinable())
	{
		mWorker.request_stop();
		mWorker.join();
	}
}

void ScenePreloader::Run(const std::stop_token& stopToken, const std::string& sceneJsonPath)
{
	const auto startTime = std::chrono::steady_clock::now();

	// 例外がスレッドの外へ出るとプロセスごと終了する。先読みは時間短縮が目的で、同じファイルは
	// シーン生成時にメインスレッドでも読むため、読み込みの不具合はそこで従来と同じエラーになる。ここでは記録だけする。
	try
	{
		std::ifstream file(sceneJsonPath);
		if (file.is_open())
		{
			nlohmann::json sceneJson;
			file >> sceneJson;
			LoadAssets(stopToken, sceneJson);
		}
	}
	catch (const std::exception& error)
	{
		std::cerr << "ScenePreloader: preload failed: " << sceneJsonPath << " " << error.what() << std::endl;
	}

	const std::chrono::duration<float, std::milli> elapsed = std::chrono::steady_clock::now() - startTime;
	std::cout << "ScenePreloader: " << sceneJsonPath << " preload " << elapsed.count() << "ms" << std::endl;

	mProgress = 1.0f;
	mIsFinished = true;
}

void ScenePreloader::LoadAssets(const std::stop_token& stopToken, const nlohmann::json& sceneJson)
{
	const std::vector<PreloadModel> models = CollectModels(sceneJson);

	std::uintmax_t totalWeight = std::size(PreloadShaders) * ShaderWeight;
	for (const PreloadModel& model : models)
	{
		totalWeight += model.weight;
	}

	std::uintmax_t loadedWeight = 0;
	const auto reportLoaded = [&](std::uintmax_t weight)
	{
		loadedWeight += weight;
		// 完了前に100%と表示しないよう、1.0はRunの最後でだけ設定する。
		mProgress = 0.99f * static_cast<float>(loadedWeight) / static_cast<float>(totalWeight);
	};

	for (const ShaderPaths& paths : PreloadShaders)
	{
		if (stopToken.stop_requested())
		{
			return;
		}
		// コンパイル結果はキャッシュが保持するので、この一時オブジェクトは破棄してよい。
		// 失敗した組み合わせはキャッシュされず、使う側のCreateで改めて失敗として扱われる。
		Shader shader;
		static_cast<void>(shader.Create(paths.vertexShader, paths.pixelShader, paths.inputElementType));
		reportLoaded(ShaderWeight);
	}

	for (const PreloadModel& model : models)
	{
		// 読み込み中のファイルは止められないので、次のファイルへ進む前に中断を確認する。
		if (stopToken.stop_requested())
		{
			return;
		}

		// シーン生成時に同じキャッシュを使うよう、各Rendererと同じくモデルの隣をテクスチャの検索先にする。
		const std::string textureDirectory = std::filesystem::path(model.path).parent_path().generic_string();
		if (model.isSkeletal)
		{
			ResourceManager::LoadSkeletalMesh(model.path, textureDirectory);
		}
		else
		{
			ResourceManager::LoadStaticMesh(model.path, textureDirectory);
		}
		reportLoaded(model.weight);
	}
}

std::vector<PreloadModel> ScenePreloader::CollectModels(const nlohmann::json& sceneJson)
{
	std::vector<PreloadModel> models;
	const auto objects = sceneJson.find("Objects");
	if (objects == sceneJson.end() || !objects->is_array())
	{
		return models;
	}

	std::set<std::pair<bool, std::string>> visited;
	for (const nlohmann::json& object : *objects)
	{
		const auto components = object.find("Components");
		if (components == object.end() || !components->is_array())
		{
			continue;
		}

		for (const nlohmann::json& component : *components)
		{
			if (!component.is_object())
			{
				continue;
			}

			const std::string type = component.value("Type", "");
			for (const ModelReference& reference : ModelReferences)
			{
				const auto key = component.find(reference.jsonKey);
				if (type != reference.componentType || key == component.end() || !key->is_string())
				{
					continue;
				}

				std::string path = AssetRegistry::GetInstance().GetModelPath(key->get<std::string>());
				if (path.empty() || !visited.emplace(reference.isSkeletal, path).second)
				{
					continue;
				}

				std::error_code errorCode;
				const std::uintmax_t fileSize = std::filesystem::file_size(path, errorCode);
				models.push_back({ std::move(path), reference.isSkeletal, errorCode ? 0 : fileSize });
			}
		}
	}
	return models;
}
