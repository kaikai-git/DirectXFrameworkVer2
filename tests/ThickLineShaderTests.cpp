#include "IndexBuffer.h"
#include "Renderer.h"
#include "Shader.h"
#include "ThickLineShader.h"
#include "VertexBuffer.h"
#include "VertexTypes.h"
#include "RenderTestSupport.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace DirectX::SimpleMath;
using Microsoft::WRL::ComPtr;

namespace
{
	constexpr int Size = 256;

	/** @brief 読み戻した画像で、線が塗られたピクセルを数えるための白黒の判定を持つ */
	struct Image
	{
		UINT width = 0;
		UINT height = 0;
		std::vector<std::uint8_t> rgba;

		/** @brief 黒で消した背景の上に白で描くため、赤成分が半分を超えたピクセルを線が塗ったピクセルとみなす */
		bool IsLit(UINT x, UINT y) const
		{
			return rgba[(static_cast<std::size_t>(y) * width + x) * 4] > 128;
		}

		/** @brief 指定した列で塗られたピクセルの数を返す。横向きの線の太さを測るのに使う */
		int CountLitInColumn(UINT x) const
		{
			int count = 0;
			for (UINT y = 0; y < height; ++y)
			{
				count += IsLit(x, y) ? 1 : 0;
			}
			return count;
		}

		/** @brief 指定した行で塗られたピクセルの数を返す。縦向きの線の太さを測るのに使う */
		int CountLitInRow(UINT y) const
		{
			int count = 0;
			for (UINT x = 0; x < width; ++x)
			{
				count += IsLit(x, y) ? 1 : 0;
			}
			return count;
		}

