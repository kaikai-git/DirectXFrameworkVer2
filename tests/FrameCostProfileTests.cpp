// AlphaSceneのPlay中1フレームを、Update・影・シーン描画・ポストプロセスに分けてCPU/GPU時間を計測する一時的な計測用プログラム。
#include "Asset/AssetRegistry.h"
#include "CameraComponent.h"
#include "ComponentFactory.h"
#include "Environment/WindowGlassRenderer.h"
#include "GameObject.h"
#include "Light/LightManager.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "Shadow/ShadowRenderer.h"
#include "SoundDataBase.h"
#include "EngineTestSupport.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <wrl/client.h>
#include "RuntimeTestSupport.h"

using Microsoft::WRL::ComPtr;

#ifdef FORCE_DISCRETE_GPU
// NVIDIAのドライバーはexeがこのシンボルを公開しているとき、内蔵GPUではなく外部GPUでデバイスを作る。
extern "C" __declspec(dllexport) DWORD NvOptimusEnablement = 1;
#endif

namespace
{
	constexpr float FrameSeconds = 1.0f / 60.0f;
	constexpr int WarmupFrames = 20;
	constexpr int MeasuredFrames = 120;

	struct FrameCost
	{
		double update = 0.0;
		double shadowCpu = 0.0;
		double sceneCpu = 0.0;
		double postCpu = 0.0;
		double shadowGpu = 0.0;
		double sceneGpu = 0.0;
		double postGpu = 0.0;
	};

	/**
	 * @brief 経過時間をミリ秒で返す
	 * @param start 計測開始時刻
	 * @return 開始から現在までのミリ秒
	 */
	double ElapsedMs(std::chrono::steady_clock::time_point start)
	{
		return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
	}

	/**
	 * @brief GPUのタイムスタンプが取得できるまで待ち、その値を返す
	 * @param context 描画コンテキスト
	 * @param query 読み出すクエリ
	 * @return 取得した値
	 */
	template <typename T>
	T WaitQuery(ID3D11DeviceContext* context, ID3D11Query* query)
	{
		T value{};
		// 計測専用なので、GPUの完了をCPUで待って各区間の時間を確定させる。
		while (context->GetData(query, &value, sizeof(value), 0) != S_OK)
		{
		}
		return value;
	}

	/**
	 * @brief 本番のRenderPipelineと同じ順序で1フレームを処理し、区間ごとの時間を測る
	 * @param scene 計測するシーン
	 * @param renderer 描画先
	 * @param camera ゲーム用カメラ
	 * @param spotLimit スポット影の上限
	 * @param pointLimit ポイント影の上限
	 * @return 計測した平均時間
	 */
	FrameCost Measure(Scene* scene, Renderer& renderer, CameraComponent* camera, int spotLimit, int pointLimit)
	{
		ID3D11Device* device = Renderer::GetDevice();
		ID3D11DeviceContext* context = Renderer::GetDeviceContext();
		D3D11_QUERY_DESC disjointDesc{ D3D11_QUERY_TIMESTAMP_DISJOINT, 0 };
		D3D11_QUERY_DESC stampDesc{ D3D11_QUERY_TIMESTAMP, 0 };
		ComPtr<ID3D11Query> disjoint;
		ComPtr<ID3D11Query> stamps[4];
		Require(SUCCEEDED(device->CreateQuery(&disjointDesc, disjoint.GetAddressOf())), "Disjoint query");
		for (ComPtr<ID3D11Query>& stamp : stamps)
		{
			Require(SUCCEEDED(device->CreateQuery(&stampDesc, stamp.GetAddressOf())), "Timestamp query");
		}

		FrameCost total{};
		ShadowRenderer* shadows = Renderer::GetShadowRenderer();
		for (int frame = 0; frame < WarmupFrames + MeasuredFrames; ++frame)
		{
			std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
			StepRuntime(scene, FrameSeconds);
			const double update = ElapsedMs(start);

			context->Begin(disjoint.Get());
			context->End(stamps[0].Get());

			start = std::chrono::steady_clock::now();
			ShadowFrameData shadowFrame{};
			const LightConstantBuffer lights = LightManager::GetInstance().BuildLightBuffer(&shadowFrame, spotLimit, pointLimit);
			shadows->BeginFrame(shadowFrame);
			for (int i = 0; i < shadowFrame.spotCount; ++i)
			{
				if (shadows->BeginSpotPass(i, shadowFrame.spots[i]))
				{
					scene->DrawShadow(*shadows);
					shadows->EndPass();
				}
			}
			for (int i = 0; i < shadowFrame.pointCount; ++i)
			{
				for (int face = 0; face < PointShadowFaces; ++face)
				{
					if (shadows->BeginPointFacePass(i, face, shadowFrame.points[i].faces[face]))
					{
						scene->DrawShadow(*shadows);
						shadows->EndPass();
					}
				}
			}
			const double shadowCpu = ElapsedMs(start);
			context->End(stamps[1].Get());

			start = std::chrono::steady_clock::now();
			renderer.BeginScenePass();
			camera->SetCamera(&renderer);
			renderer.SetLightData(lights);
			scene->DrawWorld(&renderer);
			renderer.BeginGlassPass();
			WindowGlassRenderer::DrawAll(&renderer);
			renderer.EndGlassPass();
			renderer.BeginTransparentPass();
			scene->DrawTransparent(&renderer);
			renderer.EndTransparentPass();
			const double sceneCpu = ElapsedMs(start);
			context->End(stamps[2].Get());

			start = std::chrono::steady_clock::now();
			renderer.ApplyPostProcess(true);
			renderer.BeginWorldUIPass();
			scene->DrawWorldUI(&renderer);
			renderer.EndWorldUIPass();
			renderer.BeginUIPass();
			scene->DrawUI(&renderer);
			const double postCpu = ElapsedMs(start);
			context->End(stamps[3].Get());
			context->End(disjoint.Get());

			const D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjointData = WaitQuery<D3D11_QUERY_DATA_TIMESTAMP_DISJOINT>(context, disjoint.Get());
			UINT64 ticks[4]{};
			for (int i = 0; i < 4; ++i)
			{
				ticks[i] = WaitQuery<UINT64>(context, stamps[i].Get());
			}
			// 起動直後のシェーダー作成やキャッシュ読み込みを平均に混ぜないよう、最初の数フレームは捨てる。
			if (frame < WarmupFrames || disjointData.Disjoint)
			{
				continue;
			}
			const double toMs = 1000.0 / static_cast<double>(disjointData.Frequency);
			total.update += update;
			total.shadowCpu += shadowCpu;
			total.sceneCpu += sceneCpu;
			total.postCpu += postCpu;
			total.shadowGpu += (ticks[1] - ticks[0]) * toMs;
			total.sceneGpu += (ticks[2] - ticks[1]) * toMs;
			total.postGpu += (ticks[3] - ticks[2]) * toMs;
		}
		const double count = static_cast<double>(MeasuredFrames);
		total.update /= count;
		total.shadowCpu /= count;
		total.sceneCpu /= count;
		total.postCpu /= count;
		total.shadowGpu /= count;
		total.sceneGpu /= count;
		total.postGpu /= count;
		return total;
	}

