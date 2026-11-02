#include "WindowGlassRenderer.h"
#include "GameObject.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include <vector>

using namespace DirectX::SimpleMath;

namespace
{
	static_assert(sizeof(WindowGlassRenderer::GlassConstants) == 80);

	constexpr int SceneColorSamplerSlot = 2;
	constexpr int GlassConstantBufferSlot = 8;

	/** @brief JSONやInspectorからの非有限値を描画計算へ流さない @param value 設定値 @param fallback 代替値 @return 有限の設定値 */
	float Finite(float value, float fallback)
	{
		return std::isfinite(value) ? value : fallback;
	}
}

std::vector<WindowGlassRenderer*> WindowGlassRenderer::sInstances;

WindowGlassRenderer::WindowGlassRenderer(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	sInstances.push_back(this);

	RegisterFloatProperty("Transparency", "Transparency", mTransparency, 0.01f, 0.0f, 1.0f);
	RegisterColor3Property("TintColor", "Tint Color", mTintColor);
	RegisterColor3Property("SurfaceColor", "Surface Color", mSurfaceColor);
	RegisterFloatProperty("BlurRadius", "Blur Radius (world units)", mBlurRadius, 0.01f, 0.0f, 20.0f);
	RegisterFloatProperty("Grain", "Grain", mGrain, 0.01f, 0.0f, 1.0f);
}

WindowGlassRenderer::~WindowGlassRenderer()
{
	std::erase(sInstances, this);
}

void WindowGlassRenderer::DrawAll(Renderer* renderer)
{
	for (WindowGlassRenderer* glass : sInstances)
	{
		// GameObjectの描画経路を通らないので、無効な窓や破棄予定の窓を除く判定をここで行う。
		const GameObject* owner = glass->GetOwner();
		if (glass->IsEnabled() && owner && owner->IsActive() && !owner->IsDestroyed())
		{
			glass->DrawGlass(renderer);
		}
	}
}

void WindowGlassRenderer::StartRuntime()
{
	EnsureResources();
}

void WindowGlassRenderer::StartEditor()
{
	EnsureResources();
}

bool WindowGlassRenderer::IsPaneInView(const Matrix& paneWorld, const Matrix& viewProjection)
{
	const Matrix worldViewProjection = paneWorld * viewProjection;
	constexpr int CornerCount = 4;
	const Vector3 corners[CornerCount] = {
		{ -0.5f, -0.5f, 0.0f }, { -0.5f, 0.5f, 0.0f }, { 0.5f, -0.5f, 0.0f }, { 0.5f, 0.5f, 0.0f } };

	// 四隅すべてが同じ面の外側にある場合だけ描画を省く。カメラの背後の点もこの比較で正しく外側になる。
	bool isOutside[6] = { true, true, true, true, true, true };
	for (const Vector3& corner : corners)
	{
		const Vector4 clip = Vector4::Transform(Vector4(corner.x, corner.y, corner.z, 1.0f), worldViewProjection);
		isOutside[0] = isOutside[0] && clip.x < -clip.w;
		isOutside[1] = isOutside[1] && clip.x > clip.w;
		isOutside[2] = isOutside[2] && clip.y < -clip.w;
		isOutside[3] = isOutside[3] && clip.y > clip.w;
		isOutside[4] = isOutside[4] && clip.z < 0.0f;
		isOutside[5] = isOutside[5] && clip.z > clip.w;
	}
	return std::none_of(std::begin(isOutside), std::end(isOutside), [](bool outside) { return outside; });
}

