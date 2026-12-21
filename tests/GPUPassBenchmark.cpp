#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "ResourceManager.h"
#include "ScreenEffectState.h"
#include <algorithm>
#include "Transform.h"
#include "Scene.h"
#include "RenderTestSupport.h"
#include <array>
#include <chrono>
#include <filesystem>
#include <iostream>

/** @brief AlphaScene の描画条件と Direct3D 11 のパス別計測処理をまとめる */
namespace
{
	using namespace DirectX::SimpleMath;
	using Query = Microsoft::WRL::ComPtr<ID3D11Query>;
	using Clock = std::chrono::steady_clock;
	constexpr int Frames = 12;
	constexpr int Rounds = 12;
	constexpr int Boundaries = 9;
	using Stamps = std::array<Query, Boundaries>;

	/** @brief カメラによるガラスの画面占有率の違いを比較するため、視点と注視点を保持する */
	struct CameraSample
	{
		const char* name;
		Vector3 eye;
		Vector3 target;
	};

	/** @brief 各パスの負荷を切り分けるため、計測時だけ変更する描画条件を保持する */
	struct Variant
	{
		const char* name;
		bool maps = true;
		bool sampleShadows = true;
		bool directLights = true;
		bool glass = true;
		bool effects = true;
		int pointLimit = MaxPointShadows;
	};

	constexpr Variant Variants[] = {
		{"full"},
		{.name = "noSampling", .sampleShadows = false},
		{.name = "noShadows", .maps = false, .sampleShadows = false},
		{.name = "ambient", .maps = false, .sampleShadows = false, .directLights = false},
		{.name = "noGlass", .glass = false},
		{.name = "noEffects", .effects = false},
		{.name = "twoPoints", .pointLimit = 2}
	};

	/**
	 * @brief GPU時刻か計測区間の有効性を取得するクエリを作る
	 * @param type 取得する情報の種類
	 * @return 作成したクエリ
	 */
	Query CreateQuery(D3D11_QUERY type)
	{
		D3D11_QUERY_DESC desc{ type, 0 };
		Query query;
		Require(SUCCEEDED(Renderer::GetDevice()->CreateQuery(&desc, query.GetAddressOf())), "CreateQuery");
		return query;
	}

	/**
	 * @brief GPUが計測区間を通過するまで待ち、結果を返す
	 * @param query 発行済みのクエリ
	 * @return GPU時刻または周波数と有効性
	 * @details
	 * - GPUが処理中ならスレッドを譲り、長時間応答しなければ中止する
	 * - 取得に失敗した値を集計に含めないよう結果を検証する
	 */
	template<class T>
	T Read(const Query& query)
	{
		T result{};
		const Clock::time_point deadline = Clock::now() + std::chrono::seconds(10);
		HRESULT status;
		// S_FALSE は失敗ではなく、GPUがまだクエリまで進んでいないことを示す。
		while ((status = Renderer::GetDeviceContext()->GetData(query.Get(), &result, sizeof(result), 0)) == S_FALSE)
		{
			Require(Clock::now() < deadline, "GPU timeout");
			SwitchToThread();
		}
		Require(status == S_OK, "GetData");
		return result;
	}

