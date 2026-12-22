#include "Component/NavMesh/NavMeshAgent.h"
#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "Transform.h"
#include "EngineTestSupport.h"
#include "RenderTestSupport.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace DirectX::SimpleMath;
using Microsoft::WRL::ComPtr;

namespace
{
	constexpr int Size = 256;

	// 床の広さ。Recastは床の縁からエージェントの半径だけ削るため、経路の端点（x=±3）より十分広くする。
	constexpr float FloorHalfSize = 5.0f;
	const Vector3 PathStart(-3.0f, 0.0f, 0.0f);
	const Vector3 PathEnd(3.0f, 0.0f, 0.0f);

	/** @brief 読み戻した画像で、経路線が塗ったピクセルを数える */
	struct Image
	{
		UINT width = 0;
		UINT height = 0;
		std::vector<std::uint8_t> rgba;

		/** @brief 黒で消した背景の上に赤で描くため、赤成分が半分を超えたピクセルを経路線が塗ったピクセルとみなす */
		bool IsLit(UINT x, UINT y) const
		{
			return rgba[(static_cast<std::size_t>(y) * width + x) * 4] > 128;
		}

		/** @brief 指定した列で塗られたピクセルの数を返す。画面を横切る経路線の太さを測るのに使う */
		int CountLitInColumn(UINT x) const
		{
			int count = 0;
			for (UINT y = 0; y < height; ++y)
			{
				count += IsLit(x, y) ? 1 : 0;
			}
			return count;
		}
	};

	/** @brief 描画結果をCPUへ読み戻す @param source 読み戻す2Dテクスチャ @return RGBA8の画像 */
	Image ReadBack(ID3D11Texture2D* source)
	{
		D3D11_TEXTURE2D_DESC desc{};
		source->GetDesc(&desc);
		Image image;
		image.width = desc.Width;
		image.height = desc.Height;
		image.rgba.resize(static_cast<std::size_t>(desc.Width) * desc.Height * 4);
		ForEachReadbackRow(source, [&](UINT y, const std::uint8_t* row)
		{
			std::copy_n(row, desc.Width * 4, image.rgba.data() + static_cast<std::size_t>(y) * desc.Width * 4);
		});
		return image;
	}

	/** @brief 原点を中心とした平らな床だけのNavMeshを作る。床の上の2点を結ぶ経路は1本の直線になる */
	void BuildFlatNavigation()
	{
		const std::vector<float> vertices =
		{
			-FloorHalfSize, 0.0f, -FloorHalfSize,
			-FloorHalfSize, 0.0f, FloorHalfSize,
			FloorHalfSize, 0.0f, FloorHalfSize,
			FloorHalfSize, 0.0f, -FloorHalfSize,
		};
		// Recastは上向きの面だけを歩行可能とするため、上から見て法線が+Yになる順に並べる。
		const std::vector<int> indices = { 0, 1, 2, 0, 2, 3 };

		NavigationBuildSetting settings{};
		settings.cellSize = 0.1f;
		settings.cellHeight = 0.1f;
		Require(NavigationSystem::GetInstance().Build(vertices, indices, settings), "Flat navigation must build");
	}