bool WindowGlassRenderer::EnsureResources()
{
	if (mTriedResources)
	{
		return mShader.IsValid() && mGlassBuffer && mSampler;
	}
	if (!Renderer::GetDevice())
	{
		return false;
	}
	// 失敗を毎フレーム再試行してエラーを連続表示しないよう、一度だけ生成する。
	mTriedResources = true;

	if (FAILED(mShader.Create("Shader/ModelVertexShader.hlsl", "Shader/WindowGlassPixelShader.hlsl", InputElementType::Model)) ||
		!Renderer::CreateConstantBuffer(sizeof(GlassConstants), mGlassBuffer.GetAddressOf()))
	{
		return false;
	}

	// 既定のサンプラーはWRAPなので、画面端でぼかすと反対側の端の色が混ざってしまう。
	D3D11_SAMPLER_DESC samplerDesc{};
	samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
	if (FAILED(Renderer::GetDevice()->CreateSamplerState(&samplerDesc, mSampler.GetAddressOf())))
	{
		return false;
	}

	// 中心を原点とする一辺1の板にしておき、Transformで位置・向き・大きさを与える。
	std::vector<Vertex3D> vertices(4);
	vertices[0].position = Vector3(-0.5f, -0.5f, 0.0f);
	vertices[1].position = Vector3(-0.5f, 0.5f, 0.0f);
	vertices[2].position = Vector3(0.5f, -0.5f, 0.0f);
	vertices[3].position = Vector3(0.5f, 0.5f, 0.0f);
	vertices[0].uv = Vector2(0.0f, 1.0f);
	vertices[1].uv = Vector2(0.0f, 0.0f);
	vertices[2].uv = Vector2(1.0f, 1.0f);
	vertices[3].uv = Vector2(1.0f, 0.0f);
	for (Vertex3D& vertex : vertices)
	{
		vertex.normal = Vector3(0.0f, 0.0f, -1.0f);
		vertex.color = Color(1.0f, 1.0f, 1.0f, 1.0f);
	}
	const std::vector<unsigned short> indices = { 0, 1, 2, 2, 1, 3 };
	mVertexBuffer.Create(vertices);
	mIndexBuffer.Create(indices);
	return true;
}

void WindowGlassRenderer::DrawGlass(Renderer* renderer)
{
	if (!renderer || !mTransform || !EnsureResources())
	{
		return;
	}

	Matrix world = mTransform->GetWorldMatrix();
	const Matrix& view = renderer->GetViewMatrix();
	const Matrix& projection = renderer->GetProjectionMatrix();
	if (!IsPaneInView(world, view * projection))
	{
		return;
	}

	ID3D11ShaderResourceView* sceneColor = renderer->GetSceneColorCopy();
	if (!sceneColor)
	{
		return;
	}

	// ビュー行列の逆行列はカメラのワールド行列で、3行目が前方向、4行目が位置を表す。
	const Matrix cameraWorld = view.Invert();
	GlassConstants constants{};
	constants.viewPosition = cameraWorld.Translation();
	constants.viewForward = Vector3(cameraWorld._31, cameraWorld._32, cameraWorld._33);
	constants.transparency = std::clamp(Finite(mTransparency, 0.78f), 0.0f, 1.0f);
	constants.blurRadius = (std::max)(Finite(mBlurRadius, 0.8f), 0.0f);
	constants.tintColor = mTintColor;
	constants.grain = std::clamp(Finite(mGrain, 0.35f), 0.0f, 1.0f);
	constants.surfaceColor = mSurfaceColor;
	constants.viewportSize = Vector2(static_cast<float>(renderer->GetWidth()), static_cast<float>(renderer->GetHeight()));
	// 投影行列の対角成分は、視点からの距離1あたりの世界の長さをNDCへ変換する倍率になっている。
	constants.projectionScale = Vector2(projection._11, projection._22);

	auto* context = Renderer::GetDeviceContext();
	context->UpdateSubresource(mGlassBuffer.Get(), 0, nullptr, &constants, 0, 0);
	Microsoft::WRL::ComPtr<ID3D11Buffer> previousBuffer;
	context->PSGetConstantBuffers(GlassConstantBufferSlot, 1, previousBuffer.GetAddressOf());
	context->PSSetConstantBuffers(GlassConstantBufferSlot, 1, mGlassBuffer.GetAddressOf());
	context->PSSetShaderResources(0, 1, &sceneColor);
	context->PSSetSamplers(SceneColorSamplerSlot, 1, mSampler.GetAddressOf());

	renderer->SetWorldMatrix(&world);
	mShader.SetGPU();
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();
	context->DrawIndexed(6, 0, 0);

	// 次のコピーでこのテクスチャへ書き込むので、読み取り用の参照を残さない。
	ID3D11ShaderResourceView* nullResource = nullptr;
	context->PSSetShaderResources(0, 1, &nullResource);
	context->PSSetConstantBuffers(GlassConstantBufferSlot, 1, previousBuffer.GetAddressOf());
}