	/**
	 * @brief ゲームの更新を止めたまま本体と同じ順序で描画し、各パスの境界にGPU時刻を記録する
	 * @param scene 計測するシーン
	 * @param renderer 計測用ウィンドウのレンダラー
	 * @param camera 固定した視点と注視点
	 * @param mode 変更する描画条件
	 * @param stamps 各パスの境界を記録するクエリ
	 * @return 影の生成に使ったライトの個数と設定
	 * @details
	 * - ライトと影の割り当てを作り、スポットとポイントの影を個別に描画する
	 * - 不透明物、窓ガラス、半透明物を順に描画する
	 * - ポストプロセスとUIを描画し、最後の時刻を記録する
	 */
	ShadowFrameData DrawFrame(Scene& scene, Renderer& renderer, const CameraSample& camera,
		const Variant& mode, const Stamps& stamps)
	{
		ID3D11DeviceContext* ctx = Renderer::GetDeviceContext();
		ShadowRenderer& shadows = *Renderer::GetShadowRenderer();
		ShadowFrameData frame{};
		// 影を無効にした場合はライト側の影番号も外し、他の条件で生成した影を参照させない。
		LightConstantBuffer lights = LightManager::GetInstance().BuildLightBuffer(&frame,
			mode.maps ? shadows.GetSpotLimit() : 0, mode.maps ? (std::min)(shadows.GetPointLimit(), mode.pointLimit) : 0);
		if (!mode.sampleShadows)
		{
			for (LightData& light : lights.lights) light.shadowIndex = -1;
		}
		if (!mode.directLights) lights.lightCount = 0;

		// 全条件で同じ画角とクリップ範囲を使い、カメラの違いだけを比較する。
		Matrix view = DirectX::XMMatrixLookAtLH(camera.eye, camera.target, Vector3::UnitY);
		Matrix projection = DirectX::XMMatrixPerspectiveFovLH(1.18f, 1920.f / 1080.f, 0.1f, 1000.f);
		ctx->End(stamps[0].Get());
		shadows.BeginFrame(frame);
		for (int i = 0; i < frame.spotCount; ++i)
		{
			Require(shadows.BeginSpotPass(i, frame.spots[i]), "Spot pass");
			scene.DrawShadow(shadows);
			shadows.EndPass();
		}
		ctx->End(stamps[1].Get());
		// ポイントライトは全方向の影が必要なため、キューブの6面をまとめて計測する。
		for (int i = 0; i < frame.pointCount; ++i)
		{
			for (int face = 0; face < PointShadowFaces; ++face)
			{
				Require(shadows.BeginPointFacePass(i, face, frame.points[i].faces[face]), "Point pass");
				scene.DrawShadow(shadows);
				shadows.EndPass();
			}
		}
		ctx->End(stamps[2].Get());
		renderer.BeginScenePass();
		renderer.SetViewMatrix(&view);
		renderer.SetProjectionMatrix(&projection);
		renderer.SetLightData(lights);
		scene.DrawWorld(&renderer);
		ctx->End(stamps[3].Get());
		if (mode.glass)
		{
			renderer.BeginGlassPass();
			WindowGlassRenderer::DrawAll(&renderer);
			renderer.EndGlassPass();
		}
		ctx->End(stamps[4].Get());
		renderer.BeginTransparentPass();
		scene.DrawTransparent(&renderer);
		renderer.EndTransparentPass();
		ctx->End(stamps[5].Get());
		// 効果を切ってもバックバッファへの転送は残す。
		renderer.ApplyPostProcess(mode.effects);
		ctx->End(stamps[6].Get());
		renderer.BeginWorldUIPass();
		scene.DrawWorldUI(&renderer);
		renderer.EndWorldUIPass();
		ctx->End(stamps[7].Get());
		renderer.BeginUIPass();
		scene.DrawUI(&renderer);
		ctx->End(stamps[8].Get());
		return frame;
	}