		/** @brief 指定した範囲の列に、塗られたピクセルが1つでもあるかを返す */
		bool HasLitInColumns(UINT beginX, UINT endX) const
		{
			for (UINT y = 0; y < height; ++y)
			{
				for (UINT x = beginX; x < endX; ++x)
				{
					if (IsLit(x, y))
					{
						return true;
					}
				}
			}
			return false;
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

	/**
	 * @brief 白い頂点を作る
	 * @param position ワールド座標
	 * @return デバッグ線と同じ形式の頂点
	 */
	Vertex3D MakeVertex(const Vector3& position)
	{
		Vertex3D vertex{};
		vertex.position = position;
		vertex.normal = Vector3::Up;
		vertex.color = Color(1.0f, 1.0f, 1.0f, 1.0f);
		return vertex;
	}

	/** @brief 本番のデバッグ描画と同じ状態で、太線や三角形を描いてピクセルを読み戻す */
	class LineRenderFixture
	{
	public:
		LineRenderFixture()
		{
			mWindow = CreateWindowExW(0, L"STATIC", L"Thick line test", WS_OVERLAPPEDWINDOW,
				0, 0, Size, Size, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
			Require(mWindow != nullptr, "Hidden window");
			Require(SUCCEEDED(mRenderer.InitWindow(Size, Size, mWindow)), "Window renderer");
			Require(SUCCEEDED(mThickLine.Create()), "Thick line shader");
			Require(SUCCEEDED(mPlainShader.Create("Shader/VertexShader.hlsl", "Shader/DebugLinePixelShader.hlsl", InputElementType::Model)), "Plain debug shader");

			// 原点を真正面の距離10から見る。画面中央の行・列の境目が、ワールドのy=0・x=0に対応する。
			mView = DirectX::XMMatrixLookAtLH(Vector3(0, 0, -10), Vector3::Zero, Vector3::UnitY);
			mProjection = DirectX::XMMatrixPerspectiveFovLH(DirectX::XMConvertToRadians(60.0f), 1.0f, 0.1f, 100.0f);
		}

		~LineRenderFixture()
		{
			DestroyWindow(mWindow);
		}

		/**
		 * @brief 黒で消した画面へ、太線を描いて読み戻す
		 * @param points 2つずつ組にした線の端点（ワールド座標）
		 * @param lineWidth 線の太さ（ピクセル）
		 * @return 描画結果
		 */
		Image DrawThickLines(const std::vector<Vector3>& points, float lineWidth)
		{
			const ComPtr<ID3D11Texture2D> target = BeginDebugPass();
			if (!points.empty())
			{
				UploadVertices(points);
				Renderer::GetDeviceContext()->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
				Require(mThickLine.SetGPU(lineWidth), "Thick line shader binds with a viewport");
				Renderer::GetDeviceContext()->DrawIndexed(static_cast<UINT>(points.size()), 0, 0);
				ThickLineShader::Unbind();
			}
			return ReadBack(target.Get());
		}

		/**
		 * @brief 太線用のシェーダーを設定した後に、通常のシェーダーで三角形を描いて読み戻す
		 * @param unbindFirst trueならThickLineShader::Unbindで外してから描く。falseならShader::SetGPUだけに任せる
		 * @return 描画結果
		 */
		Image DrawTriangleAfterThickLine(bool unbindFirst)
		{
			const ComPtr<ID3D11Texture2D> target = BeginDebugPass();
			// カメラから見て時計回りに並べ、裏面カリングで消えない向きにする。
			UploadVertices({ Vector3(-2, -2, 0), Vector3(0, 2, 0), Vector3(2, -2, 0) });
			Require(mThickLine.SetGPU(4.0f), "Thick line shader binds before the triangle");
			if (unbindFirst)
			{
				ThickLineShader::Unbind();
			}
			mPlainShader.SetGPU();
			Renderer::GetDeviceContext()->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
			Renderer::GetDeviceContext()->DrawIndexed(3, 0, 0);
			return ReadBack(target.Get());
		}

		ThickLineShader& GetThickLine() { return mThickLine; }

		/** @brief 本番のDebug Passと同じ深度・合成の状態にし、描画先を黒、深度を最も奥で消す @return 描画先 */
		ComPtr<ID3D11Texture2D> BeginDebugPass()
		{
			mRenderer.BeginScenePass();
			mRenderer.SetViewMatrix(&mView);
			mRenderer.SetProjectionMatrix(&mProjection);
			Matrix identity = Matrix::Identity;
			mRenderer.SetWorldMatrix(&identity);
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
			return GetBoundTarget();
		}

	private:
		HWND mWindow = nullptr;
		Renderer mRenderer;
		ThickLineShader mThickLine;
		Shader mPlainShader;
		Matrix mView;
		Matrix mProjection;
		VertexBuffer<Vertex3D> mVertexBuffer;
		IndexBuffer mIndexBuffer;

		/** @brief 点を順番どおりに結ぶ頂点とインデックスを作ってGPUへ送る @param points ワールド座標の点 */
		void UploadVertices(const std::vector<Vector3>& points)
		{
			std::vector<Vertex3D> vertices;
			std::vector<unsigned int> indices;
			for (const Vector3& point : points)
			{
				indices.push_back(static_cast<unsigned int>(vertices.size()));
				vertices.push_back(MakeVertex(point));
			}
			mVertexBuffer.Create(vertices);
			mIndexBuffer.Create(indices);
			mVertexBuffer.SetGPU();
			mIndexBuffer.SetGPU();
		}
	};

	/**
	 * @brief 測った太さが指定した太さとほぼ同じかを確かめる
	 * @param measured 塗られたピクセルの数
	 * @param lineWidth 指定した太さ（ピクセル）
	 * @param message 失敗時のメッセージ
	 */
	void RequireWidth(int measured, float lineWidth, const std::string& message)
	{
		// クアッドの縁がピクセルの中心に重なるかどうかで、ラスタライズの結果は1ピクセルずれることがあるため、前後1ピクセルを許す。
		const int expected = static_cast<int>(lineWidth);
		Require(measured >= expected - 1 && measured <= expected + 1,
			message + " (expected about " + std::to_string(expected) + ", measured " + std::to_string(measured) + ")");
	}

	/** @brief 指定したピクセル幅で描かれ、向き・距離によらず同じ太さになることを確かめる */
	void TestWidth(LineRenderFixture& fixture)
	{
		const std::vector<Vector3> horizontal = { Vector3(-2, 0, 0), Vector3(2, 0, 0) };

		RequireWidth(fixture.DrawThickLines(horizontal, 1.0f).CountLitInColumn(Size / 2), 1.0f, "1px line stays thin");
		RequireWidth(fixture.DrawThickLines(horizontal, 6.0f).CountLitInColumn(Size / 2), 6.0f, "Horizontal line gets the requested width");
		RequireWidth(fixture.DrawThickLines(horizontal, 12.0f).CountLitInColumn(Size / 2), 12.0f, "Wider setting draws a wider line");

		// 端点の順番を逆にしてもクアッドの頂点の並びが画面上で時計回りのままになり、裏面カリングで消えない。
		const std::vector<Vector3> reversed = { Vector3(2, 0, 0), Vector3(-2, 0, 0) };
		RequireWidth(fixture.DrawThickLines(reversed, 6.0f).CountLitInColumn(Size / 2), 6.0f, "Reversed line is not culled");

		const std::vector<Vector3> vertical = { Vector3(0, -2, 0), Vector3(0, 2, 0) };
		RequireWidth(fixture.DrawThickLines(vertical, 6.0f).CountLitInRow(Size / 2), 6.0f, "Vertical line gets the requested width");

		// ワールドの太さではなくピクセルの太さなので、カメラから遠ざけても細くならない。
		const std::vector<Vector3> farHorizontal = { Vector3(-20, 0, 40), Vector3(20, 0, 40) };
		RequireWidth(fixture.DrawThickLines(farHorizontal, 6.0f).CountLitInColumn(Size / 2), 6.0f, "Far line keeps the same pixel width");

		// 太さ0や不正な値は、1ピクセルの線として描く。
		RequireWidth(fixture.DrawThickLines(horizontal, 0.0f).CountLitInColumn(Size / 2), 1.0f, "Zero width falls back to 1px");
	}

	/** @brief カメラの後ろへはみ出した線を、ニアクリップ面で切ってから広げ、見えている部分を正しい太さで描くことを確かめる */
	void TestNearPlaneClip(LineRenderFixture& fixture)
	{
		// y=0の平面上を、カメラ（z=-10）の後ろから奥へ斜めに伸びる線。y=0なので画面では中央の行に沿った横線になる。
		// 見えている部分は画面の左端から、奥の端点が映るx=161付近までで、それより右には何も映らない。
		// 切らずに広げると、後ろの端点はwが負のため画面の右外へ裏返って映り、そこから求めたクアッドの向きと幅が狂う。
		const Image crossing = fixture.DrawThickLines({ Vector3(-3, 0, -15), Vector3(3, 0, 10) }, 6.0f);
		for (const UINT column : { 16u, 64u, 128u })
		{
			RequireWidth(crossing.CountLitInColumn(column), 6.0f, "Line crossing the near plane keeps its width at x=" + std::to_string(column));
		}
		Require(!crossing.HasLitInColumns(176, Size), "Nothing is drawn beyond the far end of a line crossing the near plane");

		const Image behind = fixture.DrawThickLines({ Vector3(-2, 0, -15), Vector3(2, 0, -15) }, 6.0f);
		Require(!behind.HasLitInColumns(0, Size), "Line fully behind the camera is not drawn");
	}

	/** @brief 太線の後に通常のシェーダーで三角形を描いても、ジオメトリシェーダーが残らないことを確かめる */
	void TestGeometryShaderReset(LineRenderFixture& fixture)
	{
		Require(fixture.DrawTriangleAfterThickLine(true).IsLit(Size / 2, Size / 2), "Triangle draws after Unbind");
		// Shaderクラスを通す描画は、Unbindを忘れてもShader::SetGPUがジオメトリシェーダーを外す。
		Require(fixture.DrawTriangleAfterThickLine(false).IsLit(Size / 2, Size / 2), "Shader::SetGPU clears the geometry shader");
	}

	/** @brief ビューポートが無いときは換算できないため、描画できない状態として扱うことを確かめる */
	void TestMissingViewport(LineRenderFixture& fixture)
	{
		fixture.BeginDebugPass();
		Renderer::GetDeviceContext()->RSSetViewports(0, nullptr);
		Require(!fixture.GetThickLine().SetGPU(4.0f), "SetGPU fails without a viewport");
		ThickLineShader::Unbind();
	}
}

int main()
{
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		{
			LineRenderFixture fixture;
			TestWidth(fixture);
			TestNearPlaneClip(fixture);
			TestGeometryShaderReset(fixture);
			TestMissingViewport(fixture);
		}
		std::cout << "PASS: pixel width (1/6/12px, reversed, vertical, far, zero), near plane clip, geometry shader reset, missing viewport\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
