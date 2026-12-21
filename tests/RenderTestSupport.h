#pragma once

#include "Environment/WindowGlassRenderer.h"
#include "Light/LightManager.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "Shadow/ShadowRenderer.h"
#include "TestSupport.h"

#include <cstddef>
#include <cstdint>
#include <wrl/client.h>

/**
 * @brief 描画中のScene Passが使っている描画先を取得する
 * @return シーンのカラーテクスチャ
 */
inline Microsoft::WRL::ComPtr<ID3D11Texture2D> GetBoundTarget()
{
	using Microsoft::WRL::ComPtr;

	ComPtr<ID3D11RenderTargetView> view;
	Renderer::GetDeviceContext()->OMGetRenderTargets(1, view.GetAddressOf(), nullptr);
	Require(view != nullptr, "Scene render target is not bound");
	ComPtr<ID3D11Resource> resource;
	view->GetResource(resource.GetAddressOf());
	ComPtr<ID3D11Texture2D> texture;
	Require(SUCCEEDED(resource.As(&texture)), "Scene render target is not a texture");
	return texture;
}

/**
 * @brief 描画結果をCPUへ読み戻し、ピクセルの行を上から順に処理する
 * @param source 読み戻す2Dテクスチャ
 * @param visitRow 行番号と行の先頭アドレスを受け取る関数
 */
template <typename RowVisitor>
void ForEachReadbackRow(ID3D11Texture2D* source, RowVisitor visitRow)
{
	D3D11_TEXTURE2D_DESC desc{};
	source->GetDesc(&desc);
	desc.Usage = D3D11_USAGE_STAGING;
	desc.BindFlags = 0;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	desc.MiscFlags = 0;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
	Require(SUCCEEDED(Renderer::GetDevice()->CreateTexture2D(&desc, nullptr, staging.GetAddressOf())), "Readback texture");
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	context->CopyResource(staging.Get(), source);
	D3D11_MAPPED_SUBRESOURCE mapped{};
	Require(SUCCEEDED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "Readback map");
	for (UINT y = 0; y < desc.Height; ++y)
	{
		// GPUの都合で行末に余白が入るため、幅ではなくRowPitchで次の行へ進める。
		visitRow(y, static_cast<const std::uint8_t*>(mapped.pData) + static_cast<std::size_t>(y) * mapped.RowPitch);
	}
	context->Unmap(staging.Get(), 0);
}

/**
 * @brief 本番のパス順で、影の生成からガラス・半透明までを1フレーム描画する
 * @param renderer 描画先のRenderer
 * @param scene 描画するシーン
 * @param view ビュー行列
 * @param projection 投影行列
 */
inline void RenderScenePasses(
	Renderer& renderer,
	Scene* scene,
	DirectX::SimpleMath::Matrix& view,
	DirectX::SimpleMath::Matrix& projection)
{
	ShadowFrameData shadowFrame{};
	ShadowRenderer* shadows = Renderer::GetShadowRenderer();
	const LightConstantBuffer lights = LightManager::GetInstance().BuildLightBuffer(
		&shadowFrame, shadows->GetSpotLimit(), shadows->GetPointLimit());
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
	renderer.BeginScenePass();
	renderer.SetViewMatrix(&view);
	renderer.SetProjectionMatrix(&projection);
	renderer.SetLightData(lights);
	scene->DrawWorld(&renderer);
	renderer.BeginGlassPass();
	WindowGlassRenderer::DrawAll(&renderer);
	renderer.EndGlassPass();
	renderer.BeginTransparentPass();
	scene->DrawTransparent(&renderer);
	renderer.EndTransparentPass();
}
