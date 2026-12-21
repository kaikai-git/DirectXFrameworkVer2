#include "SceneBuilder.h"

#include "Scene.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>

namespace
{
	// このスレッドがワーカーとしてGameObjectを生成している最中か。
	// thread_localなので、ワーカーが立てても同時に動くメインスレッドからは常にfalseに見える。
	thread_local bool isBuildingOnThisThread = false;

	/** @brief 生成している間だけ、このスレッドを生成中として扱う。例外で抜けても必ず元に戻す */
	class BuildingThreadScope
	{
	public:
		BuildingThreadScope() { isBuildingOnThisThread = true; }
		~BuildingThreadScope() { isBuildingOnThisThread = false; }
		BuildingThreadScope(const BuildingThreadScope&) = delete;
		BuildingThreadScope& operator=(const BuildingThreadScope&) = delete;
	};
}

SceneBuilder::~SceneBuilder()
{
	Cancel();
}

void SceneBuilder::Begin(std::unique_ptr<Scene> scene)
{
	Cancel();

	mProgress = 0.0f;
	mIsFinished = false;
	mScene = std::move(scene);
	mWorker = std::jthread(
		[this](std::stop_token stopToken)
		{
			Run(stopToken);
		});
}

void SceneBuilder::Cancel()
{
	if (mWorker.joinable())
	{
		mWorker.request_stop();
		mWorker.join();
	}
	// joinの後なのでワーカーはもう触らない。作りかけのGameObjectのデストラクタも、呼び出したメインスレッドで動く。
	mScene.reset();
	mError = nullptr;
}

std::unique_ptr<Scene> SceneBuilder::TakeBuiltScene()
{
	if (!IsFinished())
	{
		return nullptr;
	}
	// 完了済みのスレッドを片付ける。ワーカーはmIsFinishedを立てた後に何もしないので、すぐに戻る。
	if (mWorker.joinable())
	{
		mWorker.join();
	}

	if (mError)
	{
		// 作りかけのシーンは使えないので、投げ直す前に破棄する。
		const std::exception_ptr error = std::exchange(mError, nullptr);
		mScene.reset();
		std::rethrow_exception(error);
	}
	return std::move(mScene);
}

bool SceneBuilder::IsBuildingOnThisThread()
{
	return isBuildingOnThisThread;
}

void SceneBuilder::Run(const std::stop_token& stopToken)
{
	const std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
	const std::string sceneJsonPath = mScene ? mScene->GetSceneJsonPath() : std::string{};

	// 例外がスレッドの外へ出るとプロセスごと終了するため、ここで受け止める。
	// 同期で読み込む場合と同じく呼び出し側でエラーとして扱えるよう、TakeBuiltSceneでメインスレッドから投げ直す。
	try
	{
		nlohmann::json sceneJson;
		std::ifstream file(sceneJsonPath);
		// ファイルが無い場合はScene::LoadSceneFromFileと同じく、空のシーンとして扱う。
		if (file.is_open())
		{
			file >> sceneJson;
		}
		if (mScene)
		{
			Build(stopToken, sceneJson);
		}
	}
	catch (const std::exception& error)
	{
		std::cerr << "SceneBuilder: build failed: " << sceneJsonPath << " " << error.what() << std::endl;
		mError = std::current_exception();
	}
	catch (...)
	{
		mError = std::current_exception();
	}

	const std::chrono::duration<float, std::milli> elapsed = std::chrono::steady_clock::now() - startTime;
	std::cout << "SceneBuilder: " << sceneJsonPath << " built in " << elapsed.count() << "ms" << std::endl;

	mProgress = 1.0f;
	// mSceneとmErrorの書き込みを終えてから立てる。メインスレッドはこれを見てから受け取りに来る。
	mIsFinished = true;
}

void SceneBuilder::Build(const std::stop_token& stopToken, const nlohmann::json& sceneJson)
{
	// シェーダーはビルド時にコンパイル済みで、StartRuntimeや最初の描画で作っても止まらないため、ここでは先に作らない。
	const auto objects = sceneJson.find("Objects");
	const size_t objectCount = (objects != sceneJson.end() && objects->is_array()) ? objects->size() : 0;

	// 生成中のComponentがメインスレッド専用の処理を避けられるよう、このスレッドを生成中として扱う。
	const BuildingThreadScope buildingScope;
	mScene->LoadSceneFromJson(sceneJson, [&](size_t objectIndex)
		{
			// 呼ばれた時点で、objectIndex個のオブジェクトの生成が終わっている。
			// 最後のオブジェクトの完了はここでは報告されないので、1.0になるのはRunの最後で完了を設定したときだけになる。
			mProgress = static_cast<float>(objectIndex) / static_cast<float>(objectCount);
			// 生成中の1オブジェクトは止められないので、次のオブジェクトへ進む前に中断を確認する。
			return !stopToken.stop_requested();
		});
}