	/**
	 * @brief カメラと描画条件を入れ替えて複数回計測し、各組のフレーム平均を出力する
	 * @param scene 初期化済みのシーン
	 * @param renderer 計測用のレンダラー
	 * @details
	 * - 全フレームのクエリを先に確保し、各条件の初回描画を集計から除外する
	 * - 描画条件の順を変えながら複数フレームを続けて送信する
	 * - GPU時刻の有効性を確認し、各パスの差分をミリ秒に換算する
	 */
	void Measure(Scene& scene, Renderer& renderer)
	{
		const CameraSample cameras[] = {
			{"kitchen", {87, 12, 110}, {87, 8, 140}},
			{"hall", {83.6f, 13.6f, 119}, {83.6f, 8, 90.5f}},
			{"bedroom", {-10, 13.6f, 97.8f}, {-34.2f, 12, 97.8f}}
		};
		std::array<Stamps, Frames> queries;
		for (Stamps& frame : queries)
			for (Query& stamp : frame) stamp = CreateQuery(D3D11_QUERY_TIMESTAMP);
		const Query disjoint = CreateQuery(D3D11_QUERY_TIMESTAMP_DISJOINT);
		const float blur = ScreenEffectState::GetVisionBlurStrength();
		std::cout << "VisionBlur " << blur << std::endl;
		ID3D11DeviceContext* ctx = Renderer::GetDeviceContext();
		// 条件の切り替え直後に発生する初期化と、前の組の処理待ちを時間から外す。
		for (int round = 0; round <= Rounds; ++round)
		{
			for (const CameraSample& camera : cameras)
			{
				for (size_t i = 0; i < std::size(Variants); ++i)
				{
					const Variant& mode = Variants[(i + round) % std::size(Variants)];
					const ShadowFrameData frame = DrawFrame(scene, renderer, camera, mode, queries.front());
					ctx->Flush();
					Read<UINT64>(queries.front().back());
					ctx->Begin(disjoint.Get());
					const Clock::time_point start = Clock::now();
					// 各パスで同期すると待ち時間が混ざるので、全フレームを送信してから結果を読む。
					for (const Stamps& stamps : queries) DrawFrame(scene, renderer, camera, mode, stamps);
					ctx->End(disjoint.Get());
					ctx->Flush();
					const D3D11_QUERY_DATA_TIMESTAMP_DISJOINT info = Read<D3D11_QUERY_DATA_TIMESTAMP_DISJOINT>(disjoint);
					const double wall = std::chrono::duration<double, std::milli>(Clock::now() - start).count() / Frames;
					Require(!info.Disjoint && info.Frequency > 0, "Invalid GPU clock");
					std::array<double, Boundaries - 1> times{};
					for (const Stamps& stamps : queries)
					{
						UINT64 previous = Read<UINT64>(stamps.front());
						for (int k = 1; k < Boundaries; ++k)
						{
							const UINT64 tick = Read<UINT64>(stamps[k]);
							Require(tick >= previous, "Non-monotonic timestamp");
							// 同じ区間の周波数を使い、フレーム平均のミリ秒に変換する。
							times[k - 1] += (tick - previous) * 1000.0 / info.Frequency / Frames;
							previous = tick;
						}
					}
					// 最初の一巡は全条件をウォームアップする。
					if (round == 0) continue;
					const ShadowRenderer& shadows = *Renderer::GetShadowRenderer();
					std::cout << "GPU," << round << ',' << camera.name << ',' << mode.name << ','
						<< frame.renderLightCount << ',' << frame.spotCount << ',' << frame.pointCount
						<< ',' << shadows.GetPassCount() << ',' << shadows.GetDrawCount() << ',' << wall;
					for (double ms : times) std::cout << ',' << ms;
					std::cout << ',' << blur << std::endl;
				}
			}
		}
	}
}

/**
 * @brief Release版のシーンと描画デバイスを使ってGPU負荷を計測する
 * @return 計測に成功すれば0
 * @details
 * - デバイスとアセットを初期化し、AlphaSceneを読み込む
 * - 非表示の描画先を作り、敵の位置とポーズを固定し、起床演出の視界ぼかしの有無を比較する
 * - シーンと描画先を解放する
 */
int main()
{
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D");
		AssetRegistry::GetInstance().Init(std::filesystem::current_path() / "assets");
		ComponentFactory::RegisterComponents();
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene");
		HWND window = CreateWindowExW(0, L"STATIC", L"GPU", WS_OVERLAPPEDWINDOW, 0, 0, 1920, 1080,
			nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Renderer renderer;
		Require(window && SUCCEEDED(renderer.InitWindow(1920, 1080, window)), "Renderer");
		GameObject* enemy = scene->FindGameObject("Enemy");
		Require(enemy != nullptr, "Enemy");
		enemy->GetTransform()->SetLocalPosition(87, -10, 140);
		enemy->GetTransform()->SetLocalRotation(0, 0, 0);
		scene->UpdateEditor(0);
		Measure(*scene, renderer);
		// ReleaseではPlay開始時に起床演出が始まる。カメラやライトを動かさず、ぼかしだけを解除して比較する。
		if (ScreenEffectState::GetVisionBlurStrength() > 0.0f)
		{
			ScreenEffectState::ClearVisionBlur();
			Measure(*scene, renderer);
		}
		manager.Uninit();
		renderer.UninitWindow();
		DestroyWindow(window);
		ResourceManager::Clear();
		Renderer::UninitDevice();
		CoUninitialize();
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << std::endl;
		return 1;
	}
}