	/**
	 * @brief 計測結果を1行で出力する
	 * @param label 計測条件の名前
	 * @param cost 計測結果
	 */
	void Print(const char* label, const FrameCost& cost)
	{
		std::printf("%-22s Update %6.2f | Shadow CPU %6.2f GPU %6.2f | Scene CPU %6.2f GPU %6.2f | Post+UI CPU %6.2f GPU %6.2f (ms)\n",
			label, cost.update, cost.shadowCpu, cost.shadowGpu, cost.sceneCpu, cost.sceneGpu, cost.postCpu, cost.postGpu);
	}
}

/** @brief AlphaSceneのPlay中のフレーム処理時間を、影の有無ごとに区間別で出力する */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");

		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		scene->StartEditor();
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();

		CameraComponent* camera = nullptr;
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			if (object && object->GetComponent<CameraComponent>())
			{
				camera = object->GetComponent<CameraComponent>();
				break;
			}
		}
		Require(camera != nullptr, "AlphaScene must contain a camera");

		// 本番のGameViewと同じ解像度で、表示しないウィンドウへ描画する。
		constexpr UINT Width = 1920;
		constexpr UINT Height = 1080;
		HWND window = CreateWindowExW(0, L"STATIC", L"Frame cost profile", WS_OVERLAPPEDWINDOW, 0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");

		ComPtr<IDXGIDevice> dxgiDevice;
		ComPtr<IDXGIAdapter> adapter;
		DXGI_ADAPTER_DESC adapterDesc{};
		Require(SUCCEEDED(Renderer::GetDevice()->QueryInterface(IID_PPV_ARGS(dxgiDevice.GetAddressOf()))), "DXGI device");
		Require(SUCCEEDED(dxgiDevice->GetAdapter(adapter.GetAddressOf())), "DXGI adapter");
		adapter->GetDesc(&adapterDesc);
		std::wprintf(L"adapter: %ls\n", adapterDesc.Description);
		std::printf("camera: %s, objects: %zu\n", camera->GetOwner()->GetName().c_str(), scene->GetRawCurrentSceneGameObjects().size());
		Print("shadows on (10/10)", Measure(scene, renderer, camera, MaxSpotShadows, MaxPointShadows));
		Print("point shadows off", Measure(scene, renderer, camera, MaxSpotShadows, 0));
		Print("all shadows off", Measure(scene, renderer, camera, 0, 0));
		Print("shadows on again", Measure(scene, renderer, camera, MaxSpotShadows, MaxPointShadows));

		renderer.UninitWindow();
		DestroyWindow(window);
		manager.Uninit();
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
