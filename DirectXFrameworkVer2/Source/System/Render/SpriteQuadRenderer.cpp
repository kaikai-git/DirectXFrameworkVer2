#include "SpriteQuadRenderer.h"

#include "IndexBuffer.h"
#include "Renderer.h"
#include "Shader.h"
#include "Texture.h"
#include "VertexBuffer.h"
#include "VertexTypes.h"
#include <vector>

using DirectX::SimpleMath::Color;
using DirectX::SimpleMath::Matrix;
using DirectX::SimpleMath::Vector2;
using DirectX::SimpleMath::Vector3;

namespace
{
	/**
	 * @brief 全ての画像描画で共有するGPU資源
	 */
	struct SpriteQuadResources
	{
		Shader shader;
		VertexBuffer<Vertex2D> vertexBuffer;
		IndexBuffer indexBuffer;
		bool isInitialized = false;
		bool hasFailed = false;	//Shaderの作成に失敗したか
	};

	/**
	 * @brief 共有資源を取得する
	 * @return 初回呼び出し時に生成される共有資源
	 */
	SpriteQuadResources& GetResources()
	{
		static SpriteQuadResources resources;
		return resources;
	}
}

bool SpriteQuadRenderer::EnsureResources()
{
	SpriteQuadResources& resources = GetResources();
	if (resources.isInitialized)
	{
		return true;
	}

	// Shaderの作成に失敗した場合に、毎フレーム作り直してエラーを出し続けないよう一度だけ試す。
	if (resources.hasFailed)
	{
		return false;
	}

	// 中心を原点とする一辺1の四角形にしておき、描画時のワールド行列で位置・向き・大きさを与える。
	std::vector<Vertex2D> vertices(4);
	vertices[0].position = Vector3(-0.5f, -0.5f, 0.0f);
	vertices[1].position = Vector3(-0.5f, 0.5f, 0.0f);
	vertices[2].position = Vector3(0.5f, -0.5f, 0.0f);
	vertices[3].position = Vector3(0.5f, 0.5f, 0.0f);
	vertices[0].uv = Vector2(0.0f, 1.0f); // 左下
	vertices[1].uv = Vector2(0.0f, 0.0f); // 左上
	vertices[2].uv = Vector2(1.0f, 1.0f); // 右下
	vertices[3].uv = Vector2(1.0f, 0.0f); // 右上
	for (Vertex2D& vertex : vertices)
	{
		vertex.color = Color(1.0f, 1.0f, 1.0f, 1.0f);
	}

	// 4頂点で足りるため、16bitのインデックスにする。
	const std::vector<unsigned short> indices = { 0, 1, 2, 3 };
	resources.vertexBuffer.Create(vertices);
	resources.indexBuffer.Create(indices);

	// ライティングを行わず「画像の色 × 頂点色」をそのまま出すShaderを使い、暗い場所でもアイコンを白く見せる。
	if (FAILED(resources.shader.Create(
		"Shader/VertexShader.hlsl",
		"Shader/PixelShader.hlsl",
		InputElementType::SPRITE)))
	{
		resources.hasFailed = true;
		return false;
	}

	resources.isInitialized = true;
	return true;
}

void SpriteQuadRenderer::Draw(
	Renderer* renderer,
	Texture* texture,
	const Matrix& worldMatrix)
{
	if (!renderer || !EnsureResources())
	{
		return;
	}
	DrawWithShader(renderer, texture, worldMatrix, GetResources().shader);
}

void SpriteQuadRenderer::DrawWithShader(
	Renderer* renderer, Texture* texture, const Matrix& worldMatrix, Shader& shader)
{
	if (!renderer || !shader.IsValid() || !EnsureResources()) return;

	ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();
	if (texture)
	{
		texture->SetGPU();
	}
	else
	{
		// 画像が無い場合に、直前に描画された別の画像が貼られて見えないよう、スロット0を空にする。
		ID3D11ShaderResourceView* nullSRV[] = { nullptr };
		deviceContext->PSSetShaderResources(0, 1, nullSRV);
	}

	Matrix world = worldMatrix;
	renderer->SetWorldMatrix(&world);

	SpriteQuadResources& resources = GetResources();
	deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	shader.SetGPU();
	resources.vertexBuffer.SetGPU();
	resources.indexBuffer.SetGPU();
	deviceContext->DrawIndexed(4, 0, 0);
}

void SpriteQuadRenderer::DrawBillboard(
	Renderer* renderer,
	Texture& texture,
	const Vector3& center,
	float size)
{
	if (!renderer || size <= 0.0f)
	{
		return;
	}

	// ビュー行列の逆行列はカメラのワールド行列で、1～3行目がカメラの右・上・前方向を表す。
	// SimpleMathのForward()は右手系を前提に符号を反転するため、左手系のカメラでは行を直接読む。
	const Matrix cameraWorld = renderer->GetViewMatrix().Invert();
	const Vector3 right(cameraWorld._11, cameraWorld._12, cameraWorld._13);
	const Vector3 up(cameraWorld._21, cameraWorld._22, cameraWorld._23);
	const Vector3 forward(cameraWorld._31, cameraWorld._32, cameraWorld._33);

	// 板のX・Y軸をカメラの右・上方向へ合わせて画面と平行にする。
	// カメラ位置へ向ける方式と違い、画面のどこに置いてもアイコンが傾かず、正円のまま見える。
	// 板は厚みを持たないため、Z軸は大きさを掛けずに向きの基底としてだけ与える。
	Matrix world(right * size, up * size, forward);
	world.Translation(center);
	Draw(renderer, &texture, world);
}
