#pragma once

#include <d3d11.h>
#include <SimpleMath.h>
#include <wrl/client.h>
#include <vector>

struct SUBSET;

// RendererがDevice単位で1つ所有する。専用GPUリソースは破棄時に解放する。
class OutlineRenderer
{
public:
	HRESULT Initialize();

	// 通常モデル描画直後のVB、IB、Topology、WVP、深度をそのまま利用する。
	// この描画で変更するGPU状態だけを保存・復元する。
	void Draw(ID3D11DeviceContext* context, const std::vector<SUBSET>& subsets,
		float width, const DirectX::SimpleMath::Color& color);

private:
	Microsoft::WRL::ComPtr<ID3D11VertexShader> mVertexShader;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> mPixelShader;
	Microsoft::WRL::ComPtr<ID3D11InputLayout> mInputLayout;
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> mRasterizerState;
	Microsoft::WRL::ComPtr<ID3D11Buffer> mConstantBuffer;
};