	/** @brief 本番のDebug Passと同じ状態で、エージェントの経路線だけを描いて読み戻す */
	class PathRenderFixture
	{
	public:
		PathRenderFixture()
		{
			mWindow = CreateWindowExW(0, L"STATIC", L"NavMesh path debug test", WS_OVERLAPPEDWINDOW,
				0, 0, Size, Size, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
			Require(mWindow != nullptr, "Hidden window");
			Require(SUCCEEDED(mRenderer.InitWindow(Size, Size, mWindow)), "Window renderer");

			// 床を真上の高さ10から見下ろし、画面の上をワールドの+Zにそろえる。
			// こうするとワールドの+Xが画面の右になり、x軸に沿った経路は画面中央の行を横切る横線になる。
			mView = DirectX::XMMatrixLookAtLH(Vector3(0.0f, 10.0f, 0.0f), Vector3::Zero, Vector3::UnitZ);
			mProjection = DirectX::XMMatrixPerspectiveFovLH(DirectX::XMConvertToRadians(60.0f), 1.0f, 0.1f, 100.0f);
		}

		~PathRenderFixture()
		{
			DestroyWindow(mWindow);
		}

		/**
		 * @brief 黒で消した画面へエージェントの経路線を描いて読み戻す
		 * @param agent 描画するエージェント
		 * @return 描画結果
		 */
		Image DrawPath(NavMeshAgent& agent)
		{
			mRenderer.BeginScenePass();
			mRenderer.SetViewMatrix(&mView);
			mRenderer.SetProjectionMatrix(&mProjection);
			Renderer::SetDepthState(DepthState::ReadOnly);
			Renderer::SetBlendState(BlendState::AlphaBlend);

			ID3D11DeviceContext* context = Renderer::GetDeviceContext();
			ComPtr<ID3D11RenderTargetView> renderTarget;
			ComPtr<ID3D11DepthStencilView> depthStencil;
			context->OMGetRenderTargets(1, renderTarget.GetAddressOf(), depthStencil.GetAddressOf());
			const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
			context->ClearRenderTargetView(renderTarget.Get(), black);
			if (depthStencil)
			{
				context->ClearDepthStencilView(depthStencil.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
			}

			const ComPtr<ID3D11Texture2D> target = GetBoundTarget();
			agent.DrawDebug(&mRenderer);
			return ReadBack(target.Get());
		}

	private:
		HWND mWindow = nullptr;
		Renderer mRenderer;
		Matrix mView;
		Matrix mProjection;
	};

	/**
	 * @brief 測った太さが指定した太さとほぼ同じかを確かめる
	 * @param measured 塗られたピクセルの数
	 * @param lineWidth 指定した太さ（ピクセル）
	 * @param message 失敗時のメッセージ
	 */
	void RequireWidth(int measured, float lineWidth, const std::string& message)
	{
		// 帯の縁がピクセルの中心に重なるかどうかで、ラスタライズの結果は1ピクセルずれることがあるため、前後1ピクセルを許す。
		const int expected = static_cast<int>(lineWidth);
		Require(measured >= expected - 1 && measured <= expected + 1,
			message + " (expected about " + std::to_string(expected) + ", measured " + std::to_string(measured) + ")");
	}

	/** @brief 経路線がInspectorで指定したピクセル幅で描かれ、描画後にジオメトリシェーダーが残らないことを確かめる */
	void TestPathLineWidth(PathRenderFixture& fixture)
	{
		BuildFlatNavigation();

		GameObject* object = GameObject::Instantiate("PathAgent");
		object->GetTransform()->SetLocalPosition(PathStart);
		NavMeshAgent* agent = object->AddComponent<NavMeshAgent>();
		Require(agent->SetDestination(PathEnd), "Agent must find a path across the flat floor");

		// 経路の端点（x=±3）は画面の中央から左右へ約66ピクセルの位置に映るため、その内側の列で太さを測る。
		const UINT columns[] = { Size / 2 - 32, Size / 2, Size / 2 + 32 };

		const Image defaultWidth = fixture.DrawPath(*agent);
		for (const UINT column : columns)
		{
			RequireWidth(defaultWidth.CountLitInColumn(column), 4.0f, "Path line uses the default width at x=" + std::to_string(column));
		}

		// 1ピクセルの線のままだと、太さを変えても塗られるピクセルの数は変わらない。
		agent->LoadComponent({ { "PathLineWidth", 10.0f } });
		const Image wideWidth = fixture.DrawPath(*agent);
		for (const UINT column : columns)
		{
			RequireWidth(wideWidth.CountLitInColumn(column), 10.0f, "Path line follows PathLineWidth at x=" + std::to_string(column));
		}

		// 経路線の後に、Shaderクラスを通さずにシェーダーを設定して三角形を描く処理が続いても描けるよう、外しておく必要がある。
		ComPtr<ID3D11GeometryShader> geometryShader;
		Renderer::GetDeviceContext()->GSGetShader(geometryShader.GetAddressOf(), nullptr, nullptr);
		Require(geometryShader == nullptr, "Geometry shader is unbound after drawing the path");
	}
}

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

		const std::filesystem::path outputDir = projectDir.parent_path() / "x64/NavMeshAgentPathDebugTests";
		OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);
		{
			PathRenderFixture fixture;
			TestPathLineWidth(fixture);
		}

		manager.Uninit();
		std::cout << "PASS: path line width (default 4px, PathLineWidth 10px), geometry shader unbound after drawing\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		// シーンを残したまま静的オブジェクトの破棄へ進むとプロセスが終了しない場合があるため、ここで終える。
		std::_Exit(1);
	}
}
